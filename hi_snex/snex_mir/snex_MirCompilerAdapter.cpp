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

// Captures the compiler's resolved types and functions for shared MIR code generation.
// This adapter is not included in the minimal runtime.
namespace snex
{
namespace mir
{
using namespace juce;
using namespace hise;

struct CompilerLoweringAdapter
{
	static LoweringType getLoweringType(const jit::TypeInfo& type)
	{
		return {type.getType(), type.isConst(), type.isRef(), type.isStatic()};
	}

	void addType(const String& key)
	{
		if (input.types.find(key) != input.types.end())
			return;
		jit::TypeParserBase parser(key);
		LoweringTypeUse use;
		use.type = getLoweringType(parser.getTypeInfo());

		if (use.type.getType() == Types::ID::Pointer)
		{
			use.complexId = parser.getComplexTypeId();
			use.baseComplexId = jit::TypeParserBase(key, false).getComplexTypeId();
		}

		use.symbolId = parser.parseNamespacedIdentifier();
		input.types.emplace(key, use);
	}

	void addFunction(const String& key)
	{
		if (input.functions.find(key) != input.functions.end())
			return;
		auto source = jit::TypeParserBase(key).parseFunctionData();
		LoweringFunction function;
		function.id = source.id;
		function.returnType = getLoweringType(source.returnType);
		function.plainSignature = source.getSignature({}, false);
		function.layout = source.createDataLayout(true);

		for (int i = 0; i < source.args.size(); ++i)
		{
			function.args.add({source.args[i].id, getLoweringType(source.args[i].typeInfo)});
			function.complexArgumentTypes.add(source.mirComplexArgumentTypes[i]);
		}

		input.functions.emplace(key, function);
		addType(key);
		addTree(function.layout);
		addFunction(function.plainSignature);

		// Inliners refer to the first argument's resolved type independently.
		addType(key.fromFirstOccurrenceOf("(", false, false));
	}

	void addTree(const ValueTree& tree)
	{
		for (int i = 0; i < tree.getNumProperties(); ++i)
		{
			auto property = tree.getPropertyName(i).toString();
			auto value = tree.getProperty(tree.getPropertyName(i)).toString();

			if (property == "InitValues" && tree.hasType("ComplexTypeDefinition"))
			{
				Array<LoweringInitialiser> entries;

				jit::InitValueParser(value).forEach(
				    [&](uint32 offset, Types::ID type, const VariableStorage& v)
				    {
					    if (type == Types::ID::Pointer && v.getType() == Types::ID::Pointer)
						    return;
					    LoweringInitialiser entry;
					    entry.offset = offset;
					    entry.type = type;
					    if (v.getType() == Types::ID::Pointer)
						    entry.expressionIndex = (int)reinterpret_cast<uintptr_t>(v.getDataPointer());
					    else
						    entry.value = v;
					    entries.add(entry);
				    });
				input.initialisers.emplace(value, entries);
			}
			else if (property == "Signature")
				addFunction(value);
			else if (property == "MemberInfo")
			{
				for (const auto& member : StringArray::fromTokens(value, "$", ""))
					addType(member);
			}
			else if (property == "Type" || property == "type" || property == "ParentType" || property == "ObjectType" ||
			         property == "ReturnType" || property == "Source" || property == "Target" || property == "Symbol" ||
			         property == "ElementType" || property == "Iterator")
				addType(value);
		}

		if (tree.hasType("VectorOp"))
			addFunction(TypeConverters::VectorOp2Signature(tree));
		for (auto child : tree)
			addTree(child);
	}

	static LoweringInput createInput(const ValueTree& ast, const Array<ValueTree>& layouts,
	                                 const Array<StaticFunctionPointer>& functions)
	{
		CompilerLoweringAdapter adapter;
		adapter.input.ast = ast;
		adapter.input.dataLayouts = layouts;
		adapter.addTree(ast);
		for (const auto& layout : layouts)
			adapter.addTree(layout);
		for (const auto& function : functions)
			adapter.input.externalObjects.emplace(function.signature, function.object);
		adapter.addFunction("int PolyHandler::getVoiceIndexStatic(void* voiceIndex)");
		adapter.addFunction("int PolyHandler::getSizeStatic(void* voiceIndex)");
		adapter.addFunction("int PolyHandler::getVoiceIndexStatic(void*)");
		adapter.addFunction("int PolyHandler::getSizeStatic(void*)");
		return std::move(adapter.input);
	}

	LoweringInput input;
};

} // namespace mir
} // namespace snex
