#pragma once

#include "src/mir.h"
#include <map>

namespace snex::mir
{
using namespace juce;

/** Compiler-independent lowering types. No ComplexType ownership crosses this boundary. */
struct LoweringType
{
	LoweringType() = default;
	LoweringType(Types::ID type_, bool constant_ = false, bool reference_ = false, bool static_ = false) :
		type(type_), constant(constant_), reference(reference_), staticType(static_)
	{}

	Types::ID getType() const { return type; }
	bool isRef() const { return reference; }
	bool isStatic() const { return staticType; }
	bool isValid() const { return type != Types::ID::Void && type != Types::ID::Dynamic; }
	Types::ID type = Types::ID::Dynamic;
	bool constant = false;
	bool reference = false;
	bool staticType = false;
};

struct LoweringSymbol
{
	NamespacedIdentifier id;
	LoweringType typeInfo;
};

struct LoweringFunction
{
	NamespacedIdentifier id;
	LoweringType returnType;
	Array<LoweringSymbol> args;
	StringArray complexArgumentTypes;
	String plainSignature;
	ValueTree layout;

	String toMirLabel(const NamespacedIdentifier& objectType) const;
};

struct LoweringTypeUse
{
	LoweringType type;
	NamespacedIdentifier symbolId;
	NamespacedIdentifier complexId;
	NamespacedIdentifier baseComplexId;

	MIR_type_t getMirType(bool pointerIfReference = true) const;
};

struct LoweringInitialiser
{
	size_t offset = 0;
	Types::ID type = Types::ID::Void;
	VariableStorage value;
	int expressionIndex = -1;
};

/** M1 compatibility boundary for the existing resolved ValueTree AST.
    String keys identify already-resolved descriptors, never source-parser requests.
    M2 will replace this trusted test representation with the validated portable schema.
*/
struct LoweringInput
{
	ValueTree ast;
	Array<ValueTree> dataLayouts;
	std::map<String, LoweringTypeUse> types;
	std::map<String, LoweringFunction> functions;
	std::map<String, Array<LoweringInitialiser>> initialisers;
	std::map<String, void*> externalObjects;

	LoweringTypeUse type(const String& key, bool includeTemplate = true) const;
	LoweringFunction function(const String& key) const;
	LoweringSymbol symbol(const String& key) const;
	bool isExternalFunction(const String& signature) const;
	void* getExternalObject(const String& signature) const;

#if SNEX_MIR_LOWERING_TESTS
	/** Trusted M1 test snapshots only, NOT a portable artifact or a validation API. */
	ValueTree createTestSnapshot() const;
	static LoweringInput fromTestSnapshot(const ValueTree& snapshot);
#endif
};

// Shared with full-compiler FunctionData even when the MIR compiler backend is disabled.
inline String mangleMirIdentifier(const NamespacedIdentifier& id)
{
	auto name = id.toString().removeCharacters("& ").replaceCharacters("<>,", "___");
	return name.replace("=", "_assign").replace("~", "_dest").replace("++", "_inc_")
		.replace("--", "_dec_").replace("[]", "_subscript").replace("::", "_");
}

inline String LoweringFunction::toMirLabel(const NamespacedIdentifier& objectType) const
{
	String label;
	if (objectType.isValid() && objectType.toString().containsAnyOf("<>"))
	{
		label = mangleMirIdentifier(objectType);
		auto fid = NamespacedIdentifier::fromString(id.toString());
		for (int i = 0; i < fid.namespaces.size(); ++i)
			if (label.contains(fid.namespaces[i].toString()))
				fid.namespaces.remove(i--);
		label << "_" << mangleMirIdentifier(fid);
	}
	else
		label = mangleMirIdentifier(NamespacedIdentifier::fromString(id.toString()));

	label << "_" << Types::Helpers::getCppTypeName(returnType.getType())[0];
	for (int i = 0; i < args.size(); ++i)
	{
		label << Types::Helpers::getCppTypeName(args[i].typeInfo.getType())[0];
		if (objectType.isValid() && complexArgumentTypes[i].isNotEmpty())
		{
			label << "_" << mangleMirIdentifier(NamespacedIdentifier::fromString(complexArgumentTypes[i]));
			if (i + 1 < args.size()) label << "_";
		}
	}
	return label;
}

/** MIR's callback lacks a userdata argument. This nested, thread-local scope only
    borrows an instance-owned table during synchronous linking; no table is global.
*/
struct ScopedMirImportResolver
{
	explicit ScopedMirImportResolver(const std::map<String, void*>& imports);
	~ScopedMirImportResolver();
	static void* resolve(const char* label);
private:
	const std::map<String, void*>* previous = nullptr;
	static thread_local const std::map<String, void*>* active;
	JUCE_DECLARE_NON_COPYABLE(ScopedMirImportResolver)
};
}
