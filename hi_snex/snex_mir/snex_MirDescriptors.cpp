namespace snex::mir
{
MIR_type_t LoweringTypeUse::getMirType(bool pointerIfReference) const
{
	if (type.isRef() && pointerIfReference) return MIR_T_P;
	switch (type.getType())
	{
	case Types::ID::Integer: return MIR_T_I64;
	case Types::ID::Float: return MIR_T_F;
	case Types::ID::Double: return MIR_T_D;
	case Types::ID::Pointer: return MIR_T_P;
	default: return MIR_T_I8;
	}
}

LoweringTypeUse LoweringInput::type(const String& key, bool includeTemplate) const
{
	auto it = types.find(key);
	if (it == types.end()) throw String("Missing lowering type descriptor: ") + key;
	auto result = it->second;
	if (!includeTemplate) result.complexId = result.baseComplexId;
	return result;
}

LoweringFunction LoweringInput::function(const String& key) const
{
	auto it = functions.find(key);
	if (it == functions.end()) throw String("Missing lowering function descriptor: ") + key;
	return it->second;
}

LoweringSymbol LoweringInput::symbol(const String& key) const
{
	auto descriptor = type(key);
	return { descriptor.symbolId, descriptor.type };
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

#if SNEX_MIR_LOWERING_TESTS
namespace
{
void writeLoweringType(ValueTree& tree, const LoweringType& type)
{
	tree.setProperty("Primitive", (int)type.type, nullptr);
	tree.setProperty("Const", type.constant, nullptr);
	tree.setProperty("Reference", type.reference, nullptr);
	tree.setProperty("Static", type.staticType, nullptr);
}

LoweringType readLoweringType(const ValueTree& tree)
{
	return { (Types::ID)(int)tree["Primitive"], (bool)tree["Const"],
		(bool)tree["Reference"], (bool)tree["Static"] };
}
}

ValueTree LoweringInput::createTestSnapshot() const
{
	ValueTree result("TrustedM1LoweringSnapshot");
	result.addChild(ast.createCopy(), -1, nullptr);
	ValueTree layouts("Layouts");
	for (const auto& layout : dataLayouts) layouts.addChild(layout.createCopy(), -1, nullptr);
	result.addChild(layouts, -1, nullptr);
	ValueTree typeList("Types");
	for (const auto& entry : types)
	{
		ValueTree tree("TypeUse");
		tree.setProperty("Key", entry.first, nullptr);
		writeLoweringType(tree, entry.second.type);
		tree.setProperty("SymbolId", entry.second.symbolId.toString(), nullptr);
		tree.setProperty("ComplexId", entry.second.complexId.toString(), nullptr);
		tree.setProperty("BaseComplexId", entry.second.baseComplexId.toString(), nullptr);
		typeList.addChild(tree, -1, nullptr);
	}
	result.addChild(typeList, -1, nullptr);
	ValueTree functionList("Functions");
	for (const auto& entry : functions)
	{
		ValueTree tree("FunctionDescriptor");
		tree.setProperty("Key", entry.first, nullptr);
		tree.setProperty("Id", entry.second.id.toString(), nullptr);
		tree.setProperty("Signature", entry.second.plainSignature, nullptr);
		writeLoweringType(tree, entry.second.returnType);
		if (entry.second.layout.isValid()) tree.addChild(entry.second.layout.createCopy(), -1, nullptr);
		for (int i = 0; i < entry.second.args.size(); ++i)
		{
			ValueTree arg("ArgumentDescriptor");
			arg.setProperty("Id", entry.second.args[i].id.toString(), nullptr);
			arg.setProperty("Complex", entry.second.complexArgumentTypes[i], nullptr);
			writeLoweringType(arg, entry.second.args[i].typeInfo);
			tree.addChild(arg, -1, nullptr);
		}
		functionList.addChild(tree, -1, nullptr);
	}
	result.addChild(functionList, -1, nullptr);
	ValueTree initialiserList("Initialisers");
	for (const auto& entry : initialisers)
	{
		ValueTree tree("Initialiser");
		tree.setProperty("Key", entry.first, nullptr);
		for (const auto& value : entry.second)
		{
			ValueTree item("Value");
			item.setProperty("Offset", (int64)value.offset, nullptr);
			item.setProperty("Type", (int)value.type, nullptr);
			item.setProperty("Expression", value.expressionIndex, nullptr);
			item.setProperty("Value", value.expressionIndex < 0 ? value.value.toVar() : var(), nullptr);
			tree.addChild(item, -1, nullptr);
		}
		initialiserList.addChild(tree, -1, nullptr);
	}
	result.addChild(initialiserList, -1, nullptr);
	ValueTree externals("Externals");
	for (const auto& entry : externalObjects)
	{
		// Audited portable export rejects used bound objects. Omit unused host bindings.
		if (entry.second != nullptr) continue;
		ValueTree tree("External");
		tree.setProperty("Signature", entry.first, nullptr);
		externals.addChild(tree, -1, nullptr);
	}
	result.addChild(externals, -1, nullptr);
	return result;
}

LoweringInput LoweringInput::fromTestSnapshot(const ValueTree& snapshot)
{
	if (!snapshot.hasType("TrustedM1LoweringSnapshot")) throw String("Not an M1 test snapshot");
	LoweringInput input;
	input.ast = snapshot.getChild(0);
	for (auto tree : snapshot.getChildWithName("Layouts")) input.dataLayouts.add(tree);
	for (auto tree : snapshot.getChildWithName("Types"))
	{
		LoweringTypeUse use;
		use.type = readLoweringType(tree);
		use.symbolId = NamespacedIdentifier::fromString(tree["SymbolId"]);
		use.complexId = NamespacedIdentifier::fromString(tree["ComplexId"]);
		use.baseComplexId = NamespacedIdentifier::fromString(tree["BaseComplexId"]);
		input.types.emplace(tree["Key"].toString(), use);
	}
	for (auto tree : snapshot.getChildWithName("Functions"))
	{
		LoweringFunction function;
		function.id = NamespacedIdentifier::fromString(tree["Id"]);
		function.returnType = readLoweringType(tree);
		function.plainSignature = tree["Signature"];
		for (auto child : tree)
		{
			if (child.hasType("ArgumentDescriptor"))
			{
				function.args.add({ NamespacedIdentifier::fromString(child["Id"]), readLoweringType(child) });
				function.complexArgumentTypes.add(child["Complex"].toString());
			}
			else function.layout = child;
		}
		input.functions.emplace(tree["Key"].toString(), function);
	}
	for (auto tree : snapshot.getChildWithName("Initialisers"))
	{
		Array<LoweringInitialiser> entries;
		for (auto item : tree)
		{
			LoweringInitialiser entry;
			entry.offset = (size_t)(int64)item["Offset"];
			entry.type = (Types::ID)(int)item["Type"];
			entry.expressionIndex = (int)item["Expression"];
			if (entry.expressionIndex < 0) entry.value = VariableStorage(entry.type, item["Value"]);
			entries.add(entry);
		}
		input.initialisers.emplace(tree["Key"].toString(), entries);
	}
	for (auto tree : snapshot.getChildWithName("Externals"))
		input.externalObjects.emplace(tree["Signature"].toString(), nullptr);
	return input;
}

#endif

thread_local const std::map<String, void*>* ScopedMirImportResolver::active = nullptr;

ScopedMirImportResolver::ScopedMirImportResolver(const std::map<String, void*>& imports) : previous(active)
{
	active = &imports;
}

ScopedMirImportResolver::~ScopedMirImportResolver()
{
	active = previous;
}

void* ScopedMirImportResolver::resolve(const char* label)
{
	if (active != nullptr)
	{
		auto it = active->find(String(label));
		if (it != active->end()) return it->second;
	}
	throw String("Unresolved MIR import: ") + label;
}
}
