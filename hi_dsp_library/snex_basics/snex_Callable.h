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

namespace snex {
using namespace Types;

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

	var call(const var::NativeFunctionArgs& args) const;

	bool addArgs(Types::ID t);
	const Types::ID* getArgumentTypes() const;
	int getNumArguments() const;

	var::NativeFunction callback;
	var thisObj;

	Types::ID returnType = Types::ID::Dynamic;

	static bool isValidCallableTree(const UriLocationTree& tree);

private:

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
				   methodName == other.methodName;
		}

		operator bool() const { return (bool)callback.callback; }

		String getFunctionSignature() const
		{
			String s;
			s << classId.toString() << "." << methodName.toString();
			return callback.toSignature().getFunctionSignature(s);
		}

		bool realtimeSafe = true;
		Identifier classId;
		Identifier methodName;
		Callable callback;
	};

	using RuntimeCallableList = std::vector<RuntimeCallable>;

	/** This is passed to any static SnexCallableObjectBase::Ptr T::create() function. */
	struct CreateData
	{
		Holder* owner = nullptr;
		File rootDirectory;
		String uri;
		String instanceId;

		CreateData withUri(const String& uri) const;
		CreateData withInstanceId(const String& instanceId) const;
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

		virtual void registerTypes() = 0;

		template <typename T> void registerType()
		{
			items.push_back(T::create);
		}

		SnexCallableObjectBase::Ptr create(const CreateData& cd);

	protected:

		List createdObjects;

	private:

		std::vector<CreateFunction> items;

	};

	/** This is the main holder (usually the JavascriptProcessor) that manages the object creation. */
	struct Holder
	{
		virtual ~Holder() = default;

		/** This will create a factory based on the build context. */
		std::unique_ptr<Factory> getSnexCallableObjectFactory();
	};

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

	void setExternalDataHolder(ExternalDataHolder* holder);
	int getNumDataObjects(ExternalData::DataType type) const override;
	Table* getTable(int index) override;
	SliderPackData* getSliderPack(int index) override;
	MultiChannelAudioBuffer* getAudioFile(int index) override;
	FilterDataObject* getFilterData(int index) override;
	SimpleRingBuffer* getDisplayBuffer(int index) override;
	bool removeDataObject(ExternalData::DataType type, int index) override;
	void linkTo(ExternalData::DataType type, ExternalDataHolder& src, int srcIndex, int dstIndex) override;

	void bumpCompileCounter()
	{
		compileCounter++;
	};

	int getUsedCounter() const noexcept { return usedCounter; }

	struct CallWrapper
	{
		CallWrapper() = default;
		CallWrapper(const CallWrapper&) = delete;
		CallWrapper& operator=(const CallWrapper&) = delete;
		CallWrapper(CallWrapper&&) = delete;
		CallWrapper& operator=(CallWrapper&&) = delete;

		void setObject(SnexCallableObjectBase* b)
		{
			if (obj.get() == b)
				return;

			if (obj != nullptr)
				--obj->usedCounter;

			obj = b;
			lastCompileCounter.clear();

			if (obj != nullptr)
			{
				++obj->usedCounter;

				for (int i = 0; i < obj->functionMap.size(); i++)
					lastCompileCounter.add(0);
			}
		}

		Array<Identifier> getFunctionIds() const
		{
			Array<Identifier> args;

			for (const auto& p : obj->functionMap)
				args.add(p.first);

			return args;
		}

		bool checkIfStale(int index) const
		{
			if (lastCompileCounter.size() != obj->functionMap.size())
				return true;

			if (isPositiveAndBelow(index, lastCompileCounter.size()))
			{
				return obj->compileCounter != lastCompileCounter[index];
			}

			return true;
		}

		bool getIndexAndNumArgsForSnexFunction(const Identifier& id, int& index, int& numArgs) const
		{
			jassert(index == -1);
			int idx = 0;

			for (auto f : obj->functionMap)
			{
				if (f.first == id)
				{
					index = idx;
					numArgs = f.second.getNumArguments();
					if (lastCompileCounter.size() != obj->functionMap.size())
					{
						lastCompileCounter.clear();
						for (int i = 0; i < obj->functionMap.size(); i++)
							lastCompileCounter.add(0);
					}

					lastCompileCounter.set(index, obj->compileCounter);
					return true;
				}

				idx++;
			}

			return false;
		}

		var call(int index, const var::NativeFunctionArgs& args)
		{
			// if this hits, you need to invalidate the index and rebuild it
			jassert(lastCompileCounter[index] == obj->compileCounter);

			UriBreakpoint::ScopedChildBreakpointHandler scbh(nullptr, dynamic_cast<UriBreakpoint::Owner*>(obj.get()));
			return obj->functionMap[index].second.call(args);
		}

		virtual ~CallWrapper()
		{
			if (obj != nullptr)
				--obj->usedCounter;
		}

		Ptr obj;
		mutable Array<uint64> lastCompileCounter;
	};

	bool forEachFunction(const std::function<bool(const std::pair<Identifier, Callable>&)>& f) const;
	bool forEachRuntimeCallable(const std::function<bool(const RuntimeCallable&)>& f) const;

protected:

	/** @internal */
	virtual void registerCallbacks() = 0;

	std::vector<std::pair<Identifier, Callable>> functionMap;
	RuntimeCallableList runtimeCallables;

	uint64 compileCounter = 1;

private:
	WeakReference<ExternalDataHolder> externalDataSource;
	int usedCounter = 0;
};

/** The base class for C++ classes that were autogenerated from SNEX files. */
struct HardcodedSnexObject : public SnexCallableObjectBase
{
protected:

	template <typename RT, typename... Ts> void registerCallback(const Identifier& id, const var::NativeFunction& f)
	{
		Callable cb;
		cb.returnType = Types::Helpers::getTypeFromTypeId<RT>();
		cb.callback = f;
		addVariadicArgs<Ts...>(cb);
		functionMap.push_back({ id, cb });
	}

	struct RuntimeDispatch
	{
		RuntimeDispatch(HardcodedSnexObject& parent_) :
			parent(parent_)
		{};

		template <int Index, typename RT, typename... Ts> RT call(Ts... args)
		{
			jassert(isPositiveAndBelow(Index, runtimeIndexes.size()));
			auto idx = runtimeIndexes[Index];

			if (isPositiveAndBelow(idx, parent.runtimeCallables.size()))
			{
				auto& f = parent.runtimeCallables[idx];
				auto& cb = f.callback;

				if constexpr (std::is_same<void, RT>())
					Callable::callStatic<RT, Ts...>(&cb, args...);
				else
					return Callable::callStatic<RT, Ts...>(&cb, args...);
			}

			return RT();
		}

		void buildIndexes(const Array<Identifier>& idList)
		{
			for (auto id : idList)
			{
				int idx = 0;

				auto found = false;

				for (auto rb : parent.runtimeCallables)
				{
					if (rb.methodName == id)
					{
						runtimeIndexes.push_back(idx);
						found = true;
						break;
					}

					idx++;
				}

				if (!found)
					runtimeIndexes.push_back(-1);
			}
		}

		std::vector<int> runtimeIndexes;
		HardcodedSnexObject& parent;
	};

protected:

	hmath Math;

private:

	template <typename... Ts> static void addVariadicArgs(Callable& f)
	{
		(f.addArgs(Types::Helpers::getTypeFromTypeId<Ts>()), ...);
	}
};

} // namespace snex
