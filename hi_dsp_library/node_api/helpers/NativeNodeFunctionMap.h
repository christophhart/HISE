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

namespace scriptnode
{
using namespace juce;
using namespace hise;

/** Describes the native functions and storage requirements of one concrete DSP node type.

    For example, core::gain<1> and core::gain<NUM_POLYPHONIC_VOICES> have separate
    descriptions. Registered descriptions are cached for the application's lifetime
    and do not depend on a SNEX compiler instance remaining alive.
*/
struct NativeNodeInfo
{
	/** A parameter name and its native setter callback, taking the node pointer and a double value. */
	struct Parameter
	{
		String name;
		void* function = nullptr;
		int index = -1; // Declared setter index, not the position in createParameters().
	};

	/** Returns a registered callback by its suffix, eg. "reset_v", or nullptr if it is absent.
	    The node's labelRoot is added automatically; do not include it in suffix.
	*/
	void* findFunction(const String& suffix) const
	{
		auto it = functions.find(labelRoot + "_" + suffix);
		return it != functions.end() ? it->second : nullptr;
	}

	/** Constructs a node in caller-owned storage of at least size bytes and the required alignment.
	    The storage must not already contain a live node. The wrapper does not allocate the
	    storage block; the node's own constructor may allocate resources.
	*/
	void (*construct)(void*) = nullptr;
	/** Destroys a previously constructed node without freeing its enclosing storage block.
	    Call exactly once for each successful construction, before releasing the storage.
	*/
	void (*destruct)(void*) = nullptr;

	String labelRoot;
	size_t size = 0;
	size_t alignment = 0;
	std::vector<Parameter> parameters;
	// Indexed harness calls only. Never include these in public parameter metadata or completion.
	std::vector<Parameter> harnessParameters;
	std::map<String, void*> functions;
};

/** Supplies the C++ functions used to call registered DSP nodes from generated code.

    Static lookups provide cached node descriptions without registering every node.
    An instance can collect the function entries needed by selected node types.
    Saved programs identify these types and functions by name; this registry supplies
    the actual addresses and C++ storage requirements in the loading process.
*/
struct NativeNodeFunctionMap
{
	// Like extra_mod and pitch_mod, the SNEX global modulator has one fixed provider.
	template <int NV> using GlobalMod = core::global_mod<NV, runtime_target::indexers::fix_hash<1>,
	                                                    modulation::config::dynamic>;

	enum Channel : int
	{
		Mono = 1,
		Stereo = 2,
		Dynamic = 4
	};

	/** Returns the function entries collected by registerNode() or registerStandardNodes().
	    The map belongs to this object and is initially empty. Finish registration before
	    reading it; the returned reference is not safe for concurrent reads and registration.
	*/
	const std::map<String, void*>& getEntries() const
	{
		return entries;
	}

	/** Returns the description for an exact registered node type name, or nullptr if unknown.

	    The result is immutable and remains valid for the application's lifetime. Its
	    parameter descriptions are created on first use and cached for that type. First
	    use can construct a temporary node and allocate memory, so keep it off the audio thread.
	*/
	static const NativeNodeInfo* getNodeInfo(const String& nodeId);

	/** Finds a native callback using its full generated function name.
	    Returns nullptr if the name is not supplied by a registered node. On success,
	    factoryId, if non-null, receives the node type name; it is unchanged on failure.
	    The matching node's cached description may be created by this call.
	*/
	static void* findRegisteredFunction(const String& label, String* factoryId = nullptr);

	/** Returns all registered concrete node type names.
	    This does not construct their parameter descriptions or register their functions
	    in this instance. Use getNodeInfo() or registerNode() for the types actually needed.
	*/
	static StringArray getRegisteredNodeIds();

	/** Adds the callbacks for one registered node type to this instance's function map.
	    Returns false for an unknown type name. Repeating a registration keeps existing
	    identical entries. Concurrent registration is serialized, but getEntries() must
	    only be read after registration has finished. This method may allocate memory.
	*/
	bool registerNode(const String& nodeId);

	/** Adds callbacks for every known node type to this instance's function map.
	    This also creates any node descriptions that have not yet been cached. Prefer
	    registerNode() when only a few types are needed, to avoid unnecessary setup work.
	*/
	void registerStandardNodes();

private:
	struct Helpers;

	std::mutex registrationMutex;
	std::map<String, void*> entries;
};


struct SnexCallableObjectNode : public mothernode,
								public snex::Types::SnexCallableObjectBase::CallWrapper
{
	SN_GET_SELF_AS_OBJECT(SnexCallableObjectNode);

	using CallbackSlot = snex::Types::SnexCallableObjectBase::FunctionCollection::CallbackSlot;
	using ParameterCall = snex::Types::SnexCallableObjectBase::FunctionCollection::ParameterCall;

	struct prototypes
	{
		typedef void(*prepare)(PrepareSpecs*);
		typedef void(*reset)();
		typedef void(*handleHiseEvent)(HiseEvent*);
		typedef void(*process1)(ProcessData<1>*);
		typedef void(*process2)(ProcessData<2>*);
		typedef void(*processDyn)(ProcessDataDyn*);
		typedef void(*processFrame1)(span<float, 1>*);
		typedef void(*processFrame2)(span<float, 2>*);
		typedef void(*processFrameDyn)(dyn<float>*);
		typedef void(*setExternalData)(ExternalData*, int);
		typedef int(*handleModulation)(double*);

		typedef void(*prepare_obj)(void*, PrepareSpecs*);
		typedef void(*reset_obj)(void*);
		typedef void(*handleHiseEvent_obj)(void*, HiseEvent*);
		typedef void(*process1_obj)(void*, ProcessData<1>*);
		typedef void(*process2_obj)(void*, ProcessData<2>*);
		typedef void(*processDyn_obj)(void*, ProcessDataDyn*);
		typedef void(*processFrame1_obj)(void*, span<float, 1>*);
		typedef void(*processFrame2_obj)(void*, span<float, 2>*);
		typedef void(*processFrameDyn_obj)(void*, dyn<float>*);
		typedef void(*setExternalData_obj)(void*, ExternalData*, int);
		typedef int(*handleModulation_obj)(void*, double*);

		typedef void(*setParameter)(double);
		typedef void(*setParameter_obj)(void*, double);

		template <typename T> static constexpr CallbackSlot getFromProcessData()
		{
			if constexpr (std::is_same<T, ProcessData<1>>())
				return CallbackSlot::process1;
			else if constexpr (std::is_same<T, ProcessData<2>>())
				return CallbackSlot::process2;
			else if constexpr (std::is_same<T, ProcessDataDyn>())
				return CallbackSlot::processDyn;
			if constexpr (std::is_same<T, span<float, 1>>())
				return CallbackSlot::processFrame1;
			else if constexpr (std::is_same<T, span<float, 2>>())
				return CallbackSlot::processFrame2;
			else if constexpr (std::is_same<T, dyn<float>>())
				return CallbackSlot::processFrameDyn;
			else
				return CallbackSlot::unknown;
		}

		template <CallbackSlot CB, typename A> static void call1(void* function, A& args)
		{
			if constexpr (CB == CallbackSlot::prepare)			((prepare)function)(&args);
			if constexpr (CB == CallbackSlot::handleHiseEvent)	((handleHiseEvent)function)(&args);
			if constexpr (CB == CallbackSlot::process1)			((process1)function)(&args);
			if constexpr (CB == CallbackSlot::process2)			((process2)function)(&args);
			if constexpr (CB == CallbackSlot::processDyn)		((processDyn)function)(&args);
			if constexpr (CB == CallbackSlot::processFrame1)	((processFrame1)function)(&args);
			if constexpr (CB == CallbackSlot::processFrame2)	((processFrame2)function)(&args);
			if constexpr (CB == CallbackSlot::processFrameDyn)	((processFrameDyn)function)(&args);
		}

		template <CallbackSlot CB, typename A> static void call1_obj(void* obj, void* function, A& args)
		{
			if constexpr (CB == CallbackSlot::prepare)			((prepare_obj)function)(obj, &args);
			if constexpr (CB == CallbackSlot::handleHiseEvent)	((handleHiseEvent_obj)function)(obj, &args);
			if constexpr (CB == CallbackSlot::process1)			((process1_obj)function)(obj, &args);
			if constexpr (CB == CallbackSlot::process2)			((process2_obj)function)(obj, &args);
			if constexpr (CB == CallbackSlot::processDyn)		((processDyn_obj)function)(obj, &args);
			if constexpr (CB == CallbackSlot::processFrame1)	((processFrame1_obj)function)(obj, &args);
			if constexpr (CB == CallbackSlot::processFrame2)	((processFrame2_obj)function)(obj, &args);
			if constexpr (CB == CallbackSlot::processFrameDyn)	((processFrameDyn_obj)function)(obj, &args);
		}
	};

	std::vector<CallbackSlot> getDefinedCallbacks() const
	{
		std::vector<CallbackSlot> definedCallbacks;

		for (int i = 0; i < (int)CallbackSlot::numCallbacks; i++)
		{
			auto cb = (CallbackSlot)i;

			if (getScriptnodeCallback(cb).second != nullptr)
				definedCallbacks.push_back(cb);
		}

		return definedCallbacks;
	}

private:
	bool prepareFailed = false;

public:
	void prepare(PrepareSpecs ps)
	{
		prepareForModes(ps, ps.blockSize != 1, ps.blockSize == 1);
	}

	void prepareForModes(PrepareSpecs ps, bool needsBlock, bool needsFrame)
	{
		auto f = getScriptnodeCallback(CallbackSlot::prepare);
		prepareFailed = false;

		PolyHandler::ScopedPrepareError scope(ps.voiceIndex);
		ScopedErrorDetector detector(ps);
		// Unlike legacy DLLs, an empty discovered mask means no callback for this mode.
		auto supports = [&](StaticNodeProperties::ChannelMask mask)
		{
			return mask != 0 && StaticNodeProperties::isChannelMatch(ps.numChannels, mask);
		};
		const bool missingBlock = needsBlock && !supports(getBlockChannels());
		const int fixed = getScriptnodeFunctions()->nodeProperties.getFixChannelAmount;
		if (fixed != -1 && ps.numChannels != fixed)
		{
			prepareFailed = true;
			ps.reportError(Error::ChannelMismatch, fixed, ps.numChannels);
		}
		else if (missingBlock || (needsFrame && !supports(getFrameChannels())))
		{
			prepareFailed = true;
			ps.reportError(missingBlock ? Error::MissingBlockCallback : Error::MissingFrameCallback,
			               ps.numChannels, getBlockChannels() | (getFrameChannels() << 3));
		}
		else if (auto func = f.second)
		{
			if (auto obj = f.first)
				prototypes::call1_obj<CallbackSlot::prepare, PrepareSpecs>(obj, func, ps);
			else
				prototypes::call1<CallbackSlot::prepare, PrepareSpecs>(func, ps);
		}

		if (prepareFailed || !detector.isOk())
		{
			prepareFailed = true;
			// Only the native host may throw, after returning from generated code.
			if (scope.isOutermost() && scope.getErrors().getNumStored() != 0)
				throw scope.getErrors()[0];
			return;
		}

		reset();
	}

	void handleHiseEvent(HiseEvent& e)
	{
		auto f = getScriptnodeCallback(CallbackSlot::handleHiseEvent);

		if (auto func = f.second)
		{
			if (auto obj = f.first)
				prototypes::call1_obj<CallbackSlot::handleHiseEvent, HiseEvent>(obj, func, e);
			else
				prototypes::call1<CallbackSlot::handleHiseEvent, HiseEvent>(func, e);
		}
	}

	bool handleModulation(double& mv)
	{
		auto f = getScriptnodeCallback(CallbackSlot::handleModulation);

		if (auto func = f.second)
		{
			if (auto obj = f.first)
				return ((prototypes::handleModulation_obj)func)(obj, &mv);
			else
				return ((prototypes::handleModulation)func)(&mv);
		}

		return false;
	}

	void reset()
	{
		if (prepareFailed)
			return;

		auto f = getScriptnodeCallback(CallbackSlot::reset);

		if (auto func = f.second)
		{
			if (auto obj = f.first)
				((prototypes::reset_obj)func)(obj);
			else
				((prototypes::reset)func)();
		}
	}

	template <typename PD> void process(PD& data)
	{
		if (prepareFailed)
			return;

		static constexpr CallbackSlot CB = prototypes::getFromProcessData<PD>();

		if constexpr (CB == CallbackSlot::processDyn)
		{
			const auto nc = data.getNumChannels();

			if (nc < 3 && (getBlockChannels() & nc) != 0)
			{
				if (nc == 1)
				{
					this->process<ProcessData<1>>(data.template as<ProcessData<1>>());
					return;
				}

				if (nc == 2)
				{
					this->process<ProcessData<2>>(data.template as<ProcessData<2>>());
					return;
				}
			}
		}

		else if ((getBlockChannels() & data.getNumChannels()) == 0)
		{
			process(data.template as<ProcessDataDyn>());
			return;
		}

		auto f = getScriptnodeCallback(CB);

		if (auto func = f.second)
		{
			if (auto obj = f.first)
				prototypes::call1_obj<CB, PD>(obj, func, data);
			else
				prototypes::call1<CB, PD>(func, data);
		}
	}

	void connectToRuntimeTarget(bool add, const runtime_target::connection& c)
	{
		auto f = getScriptnodeCallback(CallbackSlot::connectToRuntimeTarget);
		if (auto func = f.second)
		{
			// SNEX lowers bool to int and borrowed complex references to pointer registers.
			auto ptr = const_cast<runtime_target::connection*>(&c);
			if (auto obj = f.first)
				reinterpret_cast<void(*)(void*, int, void*)>(func)(obj, add, ptr);
			else
				reinterpret_cast<void(*)(int, void*)>(func)(add, ptr);
		}
	}

	void setExternalData(const ExternalData& ed, int index)
	{
		auto f = getScriptnodeCallback(CallbackSlot::setExternalData);

		if (auto func = f.second)
		{
			if (auto obj = f.first)
				((prototypes::setExternalData_obj)func)(obj, const_cast<ExternalData*>(&ed), index);
			else
				((prototypes::setExternalData)func)(const_cast<ExternalData*>(&ed), index);
		}
	}

	template <typename FD> void processFrame(FD& data)
	{
		if (prepareFailed)
			return;

		static constexpr CallbackSlot CB = prototypes::getFromProcessData<FD>();

		if constexpr (CB == CallbackSlot::processFrameDyn)
		{
			const auto nc = data.size();

			if (nc < 3 && (getFrameChannels() & nc) != 0)
			{
				if (nc == 1)
				{
					this->processFrame<span<float, 1>>(span<float, 1>::as(data.begin()));
					return;
				}

				if (nc == 2)
				{
					this->processFrame<span<float, 2>>(span<float, 2>::as(data.begin()));
					return;
				}
			}
		}

		else if ((getFrameChannels() & data.size()) == 0)
		{
			dyn<float> dynamicFrame(data.begin(), data.size());
			processFrame(dynamicFrame);
			return;
		}

		auto f = getScriptnodeCallback(CB);

		if (auto func = f.second)
		{
			if (auto obj = f.first)
				prototypes::call1_obj<CB, FD>(obj, func, data);
			else
				prototypes::call1<CB, FD>(func, data);
		}
	}

	template <int P> void setParameter(double v)
	{
		if (auto f = getScriptnodeParameterCallback(P))
		{
			if (f->obj != nullptr)
				ParameterCall::callWrapped(const_cast<ParameterCall*>(f), v);
			else
				ParameterCall::callRawPtr(f->f, v);
		}
		else
		{
			ParameterCall::unresolved(obj.get(), v);
		}
	}
};

} // namespace scriptnode
