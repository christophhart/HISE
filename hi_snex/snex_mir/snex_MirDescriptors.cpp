/*  ===========================================================================
*
*   This file is part of HISE.
*   Copyright 2026 Christoph Hart
*
*   HISE is free software: you can redistribute it and/or modify
*   it under the terms of the GNU General Public License as published by
*   the Free Software Foundation, either version 3 of the License, or
*   (at your option) any later version.
*
*   HISE is distributed in the hope that it will be useful,
*   but WITHOUT ANY WARRANTY; without even the implied warranty of
*   MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
*   GNU General Public License for more details.
*
*   You should have received a copy of the GNU General Public License
*   along with HISE.  If not, see <http://www.gnu.org/licenses/>.
*
*   Commercial licences for using HISE in a closed source project are
*   available on request. Please visit the project's website to get more
*   information about commercial licensing:
*
*   http://www.hartinstruments.net/hise/
*
*   HISE is based on the JUCE library,
*   which also must be licensed for commercial applications:
*
*   http://www.juce.com
*
*   ===========================================================================
*/

namespace snex
{
namespace mir
{
using namespace juce;
using namespace hise;

MIR_type_t LoweringTypeUse::getMirType(bool pointerIfReference) const
{
	if (type.isRef() && pointerIfReference)
		return MIR_T_P;

	switch (type.getType())
	{
	case Types::ID::Integer:
		return MIR_T_I64;
	case Types::ID::Float:
		return MIR_T_F;
	case Types::ID::Double:
		return MIR_T_D;
	case Types::ID::Pointer:
		return MIR_T_P;
	default:
		return MIR_T_I8;
	}
}

String LoweringFunction::toStableRootMirLabel() const
{
	auto ordinary = toMirLabel({});
	String identity;
	static const char digits[] = "0123456789abcdef";

	for (int i = 0; i < args.size(); ++i)
	{
		const auto& type = args[i].typeInfo;
		if (type.getType() != Types::ID::Pointer && type.getType() != Types::ID::Block && !type.isRef())
			continue;

		String name = type.getType() == Types::ID::Pointer ? complexArgumentTypes[i]
		                                                  : Types::Helpers::getCppTypeName(type.getType());
		if (name.isEmpty())
			name = "pointer";
		name << (type.isRef() ? "&" : "*");
		identity << "_arg" << i << "_";
		for (auto* p = name.toRawUTF8(); *p != 0; ++p)
		{
			const auto value = (uint8)*p;
			identity << digits[value >> 4] << digits[value & 15];
		}
	}

	if (identity.isEmpty())
		return ordinary;
	return ordinary.upToLastOccurrenceOf("_", false, false) + identity + "_" +
	       ordinary.fromLastOccurrenceOf("_", false, false);
}

String LoweringFunction::toComplexOverloadMirLabel(const NamespacedIdentifier& objectType,
	const String& fullSignature) const
{
	auto hash = fullSignature.fromFirstOccurrenceOf("(", false, false).upToLastOccurrenceOf(")", false, false);
	hash = hash.removeCharacters("<>&, ");
	auto renamed = *this;
	renamed.id.id = Identifier(id.getIdentifier().toString() + "_" + hash);
	return renamed.toMirLabel(objectType);
}

String LoweringFunction::toMirLabel(const NamespacedIdentifier& objectType) const
{
	if (nativeLabel.isNotEmpty())
		return nativeLabel;
	String label;

	if (objectType.isValid() && objectType.toString().containsAnyOf("<>"))
	{
		label = MirDescriptorHelpers::getMangledMirIdentifier(objectType);
		auto fid = NamespacedIdentifier::fromString(id.toString());
		for (int i = 0; i < fid.namespaces.size(); ++i)
			if (label.contains(fid.namespaces[i].toString()))
				fid.namespaces.remove(i--);
		label << "_" << MirDescriptorHelpers::getMangledMirIdentifier(fid);
	}
	else
		label = MirDescriptorHelpers::getMangledMirIdentifier(NamespacedIdentifier::fromString(id.toString()));

	label << "_" << Types::Helpers::getCppTypeName(returnType.getType())[0];

	for (int i = 0; i < args.size(); ++i)
	{
		label << Types::Helpers::getCppTypeName(args[i].typeInfo.getType())[0];

		if (objectType.isValid() && complexArgumentTypes[i].isNotEmpty())
		{
			label << "_"
				<< MirDescriptorHelpers::getMangledMirIdentifier(
					NamespacedIdentifier::fromString(complexArgumentTypes[i]));
			if (i + 1 < args.size())
				label << "_";
		}
	}

	return label;
}

LoweringTypeUse LoweringInput::getType(const String& key, bool includeTemplate) const
{
	auto it = types.find(key);
	if (it == types.end())
		throw String("Missing lowering type descriptor: ") + key;
	auto result = it->second;
	if (!includeTemplate)
		result.complexId = result.baseComplexId;
	return result;
}

LoweringFunction LoweringInput::getFunction(const String& key) const
{
	auto it = functions.find(key);
	if (it == functions.end())
		throw String("Missing lowering function descriptor: ") + key;
	return it->second;
}

std::map<String, LoweringFunction> LoweringInput::getRootFunctions() const
{
	std::map<String, LoweringFunction> result;
	std::function<void(const ValueTree&)> visit = [&](const ValueTree& node)
	{
		if (node.hasType("Class"))
			return;
		if (node.hasType("Function"))
		{
			auto function = getFunction(node["Signature"].toString());
			function.unsafeCallPath = node["UnsafeCallPath"].toString();
			const auto label = function.nativeLabel.isEmpty() ? function.toStableRootMirLabel()
			                                                : function.toMirLabel({});
			result.emplace(label, std::move(function));
		}
		for (auto child : node)
			visit(child);
	};
	visit(ast);
	return result;
}

bool RootFunctionIndex::SignatureLess::operator()(const LoweringFunction* a, const LoweringFunction* b) const
{
	if (auto order = a->plainSignature.compare(b->plainSignature))
		return order < 0;

	const auto& lhs = a->complexArgumentTypes;
	const auto& rhs = b->complexArgumentTypes;
	return std::lexicographical_compare(lhs.begin(), lhs.end(), rhs.begin(), rhs.end());
}

void RootFunctionIndex::build(const LoweringInput& input)
{
	bySignature.clear();
	byLabel = input.getRootFunctions();

	// Preserve the old ordered scan's first match if two labels have the same signature.
	for (const auto& entry : byLabel)
		bySignature.emplace(&entry.second, entry.first);
}

String RootFunctionIndex::getFunctionLabel(const NamespacedIdentifier& objectType,
                                          const LoweringFunction& function) const
{
	if (!objectType.isValid() && function.nativeLabel.isEmpty())
		if (auto it = bySignature.find(&function); it != bySignature.end())
			return it->second;

	return function.toMirLabel(objectType);
}

LoweringSymbol LoweringInput::getSymbol(const String& key) const
{
	auto descriptor = getType(key);
	return {descriptor.symbolId, descriptor.type};
}

bool LoweringInput::isExternalFunction(const String& signature) const
{
	return externalObjects.find(signature) != externalObjects.end();
}

void* LoweringInput::getExternalObject(const String& signature) const
{
	auto it = externalObjects.find(signature);
	return it == externalObjects.end() ? nullptr : it->second;
}

ThreadLocalValue<const std::map<String, void*>*> ScopedMirImportResolver::active;

ScopedMirImportResolver::ScopedMirImportResolver(const std::map<String, void*>& imports) : previous(active.get())
{
	active = &imports;
}

ScopedMirImportResolver::~ScopedMirImportResolver()
{
	active = previous;

	if (previous == nullptr)
	{
		// JUCE keeps reusable slots rather than destroying them when a worker exits.
		// Returning the outermost slot prevents one retained allocation per past thread.
		active.releaseCurrentThreadStorage();
	}
}

void* ScopedMirImportResolver::resolve(const char* label)
{
	auto* imports = active.get();

	if (imports != nullptr)
	{
		auto it = imports->find(String(label));

		if (it != imports->end())
			return it->second;
	}
	else
		active.releaseCurrentThreadStorage();
	throw String("Unresolved MIR import: ") + label;
}
} // namespace mir
} // namespace snex
