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
