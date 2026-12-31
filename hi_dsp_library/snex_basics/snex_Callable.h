/*  ===========================================================================
*
*   This file is part of HISE.
*   Copyright 2016 Christoph Hart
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
*   Commercial licenses for using HISE in an closed source project are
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

namespace scriptnode { struct OpaqueNode; }

namespace snex {
using namespace Types;

struct ProjectNodeProvider;

/** A generic wrapper around a callable object.

This is used as interface class when jumping between HiseScript and SNEX.
*/
struct Callable
{
	static constexpr int NumMaxArguments = 3;

	struct Signature
	{
		Signature()
		{
			for (auto& a : args)
				a = Types::ID::Dynamic;
		}

		operator bool() const
		{
			return returnType != Types::ID::Dynamic;
		}

		bool operator==(const Signature& other) const
		{
			if (!(bool)this || !(bool)other)
				return true;

			if (getNumArgs() != other.getNumArgs())
				return false;

			if (returnType != other.returnType)
				return false;

			for (int i = 0; i < getNumArgs(); i++)
				if (args[i] != other.args[i])
					return false;

			return true;
		}

		Signature withReturnType(Types::ID t) const;
		Signature withArgument(Types::ID t) const;
		int getNumArgs() const;

		String getFunctionSignature(const Identifier& methodName) const;

		Types::ID returnType = Types::ID::Dynamic;
		std::array<Types::ID, NumMaxArguments> args;
	};

	Callable()
	{
		for (auto& a : args)
			a = Types::ID::Dynamic;
	}
	

	/** parses a std::function<T> like syntax `int(double,int)` to a callable signature. */
	static Signature parseSignature(const String& s);

	static block bufferToBlock(const var& value)
	{
		if (auto buffer = value.getBuffer())
			return block(buffer->begin(), buffer->size);

		jassertfalse;
		return {};
	}

	template <typename RT, typename... Ts> static RT callStatic(void* obj, Ts... args)
	{
		auto typed = static_cast<Callable*>(obj);
		writeArguments(*typed, std::index_sequence_for<Ts...>{}, args...);
		struct ClearBorrowedBlocks
		{
			Callable& callable;

			~ClearBorrowedBlocks()
			{
				for (int i = 0; i < callable.numArgs; i++)
					if (callable.argumentTypes[i] == Types::ID::Block)
						callable.args[i].getBuffer()->invalidateReference();
			}
		} clearBorrowedBlocks { *typed };

		auto v = typed->callback(var::NativeFunctionArgs(typed->thisObj, typed->args.data(), typed->numArgs));

		if constexpr (std::is_same_v<RT, block>)
		{
			typed->setBlockReturn(v);
			return typed->returnBlock;
		}
		else if constexpr (std::is_same_v<RT, void*>)
		{
			if (typed->returnType == Types::ID::Block)
			{
				typed->setBlockReturn(v);
				return &typed->returnBlock;
			}

			jassertfalse;
			return nullptr;
		}
		else if constexpr (!std::is_same_v<RT, void>)
		{
			return (RT)v;
		}
		else
		{
			return;
		}
	}

	template <typename RT, typename... Ts> RT call(Ts... args) const
	{
		return callStatic<RT, Ts...>(const_cast<Callable*>(this), args...);
	}

	void fillSignature(const Signature& s);
	Signature toSignature() const;

	/** Returns the native thunk for this signature, or nullptr for unsupported argument types. */
	void* getNativeFunctionPointer() const
	{
		switch (returnType)
		{
		case Types::ID::Void:    return getNativeFunctionPointerFor<void>(argumentTypes.data(), numArgs);
		case Types::ID::Integer: return getNativeFunctionPointerFor<int>(argumentTypes.data(), numArgs);
		case Types::ID::Float:   return getNativeFunctionPointerFor<float>(argumentTypes.data(), numArgs);
		case Types::ID::Double:  return getNativeFunctionPointerFor<double>(argumentTypes.data(), numArgs);
		case Types::ID::Block:   return getNativeFunctionPointerFor<void*>(argumentTypes.data(), numArgs);
		default:                 return nullptr;
		}
	}

	var call(const var::NativeFunctionArgs& args) const;

	bool addArgs(Types::ID t);
	const Types::ID* getArgumentTypes() const;
	int getNumArguments() const;

	var::NativeFunction callback;
	var thisObj;

	Types::ID returnType = Types::ID::Dynamic;

	static bool isValidCallableTree(const UriLocationTree& tree);

private:

	template <typename RT, typename... Args>
	static void* getNativeFunctionPointerFor(const Types::ID* types, int remaining)
	{
		if (remaining == 0)
			return (void*)Callable::callStatic<RT, Args...>;

		if constexpr (sizeof...(Args) < NumMaxArguments)
		{
			switch (types[0])
			{
			case Types::ID::Integer: return getNativeFunctionPointerFor<RT, Args..., int>(types + 1, remaining - 1);
			case Types::ID::Float:   return getNativeFunctionPointerFor<RT, Args..., float>(types + 1, remaining - 1);
			case Types::ID::Double:  return getNativeFunctionPointerFor<RT, Args..., double>(types + 1, remaining - 1);
			case Types::ID::Block:   return getNativeFunctionPointerFor<RT, Args..., void*>(types + 1, remaining - 1);
			default:                 break;
			}
		}

		return nullptr;
	}

	int numArgs = 0;
	std::array<Types::ID, NumMaxArguments> argumentTypes;
	std::array<var, NumMaxArguments> args;

	template <size_t... Indices, typename... Ts>
	static void writeArguments(Callable& data, std::index_sequence<Indices...>, Ts... args)
	{
		(data.setArgument(Indices, VariableStorage(args)), ...);
	}

	void setArgument(int index, VariableStorage value);
	bool setBlockReturn(const var& value);

	block returnBlock;
};

/** The base class for callable objects - either a wrapped snex::JitObject or a FrontendSnexObject. */
struct SnexCallableObjectBase : public ReferenceCountedObject,
								public ExternalDataHolder
{
	struct Holder;

	struct RuntimeCallable
	{
		bool operator==(const RuntimeCallable& other) const
		{
			return classId == other.classId &&
				   methodName == other.methodName &&
				   callback.toSignature() == other.callback.toSignature();
		}

		operator bool() const { return (bool)callback.callback; }

		String getFunctionSignature() const;

		bool realtimeSafe = true;
		bool isDebugCall = false;
		Identifier classId;
		Identifier methodName;
		Callable callback;

		static constexpr char FormatVersion = 0x01;
		static constexpr char HeaderByte = 0x92;
		static constexpr char BeginMarker = 0x82;
		static constexpr char EndMarker = 0x83;
		static constexpr char LastByte = 0x93;

		RuntimeCallable withSignature(const String& sig) const
		{
			auto copy = *this;
			copy.callback.fillSignature(Callable::parseSignature(sig));
			return copy;
		}

		bool writeToOutputStream(OutputStream& os) const;
		static RuntimeCallable readFromStream(InputStream& is, bool readByteMarker);
		static void writeList(const std::vector<RuntimeCallable>& list, OutputStream& os, int apiVersion);
		static std::vector<RuntimeCallable> createList(InputStream& is, int expectedApiVersion, Result* r);
		static RuntimeCallable createClassDotMethod(const String& signature, const var::NativeFunction& callback);
	};

	using RuntimeCallableList = std::vector<RuntimeCallable>;

	struct FunctionCollection
	{
		using ChannelMask = scriptnode::StaticNodeProperties::ChannelMask;

		struct ParameterCall
		{
			static int getParameterCallbackIndex(const String& name)
			{
				return name.startsWith("setParameter") ? name.getTrailingIntValue() : -1;
			}

			ParameterCall(int parameterIndex_, void* obj_, void* f_) :
				parameterIndex(parameterIndex_),
				obj(obj_),
				f(f_)
			{}

			static void callWrapped(void* callWrapperPtr, double v)
			{
				auto typed = static_cast<ParameterCall*>(callWrapperPtr);

				// use callRawPtr for parameters without an object pointer!
				jassert(typed->obj != nullptr);

				auto typedFunction = reinterpret_cast<void(*)(void*, double)>(typed->f);
				typedFunction(typed->obj, v);
			}

			static void callRawPtr(void* functionPtr, double value)
			{
				auto typed = reinterpret_cast<void(*)(double)>(functionPtr);
				typed(value);
			}

			static void unresolved(void* obj, double value)
			{
				auto snObj = static_cast<SnexCallableObjectBase*>(obj);
				jassertfalse;
			}

			int parameterIndex = 0;
			void* obj;
			void* f;
		};

		enum class CallbackSlot
		{
			unknown = 0,
			prepare,
			reset,
			handleHiseEvent,
			processFrame1,
			processFrame2,
			processFrameDyn,
			process1,
			process2,
			processDyn,
			setExternalData,
			handleModulation,
			connectToRuntimeTarget,
			numCallbacks
		};

		struct ProcessingChannels
		{
			void add(CallbackSlot slot);
			ChannelMask block = ChannelMask::UndefinedMask;
			ChannelMask frame = ChannelMask::UndefinedMask;
		};

		FunctionCollection();

		operator bool() const
		{
			if (nodeProperties.initialised)
				return nodeProperties.ok;

			return functions[(int)CallbackSlot::prepare].second != nullptr &&
			       functions[(int)CallbackSlot::reset].second != nullptr;
		}

		static String getCallbackSignatureList(const std::vector<CallbackSlot>& cb);

		/** Legacy consumers require paired callbacks. Dispatch uses the individual masks. */
		ChannelMask getChannelConfig() const;
		ProcessingChannels getProcessingChannels() const { return channels; }

		void initialise();

		void clear();

		Result getReport() const;

		std::array<std::pair<void*, void*>, (int)CallbackSlot::numCallbacks> functions;
		std::vector<ParameterCall> parameterFunctions;

		static bool isCableFunction(const String& name)
		{
			return name.startsWith("snexCableValue") || name.startsWith("snexCableBind");
		}

		struct CablePlacement
		{
			ParameterCall value { -1, nullptr, nullptr };
			ParameterCall binder { -1, nullptr, nullptr };
		};
		std::map<int, CablePlacement> cablePlacements;
		Result cableStatus = Result::ok();
		void addCableFunction(const String& name, void* receiver, void* function, bool valid);
		Result bindCables() const;
		scriptnode::StaticNodeProperties nodeProperties;

		bool isEmpty() const;

	private:
		ProcessingChannels channels;
	};

	/** This is passed to any static SnexCallableObjectBase::Ptr T::create() function. */
	struct CreateData
	{
		enum class Context
		{
			RawFunctions,
			ScriptnodeCallbacks,
			WrappedTemplateNode
		};

		

		String getProcessorId() const { return url.second.processorId; }
		String getUri() const { return url.second.uri; }
		String getInstanceId() const { return url.first; }
		String getCodeFromFileUri() const;

		bool isPolyphonic() const { return polyHandler != nullptr && polyHandler->isEnabled(); }

		CreateData withUri(const String& uri) const;
		CreateData withInstanceId(const String& instanceId) const;
		CreateData withContext(Context c) const;
		CreateData withPolyHandler(PolyHandler* p) const;
		CreateData withParameters(std::vector<scriptnode::parameter::pod>& parameters) const;
		CreateData withParameter(const scriptnode::parameter::pod& parameter) const;
		CreateData withParameters(const StringArray& parameterIds) const;
		CreateData withParameters(int numAnonymousParameters) const;

		CreateData withNumChannels(int numChannels) const;
		CreateData withOptimizations(const StringArray& optimizations) const;

		Holder* owner = nullptr;
		File rootDirectory;
		std::shared_ptr<ProjectNodeProvider> projectNodes;
		UriLocation::WithExpression url;

		int numChannels = 2;
		std::vector<scriptnode::parameter::pod> parameters;
		StringArray parameterUnits;
		Context context = Context::RawFunctions;
		StringArray optimizations;
		var preprocessors;
		PolyHandler* polyHandler = nullptr;

		/** Ordered namespace prefix of a prelinked authoring source, never inferred from user code. */
		StringArray linkedNamespaces;
		/** Original source lines for prelinked authoring code. Not part of the exported payload. */
		std::vector<hise::UriLocation> sourceLines;
	};

	using Ptr = ReferenceCountedObjectPtr<SnexCallableObjectBase>;
	using List = ReferenceCountedArray<SnexCallableObjectBase>;
	using CreateFunction = std::function<Ptr(const CreateData&)>;
	using MatchFunction = std::function<bool(const Identifier&)>;

	/** This class creates SnexCallableObjectBase objects that can be used in a dynamic scripting context (eg. Hisescript).
	*
	*	There are two implementations: the backend factory will create SNEX based objects and the frontend factory instantiates
	*	C++ code classes that are generated on export.
	*/
	struct Factory : public ReferenceCountedObject
	{
		virtual ~Factory() = default;

		template <typename T> void registerType()
		{
			items.push_back(T::create);
		}

		SnexCallableObjectBase::Ptr create(const CreateData& cd);

		void rebuild();
		virtual Identifier getFactoryId() const = 0;

	protected:

		virtual void registerTypes() = 0;

		List createdObjects;
		std::vector<CreateFunction> items;
	};

	/** This is the main holder (usually the JavascriptProcessor) that manages the object creation. */
	struct Holder
	{
		virtual ~Holder() = default;

		/** This will create a factory based on the build context. */
		std::unique_ptr<Factory> getSnexCallableObjectFactory();
	};

	SnexCallableObjectBase(const CreateData& cd_) :
	  cd(cd_),
	  lastCompileResult(Result::fail("uninitialised"))
	{}

	var call(const Identifier& id, const var::NativeFunctionArgs& a) const;

	/** Discard the previous script's runtime bindings and any dependent compiled state. */
	virtual void clearRuntimeCallables();

	/** Call this to add a runtime callable function that can be invoked from this object.

		This can be used to call back into scripting functions from SNEX / C++!.

		Restrictions: native types only (for now), up to 3 arguments.
	*/
	bool addRuntimeCallable(const RuntimeCallable& f);

	/** Complete runtime binding setup; backend sessions compile SNEX at this point. */
	virtual void finaliseRuntimeCallables() {};

	/** Override this and initialise the scriptnode functions. */
	virtual Result initialiseScriptnodeFunctions() = 0;

	virtual void initialise(scriptnode::ObjectWithValueTree*) {};

	void setExternalDataHolder(ExternalDataHolder* holder);
	int getNumDataObjects(ExternalData::DataType type) const override;
	Table* getTable(int index) override;
	SliderPackData* getSliderPack(int index) override;
	MultiChannelAudioBuffer* getAudioFile(int index) override;
	FilterDataObject* getFilterData(int index) override;
	SimpleRingBuffer* getDisplayBuffer(int index) override;
	bool removeDataObject(ExternalData::DataType type, int index) override;
	void linkTo(ExternalData::DataType type, ExternalDataHolder& src, int srcIndex, int dstIndex) override;

	void bumpCompileCounter();;
	int getUsedCounter() const noexcept { return usedCounter; }

	struct CallWrapper
	{
		CallWrapper() = default;
		CallWrapper(const CallWrapper&) = delete;
		CallWrapper& operator=(const CallWrapper&) = delete;
		CallWrapper(CallWrapper&&) = delete;
		CallWrapper& operator=(CallWrapper&&) = delete;

		virtual ~CallWrapper();

		void setObject(SnexCallableObjectBase::Ptr b);
		Array<Identifier> getFunctionIds() const;

		bool checkIfStale(FunctionCollection::CallbackSlot cb);
		bool checkIfStale(int index) const;

		FunctionCollection::ChannelMask getChannelConfigMask() const;
		FunctionCollection::ChannelMask getBlockChannels() const;
		FunctionCollection::ChannelMask getFrameChannels() const;
		std::pair<void*, void*> getScriptnodeCallback(FunctionCollection::CallbackSlot cb) const;
		const FunctionCollection::ParameterCall* getScriptnodeParameterCallback(int parameterIndex) const;
		bool getIndexAndNumArgsForSnexFunction(const Identifier& id, int& index, int& numArgs) const;
		var call(int index, const var::NativeFunctionArgs& args);

		void createParameters(scriptnode::ParameterDataList& data);

		void initialise(scriptnode::ObjectWithValueTree* d) 
		{
			if (obj != nullptr)
				obj->initialise(d);
		};

		const FunctionCollection* getScriptnodeFunctions() const { return obj != nullptr ? &obj->scriptnodeFunctions : nullptr; }

		bool isPolyphonic() const { return obj != nullptr && obj->cd.isPolyphonic(); }

		Ptr obj;
		mutable Array<uint64> lastCompileCounter;
		mutable std::array<uint64, (int)FunctionCollection::CallbackSlot::numCallbacks> scriptnodeCompileCounter;
	};

	bool forEachFunction(const std::function<bool(const std::pair<Identifier, Callable>&)>& f) const;
	bool forEachRuntimeCallable(const std::function<bool(const RuntimeCallable&)>& f) const;
	bool forEachScriptnodeFunction(const std::function<bool(const std::pair<FunctionCollection::CallbackSlot, void*>)>& f) const;

	void setBackend(const Identifier& id);
	Identifier getBackend() const { return backend; }

	Result getLastCompileResult() const { return lastCompileResult; }

protected:

	FunctionCollection scriptnodeFunctions;

	/** @internal */
	virtual void registerCallbacks() = 0;

	std::vector<std::pair<Identifier, Callable>> functionMap;
	RuntimeCallableList runtimeCallables;

	uint64 compileCounter = 1;
	Result lastCompileResult;

	const CreateData cd;

private:

	Identifier backend;

	WeakReference<ExternalDataHolder> externalDataSource;
	int usedCounter = 0;
};

/** Host-owned project catalogue. Each successful create has a matching destroy on the same provider. */
struct ProjectNodeProvider
{
	using Channels = SnexCallableObjectBase::FunctionCollection::ProcessingChannels;
	virtual ~ProjectNodeProvider() = default;
	virtual juce::StringArray ids() const = 0;
	virtual juce::StringArray parameters(const juce::String& id) const = 0;
	virtual Channels channels(const juce::String& id) const = 0;
	virtual juce::Result create(const juce::String& id, bool poly, scriptnode::OpaqueNode& node) = 0;
	virtual void destroy(scriptnode::OpaqueNode& node) = 0;
};

/** The base class for C++ classes that were autogenerated from SNEX files. */
struct HardcodedSnexObject;

template <bool Enabled> struct ScopedRuntimeContext
{
	explicit ScopedRuntimeContext(HardcodedSnexObject&) noexcept {}
};

template <> struct ScopedRuntimeContext<true>
{
	explicit ScopedRuntimeContext(HardcodedSnexObject& owner) noexcept : previous(current)
	{
		current = &owner;
	}

	~ScopedRuntimeContext() noexcept { current = previous; }

	static inline thread_local HardcodedSnexObject* current = nullptr;

private:
	HardcodedSnexObject* previous;
	JUCE_DECLARE_NON_COPYABLE(ScopedRuntimeContext)
};

struct HardcodedSnexObject : public SnexCallableObjectBase
{
	using SnexCallableObjectBase::SnexCallableObjectBase;

	/** Debug calls are fixed at export time, independent of the host's runtime flags. */
	virtual bool hasDebugCalls() const { return true; }

protected:

	template <typename RT, typename... Ts> void registerCallback(const Identifier& id, const var::NativeFunction& f)
	{
		Callable cb;
		cb.returnType = Types::Helpers::getTypeFromTypeId<RT>();
		cb.callback = f;
		addVariadicArgs<Ts...>(cb);
		functionMap.push_back({ id, cb });
	}

	Result buildIndexes(const StringArray& signatures);
	std::vector<int> runtimeIndexes;

public:
	/** Generated proxies have no instance state. The outermost native entry establishes the receiver. */
	struct RuntimeDispatch
	{
		template <int Index, typename RT, typename... Ts> static RT call(Ts... args)
		{
			auto* owner = ScopedRuntimeContext<true>::current;
			if (owner == nullptr || !isPositiveAndBelow(Index, owner->runtimeIndexes.size()))
			{
				// Only reachable outside a bound entry point, e.g. a call during construction.
				jassertfalse;
				return RT();
			}
			auto& cb = owner->runtimeCallables[owner->runtimeIndexes[Index]].callback;
			return Callable::callStatic<RT, Ts...>(&cb, args...);
		}
	};

	void clearRuntimeCallables() override
	{
		runtimeIndexes.clear();
		scriptnodeFunctions.clear();
		SnexCallableObjectBase::clearRuntimeCallables();
	}

protected:

	hmath Math;

	// Keep the exact static_wrappers ABI, but use the adapter as the opaque receiver.
	template <typename Adapter, auto Fn, typename R, typename... Args>
	static void* scopedCallback(R (*)(void*, Args...))
	{
		return (void*)+[](void* object, Args... args) -> R
		{
			auto& adapter = *static_cast<Adapter*>(object);
			ScopedRuntimeContext<Adapter::RequiresRuntimeContext> context(adapter);
			return Fn(&adapter.node, args...);
		};
	}

	template <typename Adapter> Result bindScriptnode(Adapter& adapter)
	{
		using T = decltype(adapter.node);
		using Wrappers = scriptnode::prototypes::static_wrappers<T>;
		using CB = FunctionCollection::CallbackSlot;
		auto& fc = scriptnodeFunctions;
		fc.clear();

#define SN_BIND_ENTRY(slot, ...) \
		fc.functions[(int)CB::slot] = { &adapter, scopedCallback<Adapter, __VA_ARGS__>(__VA_ARGS__) }
		using namespace scriptnode;
		if constexpr (prototypes::check::prepare<T>::value)
			SN_BIND_ENTRY(prepare, Wrappers::prepare);
		if constexpr (prototypes::check::reset<T>::value)
			SN_BIND_ENTRY(reset, Wrappers::reset);
		if constexpr (prototypes::check::handleHiseEvent<T>::value)
			SN_BIND_ENTRY(handleHiseEvent, Wrappers::handleHiseEvent);
		if constexpr (prototypes::check::handleModulation<T>::value)
			SN_BIND_ENTRY(handleModulation, Wrappers::handleModulation);
		if constexpr (prototypes::check::setExternalData<T>::value)
			SN_BIND_ENTRY(setExternalData, Wrappers::setExternalData);
		if constexpr (prototypes::check::connectToRuntimeTarget<T>::value)
		{
			fc.functions[(int)CB::connectToRuntimeTarget] = { &adapter, (void*)+[](void* obj, int add, void* c)
			{
				auto& a = *static_cast<Adapter*>(obj);
				ScopedRuntimeContext<Adapter::RequiresRuntimeContext> context(a);
				a.node.connectToRuntimeTarget(add != 0, *static_cast<const runtime_target::connection*>(c));
			} };
		}
		if constexpr (prototypes::check::processFrameWithArgs<T, span<float, 1>>::value)
			SN_BIND_ENTRY(processFrame1, Wrappers::template processFrame<span<float, 1>>);
		if constexpr (prototypes::check::processFrameWithArgs<T, span<float, 2>>::value)
			SN_BIND_ENTRY(processFrame2, Wrappers::template processFrame<span<float, 2>>);
		if constexpr (prototypes::check::processFrameWithArgs<T, dyn<float>>::value)
			SN_BIND_ENTRY(processFrameDyn, Wrappers::template processFrame<dyn<float>>);
		if constexpr (prototypes::check::processWithArgs<T, ProcessData<1>>::value)
			SN_BIND_ENTRY(process1, Wrappers::template process<ProcessData<1>>);
		if constexpr (prototypes::check::processWithArgs<T, ProcessData<2>>::value)
			SN_BIND_ENTRY(process2, Wrappers::template process<ProcessData<2>>);
		if constexpr (prototypes::check::processWithArgs<T, ProcessDataDyn>::value)
			SN_BIND_ENTRY(processDyn, Wrappers::template process<ProcessDataDyn>);
#undef SN_BIND_ENTRY
		fc.initialise();
		return fc.getReport();
	}

private:

	template <typename... Ts> static void addVariadicArgs(Callable& f)
	{
		(f.addArgs(Types::Helpers::getTypeFromTypeId<Ts>()), ...);
	}
};

} // namespace snex

