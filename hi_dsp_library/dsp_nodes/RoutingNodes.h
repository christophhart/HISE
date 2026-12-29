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
*   information about commercial licensing:
*
*   http://www.hise.audio/
*
*   HISE is based on the JUCE library,
*   which must be separately licensed for closed source applications:
*
*   http://www.juce.com
*
*   ===========================================================================
*/

#pragma once

namespace scriptnode {
using namespace juce;
using namespace hise;

namespace cable { struct cable_base; }

namespace routing
{

struct base: public mothernode,
			 public polyphonic_base
{
	base(const Identifier& id):
	  polyphonic_base(id, false)
	{
		cppgen::CustomNodeProperties::addNodeIdManually(id, PropertyIds::IsRoutingNode);
	}

	virtual ~base() {};

	virtual Colour getColour() const = 0;

	

	JUCE_DECLARE_WEAK_REFERENCEABLE(base);
};

struct receive_base: public base
{
	receive_base(const Identifier& id):
	  base(id)
	{};

	~receive_base() override {}

	virtual cable::cable_base** getSourceCablePtr() = 0;
	virtual cable::cable_base* getNullCable() = 0;

	virtual float getFeedbackDisplayValue() const = 0;

	bool isConnected() const
	{
		auto unconst = const_cast<receive_base*>(this);
		return *unconst->getSourceCablePtr() != unconst->getNullCable();
	}
};

}


/** The classes defined in this namespace can be passed into the send / receive nodes
	as template parameters and define the data model of the connection.
*/
namespace cable
{

struct cable_base
{
	virtual ~cable_base() = default;

	virtual void validate(PrepareSpecs ps) {};
	virtual void prepare(PrepareSpecs ps) = 0;
	virtual void initialise(ObjectWithValueTree* n) {};

	virtual void reset() = 0;

	virtual void connect(routing::receive_base& target)
	{
		*target.getSourceCablePtr() = this;
	}

	virtual void disconnect(routing::receive_base& target)
	{
		*target.getSourceCablePtr() = target.getNullCable();
	}

	Colour colour;
};

/** A cable type for usage in a frame-processing context. */
template <int NV, int C> struct frame: public cable_base
{
	static constexpr int NumVoices = NV;

	using FrameType = span<float, C>;
	using BlockType = ProcessData<C>;

	constexpr bool isPolyphonic() { return NV > 1; }
	constexpr int  getNumChannels() const { return C; };
	static constexpr bool allowFrame() { return true; };
	static constexpr bool allowBlock() { return false; };

	void validate(PrepareSpecs receiveSpecs) override
	{
		jassert(receiveSpecs.numChannels == getNumChannels());
		jassert(receiveSpecs.blockSize == 1);
	}

	void prepare(PrepareSpecs ps) override
	{
		jassert(ps.numChannels <= C);
		frameData.prepare(ps);
	}

	void reset() override
	{
		{
			for(auto& fd: frameData)
				memset(fd.begin(), 0, sizeof(fd));
		}
	}

	void initialise(ObjectWithValueTree* n) override {};

	void processFrame(FrameType& t)
	{
		int index = 0;

		auto& fd = frameData.get();

		for (auto& d : t)
			fd[index++] = d;
	}

	void setIsNull() {};

	void incCounter(bool, int) noexcept {}

	void process(BlockType& unused)
	{
		jassertfalse;
	};

	PolyData<span<float, C>, NV> frameData;
};


template <int NV, int NumChannels> struct block_base: public cable_base
{
	static constexpr int NumVoices = NV;

	static constexpr bool isPolyphonic() { return NV > 1; }

	template <typename PD> void readIntoBuffer(PD& pd, float feedback)
	{
		auto& d = data.get();

		if(d.buffer.isEmpty())
			return;

		int numTotal = pd.getNumSamples();
		const int readBufferSize = d.channels[0].size();
		int numToDo = numTotal;
		int writePos = 0;
		
		while (numToDo > 0)
		{
			int index = 0;
			int numThisTime = jmin(numToDo, readBufferSize - d.readIndex);

			for (auto& ch : pd)
			{
				jassert(isPositiveAndBelow(d.readIndex + numThisTime, readBufferSize + 1));
				auto src = d.channels[index++].begin() + d.readIndex;
				auto dst = ch.getRawWritePointer() + writePos;

				FloatVectorOperations::addWithMultiply(dst, src, feedback, numThisTime);
			}
			
			incCounter(true, numThisTime);
            numToDo -= numThisTime;
			writePos += numThisTime;
		}
	}

	template <typename PD> void writeToBuffer(PD& pd)
	{
		auto& d = data.get();

		int numTotal = pd.getNumSamples();
		const int writeBufferSize = d.channels[0].size();
		int numToDo = numTotal;
		int readPos = 0;

		while (numToDo > 0)
		{
			int index = 0;
			int numThisTime = jmin(numToDo, writeBufferSize - d.writeIndex);

			for (auto c : pd)
			{
				jassert(isPositiveAndBelow(d.writeIndex + numThisTime, writeBufferSize + 1));
				auto src = c.getRawWritePointer() + readPos;
				auto dst = d.channels[index++].begin() + d.writeIndex;
				
				FloatVectorOperations::copy(dst, src, numThisTime);
			}

			incCounter(false, numThisTime);
			numToDo -= numThisTime;
			readPos += numThisTime;
		}
	}

	void prepare(PrepareSpecs ps) override
	{
		this->data.prepare(ps);

		for(auto& d: data)
			d.prepare(ps);
	}

	void reset() override
	{
		for(auto& d: this->data)
		{
			FloatVectorOperations::clear(d.buffer.begin(), d.buffer.size());
			d.readIndex = 0;
			d.writeIndex = 0;
		}
	}

protected:

	struct Data
	{
		void prepare(PrepareSpecs ps)
		{
			FrameConverters::increaseBuffer(buffer, ps);

			for(int i = 0; i < channels.size(); i++)
			{
				if(isPositiveAndBelow(i, ps.numChannels))
					channels[i].referTo(buffer, ps.blockSize, ps.blockSize * i);
				else
					channels[i].referToNothing();
			}
		}

		span<dyn<float>, NumChannels> channels;

		int writeIndex = 0;
		int readIndex = 0;
		heap<float> buffer;
	};

	PolyData<Data, NV> data;

private:

	void incCounter(bool incReadCounter, int delta)
	{
		auto& d = data.get();

		auto& counter = incReadCounter ? d.readIndex : d.writeIndex;
		counter += delta;

		if (counter == d.channels[0].size())
			counter = 0;
	}
};

template <int NV, int C> struct block: public block_base<NV, C>
{
	using FrameType = span<float, C>;
	using BlockType = ProcessData<C>;

	constexpr int  getNumChannels() const { return C; };

	static constexpr bool allowFrame() { return false; };
	static constexpr bool allowBlock() { return true; };

	void initialise(ObjectWithValueTree* n) override {};

	void setIsNull() {};

	void validate(PrepareSpecs receiveSpecs) override
	{
		jassert(receiveSpecs.numChannels == getNumChannels());
	}

	void prepare(PrepareSpecs ps) override
	{
		jassert(ps.numChannels <= getNumChannels());
		block_base<NV, C>::prepare(ps);
	};

	void processFrame(FrameType& unused)
	{
		ignoreUnused(unused);
		jassertfalse;
	}

	void process(BlockType& data)
	{
		this->writeToBuffer(data);
	};
};

}

namespace routing
{

struct public_mod_target
{
	virtual ~public_mod_target() {};

	bool handleModulation(double& v)
	{
		return modValue.getChangedValue(v);
	}

	ModValue modValue;
};

/** @node routing.public_mod
 *  Exposes a modulation output on the enclosing network or compiled node.
 *  @param Value: Control value to publish to the parent network.
 *  @tags routing, modulation, output
 *  @see routing.local_cable
 */
struct public_mod
{
	SN_NODE_ID("public_mod");
	SN_GET_SELF_AS_OBJECT(public_mod);

	SN_EMPTY_INITIALISE;
	SN_EMPTY_PROCESS;
	SN_EMPTY_PROCESS_FRAME;
	SN_EMPTY_HANDLE_EVENT;
	SN_EMPTY_RESET;

	void prepare(PrepareSpecs ps)
	{
		// This is beyond ugly, but somebody has tucked a mod value to the temposyncer...

		if (ptr == nullptr && ps.voiceIndex != nullptr && ps.voiceIndex->getTempoSyncer() != nullptr)
			ptr = ps.voiceIndex->getTempoSyncer()->publicModValue;
	}

	public_mod()
	{
		cppgen::CustomNodeProperties::setPropertyForObject(*this, PropertyIds::OutsideSignalPath);
		cppgen::CustomNodeProperties::setPropertyForObject(*this, PropertyIds::IsPublicMod);
	}

	static constexpr bool isPolyphonic() { return false; }

	template <int P> void setParameter(double v)
	{
		if (ptr != nullptr)
			ptr->setModValueIfChanged(v);
	}
	SN_FORWARD_PARAMETER_TO_MEMBER(public_mod);

	void connect(public_mod_target& obj)
	{
		ptr = &obj.modValue;
	}

	void createParameters(ParameterDataList& data)
	{
		parameter::data d("Value", { 0.0, 1.0 });
		d.callback = parameter::inner<public_mod, 0>(*this);
		data.add(d);
	}

	ModValue* ptr = nullptr;
};

struct NoCheck
{
	SN_EMPTY_INITIALISE;
	SN_EMPTY_PREPARE;
};

template <typename CheckClass> hise::AdditionalEventStorage* prepareEventStorage(PrepareSpecs ps, CheckClass& check)
{
	ScopedErrorDetector detector(ps);
	check.prepare(ps);
	if (!detector.isOk())
		return nullptr;

	auto syncer = ps.voiceIndex != nullptr ? ps.voiceIndex->getTempoSyncer() : nullptr;
	if (syncer == nullptr || syncer->additionalEventStorage == nullptr)
	{
		ps.reportError(Error::NoGlobalManager, 0, 0);
		return nullptr;
	}
	return syncer->additionalEventStorage;
}

/** @node routing.event_data_reader
 *  Reads a modulation value associated with the current note's event ID.
 *  @param SlotIndex: Storage slot to read for this event. Match the writer's slot.
 *  @param Static: Capture the value at note-on instead of tracking subsequent changes.
 *  @callback handleHiseEvent: Selects the incoming note's event ID and takes the optional snapshot.
 *  @tags routing, midi, event data
 *  @see routing.event_data_writer
 *  @hint In Static mode, write the value before the reader receives the note-on.
 */
template <int NV, typename CheckClass=NoCheck> struct event_data_reader:
	public mothernode,
	public polyphonic_base
{
	SN_NODE_ID("event_data_reader");
	SN_GET_SELF_AS_OBJECT(event_data_reader);

	static constexpr bool isPolyphonic() { return NV > 1; };

	event_data_reader():
	  polyphonic_base(getStaticId(), true)
	{};

	enum Parameters
	{
		SlotIndex,
		Static
	};

	DEFINE_PARAMETERS
	{
		DEF_PARAMETER(SlotIndex, event_data_reader);
		DEF_PARAMETER(Static, event_data_reader);
	}
	SN_PARAMETER_MEMBER_FUNCTION;

	SN_EMPTY_RESET;
	SN_EMPTY_PROCESS_FRAME;
	SN_EMPTY_PROCESS;

	void initialise(ObjectWithValueTree* b)
	{
		checkClass.initialise(b);
	}

	void prepare(PrepareSpecs ps)
	{
		eventStorage = prepareEventStorage(ps, checkClass);
		if (eventStorage != nullptr)
			currentEventId.prepare(ps);
	}

	constexpr bool isProcessingHiseEvent() const { return true; }

	bool handleModulation(double& value)
	{
		if(isStatic)
			return staticValue.getChangedValue(value);
		else
			return eventStorage != nullptr ? eventStorage->changed(currentEventId.get(), dataSlot, value) : false;
	}
	
	static constexpr bool isNormalisedModulation() { return true; }

	void createParameters(ParameterDataList& data)
	{
		{
			DEFINE_PARAMETERDATA(event_data_reader_base, SlotIndex);
			p.setRange({0.0, (double)AdditionalEventStorage::NumDataSlots, 1.0});
			data.add(std::move(p));
		}

		{
			DEFINE_PARAMETERDATA(event_data_reader_base, Static);
			p.setParameterValueNames({ "Off", "On"});
			data.add(std::move(p));
		}
	}

	void handleHiseEvent(HiseEvent& e)
	{
		if(e.isNoteOn())
		{
			currentEventId.get() = e.getEventId();

			if(isStatic && eventStorage != nullptr)
			{
				auto v = eventStorage->getValue(currentEventId.get(), dataSlot);

				if(v.first)
					staticValue.setModValue(v.second);
			}
		}
	}

	void setSlotIndex(double newValue)
	{
		dataSlot = jlimit<uint8>(0, hise::AdditionalEventStorage::NumDataSlots, (uint8)newValue);
	}

	void setStatic(double newValue)
	{
		isStatic = newValue > 0.5;
	}

	hise::AdditionalEventStorage* eventStorage = nullptr;
	bool isStatic = false;
	PolyData<uint16, NV> currentEventId;
	ModValue staticValue;
	uint8 dataSlot = 0;

	CheckClass checkClass;
};



/** @node routing.event_data_writer
 *  Stores a value under a note's event ID for other nodes to read.
 *  @param SlotIndex: Storage slot to update for the current event.
 *  @param Value: Data to store for the note. Changes also update the selected event after note-on.
 *  @callback handleHiseEvent: Associates the current value with the new event ID on note-on.
 *  @tags routing, midi, event data
 *  @see routing.event_data_reader
 */
template <int NV, typename CheckClass=NoCheck> struct event_data_writer:
	public mothernode,
	public polyphonic_base
{
	SN_NODE_ID("event_data_writer");
	SN_GET_SELF_AS_OBJECT(event_data_writer);

	event_data_writer():
	  polyphonic_base(getStaticId(), true)
	{}

	static constexpr bool isPolyphonic() { return NV > 1; }

	enum Parameters
	{
		SlotIndex,
		Value
	};

	DEFINE_PARAMETERS
	{
		DEF_PARAMETER(SlotIndex, event_data_writer);
		DEF_PARAMETER(Value, event_data_writer);
	}
	SN_PARAMETER_MEMBER_FUNCTION;

	SN_EMPTY_RESET;
	SN_EMPTY_PROCESS_FRAME;
	SN_EMPTY_PROCESS;

	void initialise(ObjectWithValueTree* b)
	{
		checkClass.initialise(b);
	}

	constexpr bool isProcessingHiseEvent() const { return true; }

	void createParameters(ParameterDataList& data)
	{
		{
			DEFINE_PARAMETERDATA(event_data_writer, SlotIndex);
			p.setRange({0.0, (double)AdditionalEventStorage::NumDataSlots, 1.0});
			data.add(std::move(p));
		}

		{
			DEFINE_PARAMETERDATA(event_data_writer, Value);
			data.add(std::move(p));
		}
	}

	

	void prepare(PrepareSpecs ps)
	{
		eventStorage = prepareEventStorage(ps, checkClass);
		if (eventStorage != nullptr)
			currentEventId.prepare(ps);
	}

	void handleHiseEvent(HiseEvent& e)
	{
		if(e.isNoteOn() && eventStorage != nullptr)
		{
			auto& s = currentEventId.get();
			s.first = e.getEventId();
			eventStorage->setValue(s.first, dataSlot, s.second, dontSendNotification);
		}
	}

	void setSlotIndex(double newValue)
	{
		dataSlot = jlimit<uint8>(0, hise::AdditionalEventStorage::NumDataSlots, (uint8)newValue);
	}

	void setValue(double newValue)
	{
		if(eventStorage == nullptr)
			return;

		for(auto& s: currentEventId)
		{
			s.second = newValue;
			eventStorage->setValue(s.first, dataSlot, newValue, dontSendNotification);
		}
	}

	hise::AdditionalEventStorage* eventStorage = nullptr;
	PolyData<std::pair<uint16, double>, NV> currentEventId;
	uint8 dataSlot = 0;

	CheckClass checkClass;
};

struct send_base: public base
{
	send_base(const Identifier& id):
	  base(id)
	{};

	void connect(receive_base& b)
	{
		getCable()->connect(b);
	}

	virtual cable::cable_base* getCable() = 0;

	~send_base() override {}
};

/** @node routing.receive
 *  Adds audio from a connected send to the existing signal.
 *  @param Feedback: Linear gain applied only to the received audio.
 *
 *  Zero leaves the input unchanged. One adds the full signal without reducing the original level.
 *  @callback reset: Clears the source cable's buffered audio, including any feedback history.
 *  @tags routing, feedback, mix
 *  @see routing.send
 *  @warning In a feedback loop, account for the gain of the entire return path to avoid runaway levels.
 */
template <int NV, typename CableType> struct receive: public receive_base
{
	static constexpr int NumVoices = NV;

	SN_POLY_NODE_ID("receive");

	SN_GET_SELF_AS_OBJECT(receive);

	enum class Parameters
	{
		Feedback
	};

	receive() :
		receive_base(getStaticId())
	{
		static_assert(std::is_base_of<cable::cable_base, CableType>(), "not a a base of cable::cable_base");
		static_assert(NumVoices == CableType::NumVoices, "voice amount doesn't match");
		null.setIsNull();
	};

	~receive() override
	{}

	template <int P> void setParameter(double value)
	{
		setFeedback(value);
	}

	template <int P> static void setParameterStatic(void* obj, double value)
	{
		auto t = static_cast<receive<NV, CableType>*>(obj);
		t->template setParameter<P>(value);
	}

	void reset()
	{
		source->reset();
	}

	cable::cable_base** getSourceCablePtr() override
	{
		return &source;
	}
	cable::cable_base* getNullCable() override
	{
		return &null;
	}

	void handleHiseEvent(HiseEvent& e) {}

	void initialise(ObjectWithValueTree* n)
	{
		
	}

	float getFeedbackDisplayValue() const override
	{
		return feedback.getFirst();
	}

	Colour getColour() const override 
	{ 
		if(isConnected())
		{
			return source->colour;
		}

		return Colours::transparentBlack;
	}

	void prepare(PrepareSpecs ps)
	{
		currentSpecs = ps;

		null.prepare(ps);

		feedback.prepare(ps);

		if (isConnected())
			source->validate(currentSpecs);
	}

	template <typename ProcessDataType> void process(ProcessDataType& data)
	{
		if constexpr (CableType::allowBlock())
		{
			getTypedSource().readIntoBuffer(data, feedback.get());
		}
	}

	template <typename FrameDataType> void processFrame(FrameDataType& fd)
	{
		if constexpr (CableType::allowFrame())
		{
			int index = 0;

			auto& sourceData = getTypedSource().frameData.get();

			jassert(fd.size() <= sourceData.size());

			auto fb = feedback.get();

			for (auto& d : fd)
				d += sourceData[index++] * fb;
		}
		else
		{
			// should never be called...
			jassertfalse;
		}
	}

	void createParameters(ParameterDataList& data)
	{
		DEFINE_PARAMETERDATA(receive, Feedback);
		p.info.textConverter = parameter::pod::NormalizedPercentage;
		data.add(p);
	}

	CableType& getTypedSource()
	{
		jassert(dynamic_cast<CableType*>(source) != nullptr);
		return *static_cast<CableType*>(source);
	}

	void setFeedback(double value)
	{
		for(auto& f: feedback)
			f = (float)jlimit(0.0, 1.0, value);
	}

	PolyData<float, NumVoices> feedback;

	PrepareSpecs currentSpecs;

	CableType null;
	cable::cable_base* source = &null;
};

/** A node that sends the signal to one or more receive nodes. 

	This can be used to break up the tree structure of the signal chain and implement
	feedback paths.

	If you use it in scriptnode, the CableType will be a polymorphic class that 
	allows usage in all contexts.

	If you export the node or want to use it in the JIT realm, you will need to 
	pass in one of the cable types from the `cable` namespace, then connect the nodes
	like parameters or modulation targets
*/
/** @node routing.send
 *  Copies audio to a cable for one or more receivers without changing the local signal.
 *  @callback reset: Clears the cable buffer so receivers cannot replay previously sent samples.
 *  @tags routing, feedback, send
 *  @see routing.receive
 *  @see routing.global_send
 */
template <int NV, typename CableType> struct send: public send_base
{
	static constexpr int NumVoices = NV;

	SN_POLY_NODE_ID("send");

	SN_GET_SELF_AS_OBJECT(send);

	send() :
		send_base(getStaticId())
	{
		static_assert(std::is_base_of<cable::cable_base, CableType>(), "not a a base of cable::cable_base");
		static_assert(NumVoices == CableType::NumVoices, "voice amount doesn't match");
	};

	~send()
	{
		
	}

	void handleHiseEvent(HiseEvent& e) {};

	void createParameters(ParameterDataList&) {};

	void initialise(ObjectWithValueTree* n)
	{
		cable.initialise(n);
	}

	void prepare(PrepareSpecs ps)
	{
		cable.prepare(ps);
	}

	void reset()
	{
		cable.reset();
	}

	Colour getColour() const override { return cable.colour; }

	template <typename ProcessDataType> void process(ProcessDataType& data)
	{
		cable.process(data);
	}

	template <typename FrameDataType> void processFrame(FrameDataType& data)
	{
		cable.processFrame(data);
	}

	cable::cable_base* getCable() override { return &cable; };

	CableType cable;
};

/** @node routing.ms_encode
 *  Converts stereo to mid and side using half the sum and half the difference of left and right.
 *  @tags routing, stereo, mid side
 *  @see routing.ms_decode
 *  @hint Process the two channels separately and decode them before stereo playback.
 */
struct ms_encode: public HiseDspBase
{
	SN_NODE_ID("ms_encode");
	SN_GET_SELF_AS_OBJECT(ms_encode);

	SN_EMPTY_RESET;
	SN_EMPTY_PREPARE;
	SN_EMPTY_CREATE_PARAM;
	SN_EMPTY_INITIALISE;
	SN_EMPTY_HANDLE_EVENT;
	SN_EMPTY_SET_PARAMETER;
	
	template <typename ProcessDataType> void process(ProcessDataType& data)
	{
		FrameConverters::forwardToFrameStereo(this, data);
	}

	template <typename FrameDataType> void processFrame(FrameDataType& data)
	{
		if (data.size() == 2)
		{
			auto& l = data[0];
			auto& r = data[1];

			auto m = (l + r) * 0.5f;
			auto s = (l - r) * 0.5f;

			l = m;
			r = s;
		}
	}
};

/** @node routing.ms_decode
 *  Restores stereo by adding side to mid for the left channel and subtracting it for the right.
 *  @tags routing, stereo, mid side
 *  @see routing.ms_encode
 */
struct ms_decode: public HiseDspBase
{
	SN_NODE_ID("ms_decode");
	SN_GET_SELF_AS_OBJECT(ms_decode);

	SN_EMPTY_RESET;
	SN_EMPTY_PREPARE;
	SN_EMPTY_CREATE_PARAM;
	SN_EMPTY_INITIALISE;
	SN_EMPTY_HANDLE_EVENT;
	SN_EMPTY_SET_PARAMETER;

	template <typename ProcessDataType> void process(ProcessDataType& data)
	{
		FrameConverters::forwardToFrameStereo(this, data);
	}

	template <typename FrameDataType> void processFrame(FrameDataType& data)
	{
		if (data.size() == 2)
		{
			auto& m = data[0];
			auto& s = data[1];

			auto l = (m + s);
			auto r = (m - s);

			m = l;
			s = r;
		}
	}
};

struct selector_base: public mothernode
{
	~selector_base() override {};

	virtual int getChannelIndex() const = 0;

	bool clearOtherChannels = true;
    int numChannels = 1;
    bool selectOutput = false;
    int numProcessingChannels = 2;

	JUCE_DECLARE_WEAK_REFERENCEABLE(selector_base);
};

/** @node routing.selector
 *  Copies a group of channels between a selected position and the start of the buffer.
 *  @param ChannelIndex: Zero-based position of the first selected channel.
 *  @param NumChannels: Number of adjacent channels to copy.
 *  @param SelectOutput: Copy to the selected position when enabled or from it when disabled.
 *  @param ClearOtherChannels: Silence channels outside the destination group after copying.
 *  @tags routing, multichannel, selector
 *  @see routing.matrix
 */
template <int NV> struct selector: public selector_base,
								   public polyphonic_base
{
    enum class Parameters
    {
        ChannelIndex,
        NumChannels,
        SelectOutput,
        ClearOtherChannels
    };
    
    DEFINE_PARAMETERS
    {
        DEF_PARAMETER(ChannelIndex, selector);
        DEF_PARAMETER(NumChannels, selector);
        DEF_PARAMETER(SelectOutput, selector);
        DEF_PARAMETER(ClearOtherChannels, selector);
    };
	SN_PARAMETER_MEMBER_FUNCTION;
    
    constexpr bool isPolyphonic() { return NV > 1; }

	selector():
	  polyphonic_base(getStaticId(), false)
	{}

    SN_NODE_ID("selector");
    SN_GET_SELF_AS_OBJECT(selector);

    SN_EMPTY_RESET;
    SN_EMPTY_INITIALISE;
    SN_EMPTY_HANDLE_EVENT;
    
    void prepare(PrepareSpecs ps)
    {
        this->numProcessingChannels = ps.numChannels;
		channelIndex.prepare(ps);
    }
    
    static void copy(block dst, const block& src)
    {
        hmath::vmov(dst, src);
    }
    
    static void copy(float& dst, const float& src)
    {
        dst = src;
    }

	int getChannelIndex() const override { return channelIndex.getFirst(); }

    template <typename T> void op(T& data, int size)
    {
		auto c = channelIndex.get();

        int numToProcess = jmin(this->numChannels, size - c);

        if(c != 0)
        {
            if(this->selectOutput)
            {
                for(int i = 0; i < numToProcess; i++)
                    copy(data[c + i], data[i]);
            }
			else
            {
                for(int i = 0; i < numToProcess; i++)
                    copy(data[i], data[c + i]);
            }
        }
        
        if(this->clearOtherChannels)
        {
			if (this->selectOutput)
			{
				for (int i = 0; i < size; i++)
				{
					if (i >= c && i < (c + this->numChannels))
						continue;

					data[i] = 0.0f;
				}
			}
			else
			{
				for (int i = this->numChannels; i < size; i++)
					data[i] = 0.0f;
			}
        }
    }
    
    template <typename ProcessDataType> void process(ProcessDataType& data)
    {
        op(data, data.getNumChannels());
    }

    template <typename FrameDataType> void processFrame(FrameDataType& data)
    {
        op(data, data.size());
    }
    
    void setChannelIndex(double v)
    {
		for(auto& s: channelIndex)
			s = jlimit(0, 16, roundToInt(v));
    }
    
    void setNumChannels(double v)
    {
        this->numChannels = jlimit(0, 16, roundToInt(v));
    };
    
    void setClearOtherChannels(double v)
    {
        this->clearOtherChannels = v > 0.5;
    }
    
    void setSelectOutput(double v)
    {
        this->selectOutput = v > 0.5;
    }
    
    void createParameters(ParameterDataList& data)
    {
        {
            DEFINE_PARAMETERDATA(receive, ChannelIndex);
            p.setRange({0.0, 16.0, 1.0});
            data.add(p);
        }
        
        {
            DEFINE_PARAMETERDATA(receive, NumChannels);
            p.setRange({1.0, 16.0, 1.0});
            p.setDefaultValue(1.0);
            data.add(p);
        }
        
        {
            DEFINE_PARAMETERDATA(receive, SelectOutput);
            p.setRange({1.0, 16.0, 1.0});
            p.setParameterValueNames({"Disabled", "Enabled"});
            p.setDefaultValue(0.0);
            data.add(p);
        }
        
        {
            DEFINE_PARAMETERDATA(receive, ClearOtherChannels);
            p.setParameterValueNames({"Disabled", "Enabled"});
            p.setDefaultValue(1.0);
            data.add(p);
        }
        
    }

	PolyData<int, NV> channelIndex;

    JUCE_DECLARE_WEAK_REFERENCEABLE(selector);
};

struct matrix_helpers
{
	enum class SpecialType
	{
		NoSpecialType,
		AddRightToLeft,
		AddLeftToRight,
		SwapChannels,
		LeftOnly,
		RightOnly,
		numSpecialTypes
	};

	template <SpecialType Type> static void applySpecialType(ProcessData<2>& d)
	{
		static_assert(Type != SpecialType::NoSpecialType);

		auto ptrs = d.getRawDataPointers();

		switch (Type)
		{
		case SpecialType::LeftOnly:
			FloatVectorOperations::clear(ptrs[1], d.getNumSamples());
			break;
		case SpecialType::RightOnly:
			FloatVectorOperations::clear(ptrs[0], d.getNumSamples());
			break;
		case SpecialType::AddRightToLeft:
			FloatVectorOperations::add(ptrs[0], ptrs[1], d.getNumSamples());
			FloatVectorOperations::clear(ptrs[1], d.getNumSamples());
			break;
		case SpecialType::AddLeftToRight:
			FloatVectorOperations::add(ptrs[1], ptrs[0], d.getNumSamples());
			FloatVectorOperations::clear(ptrs[0], d.getNumSamples());
			break;
		case SpecialType::SwapChannels:
		{
			auto bf = (float*)alloca(sizeof(float) * d.getNumSamples());
			FloatVectorOperations::copy(bf, ptrs[0], d.getNumSamples());
			FloatVectorOperations::copy(ptrs[0], ptrs[1], d.getNumSamples());
			FloatVectorOperations::copy(ptrs[1], bf, d.getNumSamples());
			break;
		}
		}
	}

	template <typename MatrixType> static constexpr SpecialType getSpecialType()
	{
		if constexpr (MatrixType::getNumChannels() != 2 || MatrixType::hasSendChannels())
			return SpecialType::NoSpecialType;

		constexpr int l = MatrixType::getChannel(0);
		constexpr int r = MatrixType::getChannel(1);

		if constexpr (l == 0 && r == 0)
			return SpecialType::AddRightToLeft;
		else if constexpr (l == 1 && r == 1)
			return SpecialType::AddLeftToRight;
		else if constexpr (l == 0 && r == -1)
			return SpecialType::LeftOnly;
		else if constexpr (l == -1 && r == 1)
			return SpecialType::RightOnly;
		else if constexpr (l == 1 && r == 0)
			return SpecialType::SwapChannels;

		return SpecialType::NoSpecialType;
	}
};

/** @node routing.global_cable
 *  Shares a normalized control value across networks through a named global cable.
 *  @param Value: Value to send to other targets on the cable.
 *  @property Connection: Global cable ID shared by the senders and receivers.
 *  @tags routing, global, modulation
 *  @see routing.local_cable
 *  @see routing.global_send
 *  @hint Use global_send and global_receive for audio. A global cable carries control values.
 */
template <typename IndexType, typename ParameterClass> struct global_cable:
public mothernode,
public control::pimpl::no_processing,
public control::pimpl::parameter_node_base<ParameterClass>,
public runtime_target::indexable_target<IndexType, runtime_target::RuntimeTarget::GlobalCable, double>
{
	using DataCallback = std::function<void(const var& f)>;

    SN_GET_SELF_AS_OBJECT(global_cable);
    SN_NODE_ID("global_cable");
    SN_ADD_SET_VALUE(global_cable);
    
    global_cable():
    control::pimpl::parameter_node_base<ParameterClass>(getStaticId()),
	control::pimpl::no_processing(getStaticId())
    {
        
    };
    
    ~global_cable()
	{
		this->disconnect();	
	};
    
    static constexpr bool isPolyphonic() { return false; }
    
	void prepare(PrepareSpecs ps)
	{
		if (ps && IndexType::mustBeConnected() && !this->isConnected())
			ps.reportError(Error::NoGlobalCable, this->index.getIndex(), 0);
	}

    void onValue(double c) override
    {
        if(recursion)
            return;
        
        if(this->getParameter().isConnected())
            this->getParameter().call(c);
    }

	void onData(const void* data, size_t numBytes) override
    {
		if(recursion || !dataCallback)
			return;

		MemoryInputStream mis(data, numBytes, false);
		auto x = var::readFromStream(mis);
		dataCallback(x);
    }

	bool sendData(const void* data, size_t numBytes)
    {
		if(numBytes != 0)
		{
			ScopedValueSetter<bool> rec(recursion, true);
			return this->sendDataToSource(const_cast<void*>(data), numBytes);
		}

		return false;
    }

	void setDataCallback(const DataCallback& f)
    {
	    dataCallback = f;
    }

    void setValue(double newValue)
    {
        ScopedValueSetter<bool> rec(recursion, true);
        this->sendValueToSource(newValue);
    }

	DataCallback dataCallback;
    bool recursion = false;
};

/** @node routing.matrix
 *  Routes input channels to output channels using a configurable routing matrix.
 *  @property EmbeddedData: Saved channel connections from the routing editor.
 *  @tags routing, matrix, multichannel
 *  @see routing.selector
 */
template <class MatrixType> struct matrix
{
	SN_NODE_ID("matrix");

	SN_GET_SELF_AS_OBJECT(matrix);

	SN_EMPTY_RESET;
	SN_EMPTY_SET_PARAMETER;

	void prepare(PrepareSpecs specs)
	{
		m.prepare(specs);
	}

	void initialise(ObjectWithValueTree* node)
	{
		m.initialise(node);
	}
	
	void handleHiseEvent(HiseEvent& e) {};

	template <typename ProcessDataType> void process(ProcessDataType& data)
	{
		m.handleDisplayValues(true, data.template as<ProcessDataDyn>());

		if constexpr (MatrixType::isFixedChannelMatrix())
		{
			constexpr auto SType = matrix_helpers::getSpecialType<MatrixType>();

			if constexpr (SType != matrix_helpers::SpecialType::NoSpecialType)
				matrix_helpers::applySpecialType<SType>(data);
			else
				FrameConverters::processFix<MatrixType::getNumChannels()>(this, data);
		}
		else
			FrameConverters::forwardToFrame16(this, data);

		m.handleDisplayValues(false, data.template as<ProcessDataDyn>());
	}
	
	template <typename FrameDataType> void processFrame(FrameDataType& data)
	{
		if constexpr (MatrixType::isFixedChannelMatrix())
		{
			auto& fd = span<float, MatrixType::getNumChannels()>::as(data.begin());
			processMatrixFrame(fd);
		}
		else
		{
			processMatrixFrame(data);
		}
	}

	template <typename FrameDataType> void processMatrixFrame(FrameDataType& data)
	{
		constexpr int MaxChannelAmount = MatrixType::getNumChannels();

		float copyData[MaxChannelAmount + 1];
		copyData[0] = 0.0f;
		float* chData = copyData + 1;

		for (int i = 0; i < data.size(); i++)
		{
			chData[i] = data[i];
			data[i] = 0.0f;
		}

		for (int i = 0; i < data.size(); i++)
		{
			auto index = m.getChannel(i);

			if (index != -1)
				data[index] += chData[i];

			if constexpr (MatrixType::hasSendChannels())
			{
				auto sendIndex = m.getSendChannel(i);

				if (sendIndex != -1)
					data[sendIndex] += chData[i];
			}
		}
	}

	constexpr bool isPolyphonic() const { return false; }

	void createParameters(ParameterDataList&)
	{
		
	}

	MatrixType m;

	JUCE_DECLARE_WEAK_REFERENCEABLE(matrix);
};



template <int N, typename SubType, bool HasSendChannels> struct static_matrix
{
	virtual ~static_matrix() {};
	static constexpr bool isFixedChannelMatrix() { return true; }
	static constexpr bool hasSendChannels() { return HasSendChannels; }

	static constexpr bool createDisplayValues() { return false; }
	void handleDisplayValues(bool, ProcessDataDyn& ) {}

	static constexpr int getChannel(int index) { return SubType::channels[index]; }

	static constexpr int getSendChannel(int index)
	{ 
		if constexpr(hasSendChannels())
			return SubType::sendChannels[index]; 
		else
			return -1;
	}

	SN_EMPTY_INITIALISE;
	SN_EMPTY_PREPARE;

	static constexpr int getNumChannels() { return N; }
};

#define SN_RUNTIME_TARGET(hash) runtime_target::indexers::fix_hash<hash>

#ifndef SN_GLOBAL_CABLE
#define SN_GLOBAL_CABLE(hash) routing::global_cable<runtime_target::indexers::fix_hash<hash>, parameter::empty>
#endif

/** A interface class that can be used to send values back to HISE through a global cable.
 
    In order to use this class
    - create a type definition from this template class with the hash codes of the
      global cable IDs using the SN_GLOBAL_CABLE() macro.
    - subclass your node from this the type definition
    - call setGlobalCableValue(0.33) from anywhere in your node

    Note: it's recommended to use the function in HISE that will create the code snippet
          (Tools -> Create C++ code for global cables) which will autogenerate
          the relevant code bits from all available global cables
*/
template <typename... Ts> struct global_cable_cpp_manager: private advanced_tuple<Ts...>
{
	global_cable_cpp_manager()
	{
		ObjectWithJSONConverter::registerStreamCreatorStatic<DynamicObject>();
		ObjectWithJSONConverter::registerStreamCreatorStatic<VariantBuffer>();
	}

	virtual ~global_cable_cpp_manager()
	{
		if(!cleanedUp)
			cleanup();
	}

	bool cleanedUp = false;

	void cleanup()
	{
		this->connectToRuntimeTarget(false, {});
		cleanedUp = true;
	}

	virtual void connectToRuntimeTarget(bool addConnection, const runtime_target::connection& c)
	{
		reset_each(addConnection, c, this->getIndexSequence());

		if(addConnection)
		{
			sendPending_each(this->getIndexSequence());

			for(auto& c: this->pendingData)
				c = {};
		}
	}

	virtual void prepare(PrepareSpecs ps)
	{
		polyHandler = ps.voiceIndex;
		prepare_each(ps, this->getIndexSequence());
	}

	template <auto CableIndex> void sendDataToGlobalCable(const var& dataToSend)
	{
        static constexpr int Idx = static_cast<int>(CableIndex);
        auto& c = this->template get<Idx>();

		this->pendingData[Idx] = {};

		MemoryOutputStream mos;
		dataToSend.writeToStream(mos);
		mos.flush();

		if(!c.sendData(mos.getData(), mos.getDataSize()))
		{
			this->pendingData[Idx] = mos.getMemoryBlock();
		}
	}

	template <auto CableIndex> void registerDataCallback(const std::function<void(const var&)>& f)
	{
		static constexpr int Idx = static_cast<int>(CableIndex);
		auto& c = this->template get<Idx>();
		
		c.setDataCallback([this, f](const var& data)
		{
			if (polyHandler != nullptr)
			{
				PolyHandler::ScopedAllVoiceSetter avs(*polyHandler);
				f(data);
			}
			else
			{
				f(data);
			}
		});
	}

	template <auto CableIndex> void setGlobalCableValue(double value)
	{
        static constexpr int Idx = static_cast<int>(CableIndex);
        auto& c = this->template get<Idx>();
        c.setValue(value);
	}

private:

	template <std::size_t ...Ns> void reset_each(bool addConnection, const runtime_target::connection& c, std::index_sequence<Ns...>)
	{
		using swallow = int[]; (void)swallow { 1, ( std::get<Ns>(this->elements).connectToRuntimeTarget(addConnection, c) , void(), int{})... };
	};

	template <std::size_t ...Ns> void prepare_each(PrepareSpecs ps, std::index_sequence<Ns...>)
	{
		using swallow = int[]; (void)swallow { 1, (std::get<Ns>(this->elements).prepare(ps), void(), int{})... };
	};

	template <std::size_t ...Ns> void sendPending_each(std::index_sequence<Ns...>)
	{
		using swallow = int[]; (void)swallow { 1, ( std::get<Ns>(this->elements).sendData(this->pendingData[Ns].getData(), this->pendingData[Ns].getSize()) , void(), int{})... };
	};

	PolyHandler* polyHandler = nullptr;
	std::array<MemoryBlock, sizeof...(Ts)> pendingData;
	bool dataEnableCalled = false;
};



}


}
