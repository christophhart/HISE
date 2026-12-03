// Full-compiler Pass 1 compatibility adapter. Never included in the minimal target.
namespace snex::mir
{
namespace
{
LoweringType describeType(const jit::TypeInfo& type)
{
	return { type.getType(), type.isConst(), type.isRef(), type.isStatic() };
}

struct CompilerLoweringAdapter
{
	LoweringInput input;

	void addType(const String& key)
	{
		if (input.types.find(key) != input.types.end()) return;
		jit::TypeParserBase parser(key);
		LoweringTypeUse use;
		use.type = describeType(parser.getTypeInfo());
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
		if (input.functions.find(key) != input.functions.end()) return;
		auto source = jit::TypeParserBase(key).parseFunctionData();
		LoweringFunction function;
		function.id = source.id;
		function.returnType = describeType(source.returnType);
		function.plainSignature = source.getSignature({}, false);
		function.layout = source.createDataLayout(true);
		for (int i = 0; i < source.args.size(); ++i)
		{
			function.args.add({ source.args[i].id, describeType(source.args[i].typeInfo) });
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
				jit::InitValueParser(value).forEach([&](uint32 offset, Types::ID type, const VariableStorage& v)
				{
					if (type == Types::ID::Pointer && v.getType() == Types::ID::Pointer) return;
					LoweringInitialiser entry;
					entry.offset = offset;
					entry.type = type;
					if (v.getType() == Types::ID::Pointer)
						entry.expressionIndex = (int)reinterpret_cast<uintptr_t>(v.getDataPointer());
					else entry.value = v;
					entries.add(entry);
				});
				input.initialisers.emplace(value, entries);
			}
			else if (property == "Signature") addFunction(value);
			else if (property == "MemberInfo")
			{
				for (const auto& member : StringArray::fromTokens(value, "$", "")) addType(member);
			}
			else if (property == "Type" || property == "type" || property == "ParentType"
				|| property == "ObjectType" || property == "ReturnType" || property == "Source"
				|| property == "Target" || property == "Symbol" || property == "ElementType"
				|| property == "Iterator") addType(value);
		}
		if (tree.hasType("VectorOp")) addFunction(TypeConverters::VectorOp2Signature(tree));
		for (auto child : tree) addTree(child);
	}
};

LoweringInput createCompilerLoweringInput(const ValueTree& ast, const Array<ValueTree>& layouts,
	const Array<StaticFunctionPointer>& functions)
{
	CompilerLoweringAdapter adapter;
	adapter.input.ast = ast;
	adapter.input.dataLayouts = layouts;
	adapter.addTree(ast);
	for (const auto& layout : layouts) adapter.addTree(layout);
	for (const auto& function : functions)
		adapter.input.externalObjects.emplace(function.signature, function.object);
	adapter.addFunction("int PolyHandler::getVoiceIndexStatic(void* voiceIndex)");
	adapter.addFunction("int PolyHandler::getSizeStatic(void* voiceIndex)");
	adapter.addFunction("int PolyHandler::getVoiceIndexStatic(void*)");
	adapter.addFunction("int PolyHandler::getSizeStatic(void*)");
	return std::move(adapter.input);
}
}
}
