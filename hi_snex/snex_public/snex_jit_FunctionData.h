/*  ===========================================================================
*
*   This file is part of HISE.
*   Copyright 2016 Christoph Hart
*
*   HISE is free software: you can redistribute it and/or modify
*   it under the terms of the GNU General Public License as published by
*   the Free Software Foundation, either version 3 of the License, or
*   (at your option any later version.
*
*   HISE is distributed in the hope that it will be useful,
*   but WITHOUT ANY WARRANTY; without even the implied warranty of
*   MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
*   GNU General Public License for more details.
*
*   You should have received a copy of the GNU General Public License
*   along with HISE.  If not, see <http://www.gnu.org/licenses/>.
*
*   Commercial licences for using HISE in an closed source project are
*   available on request. Please visit the project's website to get more
*   information about commercial licencing:
*
*   http://www.hartinstruments.net/hise/
*
*   HISE is based on the JUCE library,
*   which also must be licenced for commercial applications:
*
*   http://www.juce.com
*
*   ===========================================================================
*/

#pragma once

#include <type_traits>



namespace snex {
namespace jit {
using namespace juce;



class NamespaceHandler;




namespace FunctionValidators
{




template <typename Arg1>
static constexpr bool isValidParameterType(const Arg1& a)
{
	auto ok = !Types::Helpers::isPointerType<Arg1>() || std::is_pointer<Arg1>();

	return ok;
}

template <typename Arg1, typename Arg2> 
static constexpr bool isValidParameterType(const Arg1& a1, const Arg2& a2)
{
	return isValidParameterType(a1) && isValidParameterType(a2);
}

template <typename Arg1, typename Arg2, typename Arg3> 
static constexpr bool isValidParameterType(const Arg1& a1, const Arg2& a2, const Arg3& a3)
{
	return isValidParameterType(a1) && 
		   isValidParameterType(a2) && 
		   isValidParameterType(a3);
}


template <typename Arg1, typename Arg2, typename Arg3, typename Arg4> 
static constexpr bool isValidParameterType(const Arg1& a1, const Arg2& a2, const Arg3& a3, const Arg4& a4)
{
	return isValidParameterType(a1) && isValidParameterType(a3) &&
		isValidParameterType(a2) && isValidParameterType(a4);
}

template <typename Arg1, typename Arg2, typename Arg3, typename Arg4, typename Arg5> 
static constexpr bool isValidParameterType(const Arg1& a1, const Arg2& a2, const Arg3& a3, const Arg4& a4, const Arg5& a5)
{
	return isValidParameterType(a1) && isValidParameterType(a2) &&
		isValidParameterType(a3) && isValidParameterType(a4) && isValidParameterType(a5);
}

}

struct StaticFunctionPointer
{
	String signature;
	String label;
	void* object = nullptr;
	void* function;
	bool isDebugCall = false;
	// Only set for native registrations whose code lifetime is independent of the compiler.
	bool stableImport = false;
};


/** A wrapper around a function. */
struct FunctionData
{
	/** Shared by all descriptors of one concrete function. Dependencies run from callee to caller. */
	struct RealtimeSafety : public ReferenceCountedObject
	{
		using Ptr = ReferenceCountedObjectPtr<RealtimeSafety>;

		/** Propagate a restriction now or when the callee's body is resolved later. */
		void addCaller(RealtimeSafety& caller, const String& callSite);

		/** Keep the first unsafe path and notify live callers once, including in cyclic graphs. */
		void markUnsafe(const String& path);

		/** Return an empty string for a safe function, otherwise its first unsafe call chain. */
		const String& getUnsafePath() const noexcept { return unsafePath; }

	private:
		struct Caller
		{
			WeakReference<RealtimeSafety> target;
			String callSite;
		};

		String unsafePath;
		Array<Caller> callers;
		JUCE_DECLARE_WEAK_REFERENCEABLE(RealtimeSafety);
	};

	/** Start an independent SNEX definition before publishing any descriptor copies. */
	void initialiseRealtimeSafety() { realtimeSafety = new RealtimeSafety(); }

	/** Mark a native operation as unsafe before registering it. */
	void markRealtimeUnsafe();

	/** Return whether this function has no known unsafe operations. Unannotated native calls are trusted. */
	bool isRealtimeSafe() const { return realtimeSafety == nullptr || realtimeSafety->getUnsafePath().isEmpty(); }

	RealtimeSafety::Ptr realtimeSafety;

	struct DefaultParameter: public ReferenceCountedObject
	{
		using List = ReferenceCountedArray<DefaultParameter>;
		
		Symbol id;

		// This inliner will be called with a SyntaxTreeInlineData
		// object and just needs to add a StatementPtr to the args list
		Inliner::Func expressionBuilder;
	};

	template <typename T> void addArgs(bool omitObjPtr=false)
	{
		if(!omitObjPtr || !std::is_same<T, void*>())
			args.add(createIndexedSymbol(0, TypeInfo::fromT<T>()));
	}

	template <typename T1, typename T2> void addArgs(bool omitObjPtr = false)
	{
		if (!omitObjPtr || !std::is_same<T1, void*>())
			args.add(createIndexedSymbol(0, TypeInfo::fromT<T1>()));

		args.add(createIndexedSymbol(1, TypeInfo::fromT<T2>()));
	}

	template <typename T1, typename T2, typename T3> void addArgs(bool omitObjPtr = false)
	{
		if (!omitObjPtr || !std::is_same<T1, void*>())
			args.add(createIndexedSymbol(0, TypeInfo::fromT<T1>()));

		args.add(createIndexedSymbol(1, TypeInfo::fromT<T2>()));
		args.add(createIndexedSymbol(2, TypeInfo::fromT<T3>()));
	}

	void addArgs(const Identifier& argName, const TypeInfo& t)
	{
		args.add(Symbol(id.getChildId(argName), t));
	}

	template <typename ReturnType> static FunctionData createWithoutParameters(const Identifier& id, void* ptr = nullptr)
	{
		FunctionData d;

		d.id = NamespacedIdentifier(id);
		d.returnType = TypeInfo::fromT<ReturnType>();
		d.function = reinterpret_cast<void*>(ptr);

		return d;
	}

	Symbol createIndexedSymbol(int index, TypeInfo t)
	{
		Identifier pId("Param" + juce::String(index));
		return { id.getChildId(pId), t};
	}


	template <typename ReturnType, typename...Parameters> static FunctionData create(const Identifier& id, ReturnType(*ptr)(Parameters...) = nullptr, bool omitObjectPtr=false)
	{
		FunctionData d = createWithoutParameters<ReturnType>(id, reinterpret_cast<void*>(ptr));
		d.addArgs<Parameters...>(omitObjectPtr);
		return d;
	}

	template <typename T> void setFunction(T* typedFunctionPointer)
	{
		function = reinterpret_cast<void*>(typedFunctionPointer);
	}

	void setDefaultParameter(const Identifier& s, const Inliner::Func& expressionBuilder);

	void setDefaultParameter(const Identifier& s, const VariableStorage& immediateValue);

	String toLabel() const;
	static String toMirIdentifier(const NamespacedIdentifier& id);
	String toMirLabel(const NamespacedIdentifier& objectType = {}) const;

	juce::String getCodeToInsert() const;

	juce::String getSignature(const Array<Identifier>& parameterIds = {}, bool useFullParameterIds=true) const;

	operator bool() const noexcept { return function != nullptr; };

	/** Returns false if the function is not const or has a non-const reference argument. */
	bool isConstOrHasConstArgs() const;

	bool isConst() const noexcept
	{
		return const_;
	}

	void setConst(bool isConst_)
	{
		const_ = isConst_;
	}

	bool isResolved() const
	{
		return function != nullptr || inliner != nullptr;
	}

	bool hasTemplatedArgumentOrReturnType() const;

	bool hasUnresolvedTemplateParameters() const;

	FunctionData withParent(const NamespacedIdentifier& newParent) const;

	TypeInfo getOrResolveReturnType(ComplexType::Ptr p);

	Symbol toSymbol() const { return { id, returnType }; }

	String createAssembly() const;

	bool matchIdArgs(const FunctionData& other) const;

	bool matchIdArgsAndTemplate(const FunctionData& other) const;

	bool matchesArgumentTypes(TypeInfo r, const Array<TypeInfo>& argsList, bool checkIfEmpty=false) const;

	bool matchesArgumentTypes(const Array<TypeInfo>& typeList, bool checkIfEmpty=false) const;

	bool matchesArgumentTypes(const FunctionData& otherFunctionData, bool checkReturnType = true) const;

	bool matchesNativeArgumentTypes(Types::ID r, const Array<Types::ID>& nativeArgList) const;

	bool matchesArgumentTypesWithDefault(const Array<TypeInfo>& typeList) const;

	bool hasDefaultParameter(const Symbol& arg) const;

	bool isValid() const;

	Result validateWithArgs(Types::ID r, const Array<Types::ID>& nativeArgList) const;

	Result validateWithArgs(String returnString, const StringArray& argStrings) const;

	Inliner::Func getDefaultExpression(const Symbol& s) const;

	bool matchesTemplateArguments(const TemplateParameter::List& l) const;

	/** Checks if the id matches the constructor syntax (parent name == function name). */
	bool isConstructor() const { return id.getIdentifier() == id.getParent().getIdentifier(); }

	int getSpecialFunctionType() const;

	void replaceBlockWithDynType(ComplexType::Ptr blockTypePtr)
	{
		returnType.replaceBlockWithDynType(blockTypePtr);

		for (auto& a : args)
			a.typeInfo.replaceBlockWithDynType(blockTypePtr);
	}

    template <typename T> bool setInterpretedArgs(int index, T value)
    {
        if(isPositiveAndBelow(index, args.size()))
        {
            if constexpr (std::is_same<T, VariableStorage>())
            {
                args.getReference(index).constExprValue = value;
            }
            else
            {
                auto expectedType = args[0].typeInfo.getType();
                VariableStorage v(value);
                
                if(Types::Helpers::getTypeFromTypeId<T>() != expectedType)
                    v.setWithType(expectedType, (double)value);
                
                args.getReference(index).constExprValue = v;
            }
            
            return true;
        }
            
        return false;
    }
    
    ValueTree createDataLayout(bool addThisPointer) const
    {
        ValueTree c1("Method");
        c1.setProperty("ID", id.getIdentifier().toString(), nullptr);
        c1.setProperty("ReturnType", returnType.toString(false), nullptr);
        
        c1.setProperty("IsResolved", function != nullptr, nullptr);
        
        if(addThisPointer)
        {
            ValueTree t("Arg");
            t.setProperty("ID", "_this_", nullptr);
            t.setProperty("Type", "pointer", nullptr);
            c1.addChild(t, -1, nullptr);
        }
        
        
        
        for(const auto& a: args)
        {
            ValueTree a1("Arg");
            a1.setProperty("ID", a.id.getIdentifier().toString(), nullptr);
            a1.setProperty("Type", Types::Helpers::getCppTypeName(a.typeInfo.getType()), nullptr);
            c1.addChild(a1, -1, nullptr);
        }
        
        return c1;
    }
    
	void setDescription(const juce::String& d, const StringArray& parameterNames = StringArray())
	{
		description = d;

		for (int i = 0; i < args.size(); i++)
		{
			if(parameterNames[i].isNotEmpty())
				args.getReference(i).id = NamespacedIdentifier(parameterNames[i]);
		}
	}

	using DocItem = hise::ValidatedJSON::MetadataItem;
	using DocFields = std::initializer_list<DocItem::InitList>;

	/** Attach documentation to an inferred signature. A non-void result must be documented first. */
	juce::Result setDocumentation(DocItem::InitList summary, DocFields fields);
	/** Shorthand for ordered id/description pairs, validated like the full metadata syntax. */
	using DocField = std::pair<const char*, juce::String>;
	using DocPairs = std::initializer_list<DocField>;
	void document(const juce::String& summary, DocPairs fields = {}, const juce::String& example = {});
	juce::String getDocumentation(bool includeExample = false) const;

	/** Attach an existing registration without changing its generic types or the concrete signature. */
	juce::Result applyDocumentation(DocItem::Ptr doc);
#if HISE_INCLUDE_SNEX_API_DOCS
	/** Compare native overloads without renaming arguments or evaluating a template. */
	bool matchesApiDeclaration(const DocItem& method, const DocItem& owner) const;
	static bool matchesApiType(const String& spelling, const TypeInfo& native,
	                           const DocItem& method, const DocItem& owner);
#endif

	DocItem::Ptr documentation;
	juce::String description;

	/** the function ID. */
	NamespacedIdentifier id;

	/** If this is not null, the function will be a member function for the given object. */
	void* object = nullptr;

	/** the function pointer. Use call<ReturnType, Args...>() for type checking during debugging. */
	void* function = nullptr;

	size_t numBytes = 0;

	/** The return type. */
	TypeInfo returnType;

	/** Canonical host signature before block conversion, used by native export. */
	String runtimeSignature;

	/** Whether this resolved runtime callable is removed by NoDebugCalls. */
	bool isDebugCall = false;

	/** whether the function has any side effects. */
	bool const_ = false;
	bool constexpr_ = false;

	Array<TemplateParameter> templateParameters;

	using Argument = Symbol;

	/** The argument list. */
	Array<Argument> args;

	// Preserve complex argument names when MIR parses signatures without a type registry.
	StringArray mirComplexArgumentTypes;

	/** A pretty formatted function name for debugging purposes. */
	juce::String functionName;

	DefaultParameter::List defaultParameters;

	/** Frontend expansion or native lowering marker for this function. */
	Inliner::Ptr inliner;

	// Set this to true to always avoid inlining
	bool neverInline = false;

	bool canBeInlined() const
	{
		return !neverInline && inliner != nullptr && inliner->hasHighLevelInliner();
	}

	Result inlineFunction(InlineData* d) const
	{
		jassert(canBeInlined());

		if (inliner != nullptr)
			return inliner->process(d);

		return Result::fail("Can't inline");
	}

	void callVoidDynamic(VariableStorage* args, int numArgs) const;

	VariableStorage callDynamic(VariableStorage* args, int numArgs) const;

    VariableStorage callInterpreted(VariableStorage* args, int numArgs) const;
    
	template <typename... Parameters> void callVoid(Parameters... ps) const
	{
		if (function != nullptr)
		{
			if (object != nullptr)
				callVoidUnchecked(object, ps...);
			else
				callVoidUnchecked(ps...);
		}
	}

	template <typename... Parameters> void callVoidUnchecked(Parameters... ps) const
	{
		using signature = void(*)(Parameters...);

		auto f_ = (signature)function;
		f_(ps...);
	}

	template <typename... Parameters> void callVoidUncheckedWithObject(Parameters... ps) const
	{
		jassert(object != nullptr);
		jassert(function != nullptr);
		using signature = void(*)(void*, Parameters...);

		auto f_ = (signature)function;
		f_(object, ps...);
	}

	template <typename ReturnType, typename... Parameters> ReturnType callUncheckedWithObject(Parameters... ps) const
	{
		jassert(object != nullptr);
		jassert(function != nullptr);

		using signature = ReturnType(*)(void*, Parameters...);
		auto f_ = (signature)function;
		return static_cast<ReturnType>(f_(object, ps...));
	}

	template <typename ReturnType, typename... Parameters> ReturnType callUnchecked(Parameters... ps) const
	{
		using signature = ReturnType(*)(Parameters...);
		auto f_ = (signature)function;
		return static_cast<ReturnType>(f_(ps...));
	}

	template <typename ReturnType, typename... Parameters> ReturnType call(Parameters... ps) const
	{
		// return type must be pointer for complex objects
		jassert(FunctionValidators::isValidParameterType(ReturnType()));

		// arguments must be pointer for complex objects...
		jassert(FunctionValidators::isValidParameterType(ReturnType(), ps...));

		if(object != nullptr)
			return callInternal<ReturnType>(object, ps...);
		else
			return callInternal<ReturnType>(ps...);
	}

private:

	template <typename ReturnType, typename... Parameters> ReturnType callInternal(Parameters... ps) const
	{
		if (function != nullptr)
			return callUnchecked<ReturnType, Parameters...>(ps...);
		else
			return ReturnType();
	}
};


class Compiler;

/** A interface class that can be added to a global scope and will be used to transform the code
	before it's compiled. The String processing will take place just before the preprocessor. You can
	safely throw a UriError on an error and it will be captured and reported as error message. */
struct CodeTransformer: public ReferenceCountedObject
{
	using Ptr = ReferenceCountedObjectPtr<CodeTransformer>;
	using List = ReferenceCountedArray<CodeTransformer>;

	CodeTransformer() = default;

	virtual ~CodeTransformer() = default;
	virtual void processCode(Compiler& c, juce::String& s) = 0;

	JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(CodeTransformer);
};

/** A code transformer that creates free function wrappers to a set of FunctionData slots. 
 *  
 *  You can combine multiple of those and only the first one will create the instance definition
 *  so you don't end up with multiple symbols (granted that both type string and ID match).
 * 
 *  For a readymade set of scriptnode callbacks, check the ScriptnodeCallbacks::createCodeTransformer
 *  function which creates free function wrapper for every callback that the given code defines. */
struct FreeFunctionAnnotator : public CodeTransformer
{
	FreeFunctionAnnotator();

	String instanceTypeString; // This must be the exact type string that the SNEX compiler uses
	Identifier instanceId;     // This must be a valid C++ identifier that is used in the root scope definition, defaults to "instance".

	Array<FunctionData> freeFunctions;

	struct TemplateExpandData
	{
		FunctionData function;
		std::vector<int> templateConstants;
		bool includeTemplateParameter = true;
	};

	Array<TemplateExpandData> templatedFunctions;

	void processCode(Compiler& c, String& code);
};

struct FunctionCollectionBase : public ReferenceCountedObject
{
	using Ptr = ReferenceCountedObjectPtr<FunctionCollectionBase>;

	virtual ~FunctionCollectionBase() { jassert(liveRoots.isEmpty()); }

	/** One ordered lifetime step. Native hooks run directly in C++; SNEX bodies are resolved
	    against the linked backend using the concrete receiver and lexical method IDs. */
	struct NativeRoot
	{
		Identifier id;
		size_t offset = 0;
		size_t size = 0;
		std::function<Result(void*)> construct;
		void (*destruct)(void*) = nullptr;
		String receiver;
		NamespacedIdentifier constructorId, destructorId;
		bool boundPlacement = false;
	};

	/** Optional initial storage for sequential, offline instances of one linked program.
	    Capture before placement construction. Never copy a live native object or relocate linked addresses. */
	struct InitialState
	{
		InitialState() = default;
		Result beginInstance();
		void endInstance();

	private:
		friend struct FunctionCollectionBase;
		Ptr program;
		Array<NativeRoot> constructors;
		std::vector<std::pair<void*, MemoryBlock>> globals;
		JUCE_DECLARE_NON_COPYABLE(InitialState)
	};

	Result initialiseNativeRoots(const Array<NativeRoot>& roots, InitialState* initial = nullptr);

	/** Only a published, self-contained program may construct another independent collection. */
	virtual Result instantiate(Ptr&) const { return Result::fail("Backend does not support instantiation"); }

	virtual FunctionData getFunction(const NamespacedIdentifier& functionId) = 0;

	/** Optional binding-time diagnostics. Keep these out of the runtime callback collection. */
	struct CallbackSafety
	{
		using Slot = SnexCallableObjectBase::FunctionCollection::CallbackSlot;
		std::array<String, (int)Slot::numCallbacks> paths;
		String unsafeParameter;
	};

	/** Resolve raw pointers without enforcing realtime safety. Use JitObject to validate audio bindings. */
	virtual void initialiseScriptnodeFunctions(SnexCallableObjectBase::FunctionCollection& fc,
	                                           CallbackSafety* safety = nullptr);
	
	virtual VariableStorage getVariable(const Identifier& id) const = 0;

	void* getMainObjectPtr();

	virtual size_t getMainObjectSize() const = 0;

	virtual void* getVariablePtr(const Identifier& id) const = 0;

	struct RootStorage
	{
		void* address = nullptr;
		size_t size = 0;
		String type;
	};

	// Only collections with separately addressable root symbols support borrowing.
	virtual RootStorage getRootStorage(const Identifier&) const { return {}; }

	virtual juce::String dumpTable() = 0;

	virtual Array<NamespacedIdentifier> getFunctionIds() const = 0;

	virtual Array<Symbol> getAllVariables() const = 0;

	virtual ValueTree getDataLayout(int dataIndex) const { return {}; }

	virtual var evaluateExpressionAtLocation(const UriLocation::WithExpression& expression) { return var(); }

protected:

	static NamespacedIdentifier getMainId();
	// Native placement needs local storage even when the backend cannot lend its roots.
	virtual RootStorage getNativeRootStorage(const Identifier& id) const { return getRootStorage(id); }
	virtual FunctionData resolveLifecycleBody(const String&, const NamespacedIdentifier&) { return {}; }
	void destroyNativeRoots();

private:
	struct LiveRoot
	{
		void* address;
		void* function;
		void* context;
	};
	Array<LiveRoot> liveRoots;
};


struct TemplateObject
{
	struct ConstructData
	{
		bool expectTemplateParameterAmount(int expectedSize) const
		{
			if (!TemplateParameter::ListOps::matchesParameterAmount(tp, expectedSize))
			{
				juce::String s;

				s << "template amount mismatch: ";
				s << juce::String(tp.size());
				s << ", expected: " << juce::String(expectedSize);

				*r = Result::fail(s);
				return false;
			}

			return true;
		}

		bool expectIsComplexType(int argIndex) const
		{
			auto t = tp[argIndex];

			if (!t.type.isComplexType())
			{
				juce::String s;
				s << "template parameter mismatch: ";
				s << t.type.toString();
				s << " expected: complex type";
				*r = Result::fail(s);
				return false;
			}

			return true;
		}

		bool expectType(int argIndex) const
		{
			auto t = tp[argIndex];

			if (t.type.isInvalid())
			{
				juce::String s;
				s << "template parameter mismatch: expected type";
				*r = Result::fail(s);
				return false;
			}

			return true;
		}

		bool expectIsNumber(int argIndex) const
		{
			auto t = tp[argIndex];

			if (t.type.isValid())
			{
				juce::String s;
				s << "template parameter mismatch: ";
				s << t.type.toString();
				s << " expected: integer literal";
				*r = Result::fail(s);
				return false;
			}

			return true;
		}

		bool expectNotIntegerValue(int argIndex, int illegalNumber) const
		{
			if (!expectIsNumber(argIndex))
				return false;

			auto t = tp[argIndex];

			if (t.constant == illegalNumber)
			{
				*r = Result::fail("Illegal template argument: " + juce::String(illegalNumber));
				return false;
			}

			return true;
		}

		ConstructData(const TemplateInstance& id_) :
			id(id_)
		{};

		NamespaceHandler* handler;
		TemplateInstance id;
		TemplateParameter::List tp;
		mutable juce::Result* r;
	};

	using ClassConstructor = std::function<ComplexType::Ptr(const ConstructData&)>;
	using FunctionConstructor = std::function<void(const ConstructData&)>;
	using FunctionArgumentCollector = std::function<TypeInfo::List(void)>;

	bool operator==(const TemplateObject& other) const
	{
		return id == other.id && argList.size() == other.argList.size();
	}

	TemplateObject() :
		id({}, {})
	{};

	TemplateObject(const TemplateInstance& id_) :
		id(id_)
	{};

	TemplateInstance id;
	String description;
#if HISE_INCLUDE_SNEX_API_DOCS
	void setApiMetadata(FunctionData::DocItem::Ptr metadata);
	FunctionData::DocItem::Ptr apiMetadata;
#endif
	ClassConstructor makeClassType;
	FunctionConstructor makeFunction;
	FunctionArgumentCollector functionArgs;
	TemplateParameter::List argList;
};

struct ComplexTypeWithTemplateParameters
{
	virtual ~ComplexTypeWithTemplateParameters() {};

	virtual TemplateParameter::List getTemplateInstanceParameters() const = 0;
};

struct TemplatedComplexType : public ComplexType,
						      public ComplexTypeWithTemplateParameters
{
	TemplatedComplexType(const TemplateObject& c_, const TemplateObject::ConstructData& d_) :
		c(c_),
		d(d_),
		fingerprint(createFingerprint())
	{

	}

	/** Return the original template name for structural substitution in an alias target. */
	const NamespacedIdentifier& getTemplateClassId() const { return c.id.id; }

	ComplexType::Ptr createTemplatedInstance(const TemplateParameter::List& suppliedTemplateParameters, juce::Result& r);

	size_t getRequiredByteSize() const override { return 0; }

	size_t getRequiredAlignment() const override { return 0; }

    ValueTree createDataLayout() const override
    {
        
        return {};
    }
    
	var dumpAsJSON(void*, void*) const override { return var(); };

	void dumpTable(juce::String&, int&, void*, void*) const override {}

	Result initialise(InitData d) { return Result::ok(); };

	InitialiserList::Ptr makeDefaultInitialiserList() const { return nullptr; }

	ComplexType::Ptr createSubType(SubTypeConstructData* sd) override;

	void registerExternalAtNamespaceHandler(NamespaceHandler* handler)
	{

	}

	bool forEach(const TypeFunction&, Ptr, void*) { return false; }

	// The display name omits dependent arguments. Interning by name alone can replace an
	// outer chain by its inner chain, or merge two ranges bound to different targets.
	bool matchesOtherType(const ComplexType& other) const override
	{
		auto rhs = dynamic_cast<const TemplatedComplexType*>(&other);
		if (rhs == nullptr)
			return false;

		// A match (or an unavailable fingerprint) still requires full structural equality.
		if (fingerprint != rhs->fingerprint && fingerprint != 0 && rhs->fingerprint != 0)
			return false;

		if (!(c.id == rhs->c.id) || d.tp.size() != rhs->d.tp.size())
			return false;

		for (int i = 0; i < d.tp.size(); ++i)
		{
			const auto& a = d.tp.getReference(i);
			const auto& b = rhs->d.tp.getReference(i);
			if (a.argumentId != b.argumentId || a.variadic != b.variadic || a != b
				|| a.type.getTemplateId() != b.type.getTemplateId()
				|| a.type.isConst() != b.type.isConst() || a.type.isRef() != b.type.isRef())
				return false;
		}
		return true;
	}

	// Plain names lack the "template " prefix. matchesPlainId already checked the alias.
	bool matchesPlainName(const NamespacedIdentifier&) const override { return false; }

	juce::String toStringInternal() const override
	{
		return "template " + c.id.toString();
	}

	TemplateParameter::List getTemplateInstanceParameters() const override
	{
		return d.tp;
	}

private:

	/** Summarise immutable argument structure once, using zero for unsupported comparisons. */
	uint32 createFingerprint() const;

	TemplateObject c;
	TemplateObject::ConstructData d;
	const uint32 fingerprint;

	JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(TemplatedComplexType);
	JUCE_DECLARE_WEAK_REFERENCEABLE(TemplatedComplexType);
};



} // end namespace jit
} // end namespace snex

