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

#pragma once

namespace snex
{
namespace mir
{
using namespace juce;
using namespace hise;

/** Describes a SNEX value's basic type and qualifiers without retaining compiler objects.

    Arrays and structures use the pointer category here; their element/member layouts
    are described separately. These small records let code generation work both with
    the full compiler and with a program restored from a file.
*/
struct LoweringType
{
	/** Creates an unresolved type. isValid() returns false until its category is set. */
	LoweringType() = default;

	/** Creates a type description with the supplied const, reference and static qualifiers. */
	LoweringType(Types::ID type_, bool constant_ = false, bool reference_ = false, bool static_ = false)
	    : type(type_), constant(constant_), reference(reference_), staticType(static_)
	{
	}

	/** Returns the basic value category, such as int, float, double or pointer. */
	Types::ID getType() const
	{
		return type;
	}

	/** Returns true if this describes a reference to an existing value rather than a value copy. */
	bool isRef() const
	{
		return reference;
	}

	/** Returns true if the static qualifier is set.
	    Function descriptions use this to distinguish static class functions from methods
	    that require an object instance.
	*/
	bool isStatic() const
	{
		return staticType;
	}

	/** Returns true if this has a value category other than void or an unresolved type.
	    This does not check the member layout of a structure or the validity of an address.
	*/
	bool isValid() const
	{
		return type != Types::ID::Void && type != Types::ID::Dynamic;
	}

	Types::ID type = Types::ID::Dynamic;
	bool constant = false;
	bool reference = false;
	bool staticType = false;
};

/** Associates a variable or argument's full name with its basic type. */
struct LoweringSymbol
{
	NamespacedIdentifier id;
	LoweringType typeInfo;
};

/** Describes a function's arguments, result and generated name without owning compiled code.
    Argument names and complexArgumentTypes follow the same order as args. layout holds
    the additional description needed for built-in methods that are expanded during
    code generation. nativeLabel can supply an existing registered function name.
*/
struct LoweringFunction
{
	/** Returns the name used to declare or call this function in MIR intermediate code.

	    Uses nativeLabel when one is supplied. Otherwise the object type, function name and
	    argument/result types are encoded so different supported overloads can be distinguished.
	    objectType identifies the class for a member function; pass an empty ID for a free function.
	*/
	String toMirLabel(const NamespacedIdentifier& objectType) const;

	/** Returns a root label based on resolved argument types, not overload declaration order. */
	String toStableRootMirLabel() const;

	/** Returns the label used when another overload already owns the ordinary MIR label. */
	String toComplexOverloadMirLabel(const NamespacedIdentifier& objectType, const String& fullSignature) const;

	NamespacedIdentifier id;
	LoweringType returnType;
	Array<LoweringSymbol> args;
	StringArray complexArgumentTypes;
	String plainSignature;
	String nativeLabel;
	// Local root binding diagnostic, not part of the function signature or portable ABI.
	String unsafeCallPath;
	ValueTree layout;
};

/** Describes a particular use of a type, including its variable and complex-type names.
    complexId retains the instantiated type, eg. span<float, 4>; baseComplexId identifies
    its family, eg. span. symbolId identifies the variable or argument when one is present.
*/
struct LoweringTypeUse
{
	/** Returns the MIR type used to represent this value during code generation.

	    With pointerIfReference set, a reference is represented as a pointer. Pass false
	    to ask for the referenced value's type instead. Complex values still use pointers.
	    Void and unresolved categories return MIR_T_I8 as a placeholder, not a usable SNEX
	    value type; check the description before generating a value operation.
	*/
	MIR_type_t getMirType(bool pointerIfReference = true) const;

	LoweringType type;
	NamespacedIdentifier symbolId;
	NamespacedIdentifier complexId;
	NamespacedIdentifier baseComplexId;
};

/** Describes a write to one field of a variable's initial value.
    offset is a byte offset into the variable. A non-negative expressionIndex selects
    a child expression of its declaration; -1 uses the immediate scalar in value instead.
    Expression references are indices, not addresses of objects in the producing compiler.
*/
struct LoweringInitialiser
{
	size_t offset = 0;
	Types::ID type = Types::ID::Void;
	VariableStorage value;
	int expressionIndex = -1;
};

/** Contains the information needed to generate MIR intermediate code for a SNEX program.

    ast is the compiler's processed syntax tree. The tables supply the types, function
    signatures, memory layouts and initial values used by that tree, so the code
    generator does not have to parse source text or keep compiler objects alive.
    Saved programs restore the same description before generating code.

    Table keys are the resolved strings used in the tree. They must already exist;
    looking up a missing key does not ask the compiler to create or resolve anything.
*/
struct RuntimeCallbackRequirement
{
	String signatureKey;
	String id;
	String signature;
	String receiverLabel;
};

struct LoweringInput
{
	/** Returns the type description associated with a tree's type or symbol key.
	    If includeTemplate is false, complexId in the returned copy names the base type
	    rather than its template instantiation. Throws a String if the key is absent.
	*/
	LoweringTypeUse getType(const String& key, bool includeTemplate = true) const;
	/** Returns the function description stored for the given resolved signature.
	    Throws a String if the signature is absent; the source parser is never called.
	*/
	LoweringFunction getFunction(const String& key) const;
	/** Returns resolved root declarations keyed by their generated MIR labels. */
	std::map<String, LoweringFunction> getRootFunctions() const;
	/** Returns the variable name and basic type stored under a symbol key.
	    Uses the type table and throws a String if the key is absent.
	*/
	LoweringSymbol getSymbol(const String& key) const;
	/** Returns true if the signature is listed as a function supplied outside this program.
	    This also returns true for entries whose receiver pointer is null. It does not
	    establish whether the function is registered for portable loading.
	*/
	bool isExternalFunction(const String& signature) const;
	/** Returns the borrowed receiver object for an external function, if one is present.
	    Returns nullptr for a missing entry or an entry without a receiver. The object is
	    not owned by this description, and its address cannot be saved as a portable binding.
	*/
	void* getExternalObject(const String& signature) const;

	ValueTree ast;
	std::map<String, String> nativeObjects;
	Array<ValueTree> dataLayouts;
	Array<IndexHelperRequest> indexHelpers;
	std::map<String, LoweringTypeUse> types;
	std::map<String, LoweringFunction> functions;
	std::map<String, Array<LoweringInitialiser>> initialisers;
	std::map<String, void*> externalObjects;
	std::map<String, RuntimeCallbackRequirement> runtimeCallbacks;
};

/** Derived from one finalized lowering input. Never copied with a transformed or decoded AST. */
struct RootFunctionIndex
{
	RootFunctionIndex() = default;
	void build(const LoweringInput& input);
	const std::map<String, LoweringFunction>& getRootFunctions() const { return byLabel; }
	String getFunctionLabel(const NamespacedIdentifier& objectType, const LoweringFunction& function) const;

private:
	struct SignatureLess
	{
		bool operator()(const LoweringFunction* a, const LoweringFunction* b) const;
	};

	std::map<String, LoweringFunction> byLabel;
	// Keys borrow stable map entries. Queries can compare a temporary descriptor without copying its arguments.
	std::map<const LoweringFunction*, String, SignatureLess> bySignature;

	JUCE_DECLARE_NON_COPYABLE(RootFunctionIndex)
};

struct MirDescriptorHelpers
{
	/** Fixed heap operations shared by compiler and portable linkers. No compiler type objects are needed. */
	static const std::map<String, void*>& getHeapImports()
	{
		static const std::map<String, void*> imports = {
			{ "snexHeapTransfer", (void*)Types::HeapStorage::transfer },
			{ "snexHeapResize", (void*)+[](void* owner, int count, int stride, int alignment)
			{
				static_cast<Types::HeapStorage*>(owner)->trySetSize(count, stride, alignment);
			} },
			{ "snexHeapCopy", (void*)+[](void* owner, const void* src, int count, int stride, int alignment)
			{
				static_cast<Types::HeapStorage*>(owner)->tryMakeCopyOf(src, count, stride, alignment);
			} }
		};
		return imports;
	}

	/** MIR appends unnamed items to the same contiguous data section as the named root. */
	static size_t getDataExtent(MIR_context_t ctx, MIR_item_t root)
	{
		auto size = root->u.data->nel * _MIR_type_size(ctx, root->u.data->el_type);
		for (auto next = DLIST_NEXT(MIR_item_t, root); next != nullptr; next = DLIST_NEXT(MIR_item_t, next))
		{
			if (next->item_type == MIR_data_item && next->u.data->name == nullptr)
				size += next->u.data->nel * _MIR_type_size(ctx, next->u.data->el_type);
			else if (next->item_type == MIR_bss_item && next->u.bss->name == nullptr)
				size += next->u.bss->len;
			else if (next->item_type == MIR_ref_data_item && next->u.ref_data->name == nullptr)
				size += _MIR_type_size(ctx, MIR_T_P);
			else if (next->item_type == MIR_lref_data_item && next->u.lref_data->name == nullptr)
				size += _MIR_type_size(ctx, MIR_T_P);
			else
				break;
		}
		return size;
	}

	/** Returns the MIR data name used to reserve storage for a global native-node instance.
	    id is the instance's generated variable name, not the native node's type name.
	*/
	static String getNativeStorageLabel(const String& id)
	{
		return "snex_native_storage_" + id;
	}

	/** Converts a SNEX identifier into the spelling used by generated MIR names.
	    The full compiler and portable code generator must use this same conversion so
	    that function declarations, calls and native registry entries agree.
	*/
	static String getMangledMirIdentifier(const NamespacedIdentifier& id)
	{
		auto name = id.toString().removeCharacters("& ").replaceCharacters("<>,", "___");
		return name.replace("=", "_assign")
		    .replace("~", "_dest")
		    .replace("++", "_inc_")
		    .replace("--", "_dec_")
		    .replace("[]", "_subscript")
		    .replace("::", "_");
	}
};


/** Makes one program's native-function addresses available while MIR links that program.

    The table is borrowed, not copied. Different threads can link different programs
    at the same time, and a nested scope temporarily replaces the table on its thread.
    Leaving the nested scope restores the outer one, including during exception unwinding.
    A scope must be destroyed on the same thread that created it.

    This is only for synchronous load/link operations. First use can allocate thread
    storage, so it must not be used on the audio thread.
*/
struct ScopedMirImportResolver
{
	/** Selects imports for this thread until the scope ends.
	    The table and its entries must remain valid and unmodified for the entire scope.
	*/
	explicit ScopedMirImportResolver(const std::map<String, void*>& imports);
	/** Restores the previous table, or releases the thread's slot if this was the outermost scope. */
	~ScopedMirImportResolver();
	/** Returns the native address registered under label in the current thread's active table.
	    Intended as MIR's import callback. Throws a String if the label is absent or no
	    scope is active; it never falls back to another program's table.
	*/
	static void* resolve(const char* label);

private:
	const std::map<String, void*>* previous = nullptr;
	static ThreadLocalValue<const std::map<String, void*>*> active;

	JUCE_DECLARE_NON_COPYABLE(ScopedMirImportResolver)
};
} // namespace mir
} // namespace snex
