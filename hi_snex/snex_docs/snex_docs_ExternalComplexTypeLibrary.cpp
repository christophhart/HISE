namespace snex::docs::DataPolicy
{
inline auto create(bool embedded, ::snex::ExternalData::DataType kind)
{
	auto resource = ::snex::ExternalData::getDataTypeName(kind).toLowerCase();
	auto name = (embedded ? "data::embedded::" : "data::external::") + resource;
	auto policy = Class(name).withInclude("data");

	if (embedded)
	{
		policy = policy.withDescription("Stores the " + resource + " resource in each instance, not a host slot.")
			.withExample("#include <data>\nvoid clearFirst(" + name +
			             "<span<float, 2>>& local) { local.embeddedData[0] = 0.0f; }")
			.withTypeTemplateParameter("DataClass", "Storage type used to construct the resource descriptor.")
			.withMember("DataClass", "embeddedData", "Resource storage owned by this policy instance.");
	}
	else
	{
		policy = policy.withDescription("Routes one host " + resource + " slot to a node and ignores other slots.")
			.withExample("#include <data>\nusing SecondSlot = " + name + "<1>;\nSecondSlot resource;")
			.withIntTemplateParameter("Index", "Zero-based host slot to forward.");
	}

	return policy.withMethod(Method("setExternalData")
		.withDescription(embedded ? "Passes a descriptor for embeddedData to slot zero of the target."
		                          : "Forwards the matching descriptor to slot zero of the target.")
		.withArgument("auto&", "obj", "Target node providing setExternalData.")
		.withArgument("const ExternalData&", "data", embedded ? "Ignored host descriptor." : "Host descriptor.")
		.withArgument("int", "index", embedded ? "Ignored host slot." : "Incoming host slot to compare with Index."));
}
} // namespace snex::docs::DataPolicy

namespace snex::docs::PolyData
{
inline auto prepare()
{
	return Method("prepare")
		.withDescription("Connects the array to the host voice index.")
		.withArgument("PrepareSpecs", "specs", "Node preparation settings.");
}

inline auto size()
{
	return Method("size")
		.withDescription("Counts voices in the current iteration context.")
		.withReturnType("int", "One during single-voice processing, otherwise the voice count.");
}

inline auto get()
{
	return Method("get")
		.withDescription("Accesses the current voice.")
		.withReturnType("ElementType&", "Reference to its stored data.");
}

inline auto getVoiceIndexForData()
{
	return Method("getVoiceIndexForData")
		.withDescription("Locates an element in the voice array.")
		.withReturnType("int", "Zero-based voice index.")
		.withArgument("const ElementType&", "data", "Reference to a stored voice element.");
}

inline auto create()
{
	return Class("PolyData")
		.withDescription("Use `PolyData` for state that changes independently per voice, such as gain. "
			"Call `prepare()` with the node's `PrepareSpecs` before using `get()` to access the active voice.")
		.withTypeTemplateParameter("ElementType", "The type stored independently for each voice.")
		.withIntTemplateParameter("NumVoices", "Forward the node's `NV` template parameter.")
		.withExample(R"cpp(
			template <int NV> struct myClass
			{
				PolyData<float, NV> gainValues;
			};)cpp")
		.withMethod(prepare())
		.withMethod(size())
		.withMethod(get())
		.withMethod(getVoiceIndexForData());
}
} // namespace snex::docs::PolyData

namespace snex::docs::ModValue
{
inline auto getChangedValue()
{
	return Method("getChangedValue")
		.withDescription("Reads the pending modulation value and clears the change flag.")
		.withReturnType("int", "1 if a change was pending, otherwise 0.")
		.withArgument("double&", "value", "Receives the stored value. Unchanged if no change was pending.")
		.withExample(R"cpp(
			ModValue mod;

			int handleModulation(double& value)
			{
				return mod.getChangedValue(value);
			})cpp");
}

inline auto getModValue()
{
	return Method("getModValue")
		.withDescription("Reads the modulation value without clearing the change flag.")
		.withReturnType("double", "The current modulation value.");
}

inline auto setModValue()
{
	return Method("setModValue")
		.withDescription("Sets the change flag even if the value stays the same.")
		.withArgument("double", "newValue", "The modulation value to store.");
}

inline auto setModValueIfChanged()
{
	return Method("setModValueIfChanged")
		.withDescription("Updates the value and sets the change flag only if the stored float would change.")
		.withArgument("double", "newValue", "The modulation value to compare and store.");
}

inline auto create()
{
	return Class("ModValue")
		.withDescription("Stores a modulation value between processing and `handleModulation()`. "
			"Use `setModValueIfChanged()` to avoid sending the same value twice, then consume the update "
			"with `getChangedValue()` in the callback.")
		.withMember("int", "changed", "Set when an update is pending. `getChangedValue()` clears this flag.")
		.withMember("float", "modValue", "Stored value. Use `setModValue()` to also set the change flag.")
		.withMethod(getChangedValue())
		.withMethod(getModValue())
		.withMethod(setModValue())
		.withMethod(setModValueIfChanged());
}
} // namespace snex::docs::ModValue

namespace snex::docs::Ramp
{
inline auto prepare()
{
	return Method("prepare")
		.withDescription("Sets the duration of subsequent ramps. Call this before `set()` and whenever the "
			"processing rate changes. It does not move the current value.")
		.withArgument("double", "sampleRate", "Calls to `advance()` per second. For one step per frame, "
			"pass `specs.sampleRate`.")
		.withArgument("double", "fadeTimeMilliSeconds", "Ramp duration in milliseconds, rounded to the nearest "
			"whole step. Zero makes the next `set()` immediate.");
}

inline auto set(const juce::String& type)
{
	return Method("set")
		.withDescription("Starts a full ramp from the current value, even if a previous ramp is still running. "
			"Call this when the target changes, not on every sample.")
		.withArgument(type, "newValue", "Target value. Call `reset()` after `set()` to jump straight to it.");
}

inline auto reset()
{
	return Method("reset")
		.withDescription("Stops smoothing and jumps to the last target, not to zero. "
			"Use this after setting the initial value to avoid a fade-in.");
}

inline auto advance(const juce::String& type)
{
	return Method("advance")
		.withDescription("Reads the current value, then moves one step towards the target. For a shared gain, "
			"advance once per frame and apply the same value to every channel.")
		.withReturnType(type, "Value before the step. Once the ramp stops, repeated calls return the same value.");
}

inline auto get(const juce::String& type)
{
	return Method("get")
		.withDescription("Reads the ramp without consuming a step. Use `advance()` to keep smoothing.")
		.withReturnType(type, "Current value, which can differ from the target while the ramp is active.");
}

inline auto isActive()
{
	return Method("isActive")
		.withDescription("Checks whether the ramp has any steps left without advancing it.")
		.withReturnType("int", "1 while steps remain, otherwise 0.");
}

inline auto create(const juce::String& name, const juce::String& type)
{
	return Class(name)
		.withMethod(reset())
		.withMethod(set(type))
		.withMethod(advance(type))
		.withMethod(get(type))
		.withMethod(prepare())
		.withMethod(isActive());
}
} // namespace snex::docs::Ramp

namespace snex::docs::sfloat
{
inline auto create()
{
	return Ramp::create("sfloat", "float")
		.withDescription("Smooth a `float` parameter such as gain with a linear ramp. Set the duration in "
			"`prepare()`, call `set()` when the target changes, then call `advance()` once per audio frame.")
		.withExample(R"cpp(
			sfloat gain;

			void prepare(PrepareSpecs specs)
			{
				gain.prepare(specs.sampleRate, 20.0);
				gain.set(1.0f);
				gain.reset();
			}

			void setGain(float target)
			{
				gain.set(target);
			}

			void processFrame(span<float, 2>& frame)
			{
				frame *= gain.advance();
			})cpp");
}
} // namespace snex::docs::sfloat

namespace snex::docs::sdouble
{
inline auto create()
{
	return Ramp::create("sdouble", "double")
		.withDescription("Use this double-precision linear ramp instead of `sfloat` when the target and "
			"intermediate values need `double` precision. Call `prepare()` with the update rate and duration, "
			"then `set()` a target and `advance()` once per update.");
}
} // namespace snex::docs::sdouble

namespace snex::docs::HiseEvent
{
inline auto getNoteNumber()
{
	return Method("getNoteNumber")
		.withDescription("Reads the note number before event transposition. Use `getFrequency()` for the "
			"pitch including transposition and tuning.")
		.withReturnType("int", "MIDI note number from 0 to 127. Middle C is 60.");
}

inline auto getVelocity()
{
	return Method("getVelocity")
		.withDescription("Reads the note velocity in MIDI units, not as a normalised gain.")
		.withReturnType("int", "Velocity from 0 to 127.");
}

inline auto getChannel()
{
	return Method("getChannel")
		.withDescription("Reads the event's MIDI channel, not an audio channel index.")
		.withReturnType("int", "MIDI channel from 1 to 16 for a channel message.");
}

inline auto setChannel()
{
	return Method("setChannel")
		.withDescription("Changes the MIDI channel of this event in place.")
		.withArgument("int", "channel", "Destination MIDI channel from 1 to 16.");
}

inline auto setVelocity()
{
	return Method("setVelocity")
		.withDescription("Changes the velocity without changing the event type. A zero value does not "
			"turn a note-on into a note-off.")
		.withArgument("int", "velocity", "MIDI velocity from 0 to 127.");
}

inline auto setNoteNumber()
{
	return Method("setNoteNumber")
		.withDescription("Replaces the stored note number. This changes only the event you pass in.")
		.withArgument("int", "noteNumber", "New MIDI note number from 0 to 127.");
}

inline auto getTimeStamp()
{
	return Method("getTimeStamp")
		.withDescription("Locates the event within the current block, not on the host timeline.")
		.withReturnType("int", "Sample offset from the block start. Zero means the first sample.");
}

inline auto getTimestamp()
{
	return Method("getTimestamp")
		.withDescription("HiseScript spelling of `getTimeStamp()`.")
		.withReturnType("int", "Sample offset from the block start.");
}

inline auto setTimestamp()
{
	return Method("setTimestamp")
		.withDescription("Replaces the event timestamp without reordering the event buffer.")
		.withArgument("int", "samples", "Non-negative sample offset from the block start.");
}

inline auto delayEvent()
{
	return Method("delayEvent")
		.withDescription("Adds to the stored timestamp. This does not schedule another callback.")
		.withArgument("int", "samples", "Relative delay in samples. Negative shifts stop at zero.");
}

inline auto getStartOffset()
{
	return Method("getStartOffset")
		.withDescription("Reads the playback start offset, independent of the event timestamp.")
		.withReturnType("int", "Start offset in samples.");
}

inline auto setStartOffset()
{
	return Method("setStartOffset")
		.withDescription("Sets the playback start offset without changing the timestamp.")
		.withArgument("int", "samples", "Start offset from 0 to 65535 samples.");
}

inline auto isNoteOn()
{
	return Method("isNoteOn")
		.withDescription("Tests the event type, not the velocity. Check this before editing note-on data.")
		.withReturnType("int", "1 for a note-on event, otherwise 0.")
		.withExample(R"cpp(
			void handleHiseEvent(HiseEvent& e)
			{
				if (e.isNoteOn())
					e.setVelocity(100);
			})cpp");
}

inline auto isNoteOff()
{
	return Method("isNoteOff")
		.withDescription("Tests for an explicit note-off, not just the absence of a note-on.")
		.withReturnType("int", "1 for a note-off event, otherwise 0.");
}

inline auto setType()
{
	return Method("setType")
		.withDescription("Changes only the type. Invalid types leave the event unchanged.")
		.withArgument("int", "type", "0 Empty, 1 NoteOn, 2 NoteOff, 3 Controller, 4 PitchBend, 5 Aftertouch, "
			"6 AllNotesOff, 7 SongPosition, 8 MidiStart, 9 MidiStop, 10 VolumeFade, 11 PitchFade, "
			"12 TimerEvent, 13 ProgramChange.");
}

inline auto ignoreEvent()
{
	return Method("ignoreEvent")
		.withDescription("Changes the ignored flag without clearing the event.")
		.withArgument("int", "ignore", "Pass 1 to mark the event ignored or 0 to clear the flag.");
}

inline auto isArtificial()
{
	return Method("isArtificial")
		.withDescription("Checks the event's artificial flag.")
		.withReturnType("int", "1 if marked artificial, otherwise 0.");
}

inline auto isProgramChange()
{
	return Method("isProgramChange")
		.withDescription("Checks for a MIDI program change.")
		.withReturnType("int", "1 for a program change, otherwise 0.");
}

inline auto getProgramChangeNumber()
{
	return Method("getProgramChangeNumber")
		.withDescription("Reads the program number without changing the active program.")
		.withReturnType("int", "Program from 0 to 127, or -1 for other event types.");
}

inline auto isController()
{
	return Method("isController")
		.withDescription("Includes pitch wheel and aftertouch messages, as in HiseScript.")
		.withReturnType("int", "1 for a CC, pitch wheel or aftertouch event, otherwise 0.");
}

inline auto getControllerNumber()
{
	return Method("getControllerNumber")
		.withDescription("Identifies the controller after `isController()` returns 1.")
		.withReturnType("int", "CC from 0 to 127, 128 for pitch wheel or 129 for aftertouch.");
}

inline auto setControllerNumber()
{
	return Method("setControllerNumber")
		.withDescription("Ordinary CC numbers change only the number. Use `setType(3)` to select a CC event.")
		.withArgument("int", "number", "CC from 0 to 127, or select pitch wheel (128) or aftertouch (129).");
}

inline auto getControllerValue()
{
	return Method("getControllerValue")
		.withDescription("Reads both MIDI data bytes for the pitch wheel.")
		.withReturnType("int", "0 to 127 for CC and aftertouch, or 0 to 16383 for pitch wheel (centre 8192).");
}

inline auto setControllerValue()
{
	return Method("setControllerValue")
		.withDescription("Set the controller type first so pitch wheel values use both data bytes.")
		.withArgument("int", "value", "0 to 127 for CC and aftertouch, or 0 to 16383 for pitch wheel.");
}

inline auto isMonophonicAfterTouch()
{
	return Method("isMonophonicAfterTouch")
		.withDescription("HISE stores channel and polyphonic pressure under the same aftertouch type.")
		.withReturnType("int", "1 for aftertouch, otherwise 0.");
}

inline auto getMonophonicAftertouchPressure()
{
	return Method("getMonophonicAftertouchPressure")
		.withDescription("Reads the channel pressure value.")
		.withReturnType("int", "MIDI pressure from 0 to 127.");
}

inline auto setMonophonicAfterTouchPressure()
{
	return Method("setMonophonicAfterTouchPressure")
		.withDescription("Writes channel pressure without changing the event type.")
		.withArgument("int", "pressure", "MIDI pressure from 0 to 127.");
}

inline auto isPolyAftertouch()
{
	return Method("isPolyAftertouch")
		.withDescription("Tests the same aftertouch type as `isMonophonicAfterTouch()`.")
		.withReturnType("int", "1 for aftertouch, otherwise 0.");
}

inline auto getPolyAfterTouchNoteNumber()
{
	return Method("getPolyAfterTouchNoteNumber")
		.withDescription("Reads the key associated with polyphonic pressure.")
		.withReturnType("int", "MIDI note number from 0 to 127.");
}

inline auto getPolyAfterTouchPressureValue()
{
	return Method("getPolyAfterTouchPressureValue")
		.withDescription("Reads the pressure on the key returned by `getPolyAfterTouchNoteNumber()`.")
		.withReturnType("int", "MIDI pressure from 0 to 127.");
}

inline auto setPolyAfterTouchNoteNumberAndPressureValue()
{
	return Method("setPolyAfterTouchNoteNumberAndPressureValue")
		.withDescription("Writes both polyphonic pressure fields without changing the event type.")
		.withArgument("int", "noteNumber", "MIDI note number from 0 to 127.")
		.withArgument("int", "pressure", "MIDI pressure from 0 to 127.");
}

inline auto getGain()
{
	return Method("getGain")
		.withDescription("Reads the event gain, independent of note velocity.")
		.withReturnType("int", "Gain in decibels.");
}

inline auto setGain()
{
	return Method("setGain")
		.withDescription("Sets event gain without changing velocity.")
		.withArgument("int", "decibels", "Gain in dB, clamped to -100 through 36.");
}

inline auto getTransposeAmount()
{
	return Method("getTransposeAmount")
		.withDescription("Reads the note transposition separately from the stored note number.")
		.withReturnType("int", "Signed transposition in semitones.");
}

inline auto setTransposeAmount()
{
	return Method("setTransposeAmount")
		.withDescription("Transposes the note without replacing the stored note number.")
		.withArgument("int", "semitones", "Signed transposition in semitones.");
}

inline auto getCoarseDetune()
{
	return Method("getCoarseDetune")
		.withDescription("Reads the coarse tuning component of the event pitch.")
		.withReturnType("int", "Signed offset in semitones.");
}

inline auto setCoarseDetune()
{
	return Method("setCoarseDetune")
		.withDescription("Sets coarse tuning independently of fine tuning.")
		.withArgument("int", "semitones", "Signed offset in semitones.");
}

inline auto getFineDetune()
{
	return Method("getFineDetune")
		.withDescription("Reads the fine tuning component of the event pitch.")
		.withReturnType("int", "Signed offset in cents.");
}

inline auto setFineDetune()
{
	return Method("setFineDetune")
		.withDescription("Sets fine tuning independently of coarse tuning.")
		.withArgument("int", "cents", "Signed offset in cents. 100 cents equals one semitone.");
}

inline auto getFrequency()
{
	return Method("getFrequency")
		.withDescription("Converts the note to a frequency including the event's transposition and pitch factor.")
		.withReturnType("double", "Note frequency in Hz.");
}

inline auto isEmpty()
{
	return Method("isEmpty")
		.withDescription("Checks whether this event is empty, for example after `clear()`.")
		.withReturnType("int", "1 for an empty event, otherwise 0.");
}

inline auto getEventId()
{
	return Method("getEventId")
		.withDescription("Match a note-off to its note-on by ID when several notes of the same pitch overlap.")
		.withReturnType("int", "HISE event ID shared by the related note-on and note-off.");
}

inline auto clear()
{
	return Method("clear")
		.withDescription("Clears the event in place. `isEmpty()` then returns 1. This does not send a note-off.");
}

inline auto create()
{
	return Class("HiseEvent")
		.withDescription("Inspect or edit a MIDI or internal HISE event in `handleHiseEvent(HiseEvent& e)`. "
			"Check the event type before reading note data. Changes through the reference affect the original event.")
		.withMethod(getNoteNumber())
		.withMethod(getVelocity())
		.withMethod(getChannel())
		.withMethod(setChannel())
		.withMethod(setVelocity())
		.withMethod(setNoteNumber())
		.withMethod(getTimeStamp())
		.withMethod(getTimestamp())
		.withMethod(setTimestamp())
		.withMethod(delayEvent())
		.withMethod(getStartOffset())
		.withMethod(setStartOffset())
		.withMethod(isNoteOn())
		.withMethod(isNoteOff())
		.withMethod(setType())
		.withMethod(ignoreEvent())
		.withMethod(isArtificial())
		.withMethod(isProgramChange())
		.withMethod(getProgramChangeNumber())
		.withMethod(isController())
		.withMethod(getControllerNumber())
		.withMethod(setControllerNumber())
		.withMethod(getControllerValue())
		.withMethod(setControllerValue())
		.withMethod(isMonophonicAfterTouch())
		.withMethod(getMonophonicAftertouchPressure())
		.withMethod(setMonophonicAfterTouchPressure())
		.withMethod(isPolyAftertouch())
		.withMethod(getPolyAfterTouchNoteNumber())
		.withMethod(getPolyAfterTouchPressureValue())
		.withMethod(setPolyAfterTouchNoteNumberAndPressureValue())
		.withMethod(getGain())
		.withMethod(setGain())
		.withMethod(getTransposeAmount())
		.withMethod(setTransposeAmount())
		.withMethod(getCoarseDetune())
		.withMethod(setCoarseDetune())
		.withMethod(getFineDetune())
		.withMethod(setFineDetune())
		.withMethod(getFrequency())
		.withMethod(isEmpty())
		.withMethod(getEventId())
		.withMethod(clear());
}
} // namespace snex::docs::HiseEvent

namespace snex::docs::DataReadLock
{
inline auto isLocked()
{
	return Method("isLocked")
		.withDescription("Check this before reading the resource. If the lock failed, skip the read or use a "
			"fallback.")
		.withHint("A successful lock does not guarantee that the buffer contains samples. Check its size too.")
		.withReturnType("int", "1 if the lock is held, otherwise 0.")
		.withExample(R"cpp(
			float readFirst(ExternalData& table)
			{
				DataReadLock lock(table, 0);
				if (lock.isLocked() && table.numSamples > 0)
				{
					block values;
					table.referBlockTo(values, 0);
					if (values.size() > 0)
						return values[0];
				}
				return 0.0f;
			})cpp");
}

inline auto create()
{
	return Class("DataReadLock")
		.withDescription("Use `DataReadLock` before reading `ExternalData` in `process()`. The second argument "
			"defaults to 0 (try once). Check `isLocked()` before accessing the resource.")
		.withWarning(Warning("Audio thread").withDescription("Passing 1 waits for the lock. Never wait on the "
			"audio thread. Pass 0 and skip the read if the lock fails."))
		.withHint("Finish using borrowed views before the lock goes out of scope.")
		.withExample(R"cpp(
			ExternalData ed;
			int position = 0;

			void setExternalData(const ExternalData& source, int index)
			{
				if (index == 0)
				{
					ed = source;
					position = 0;
				}
			}

			void process(ProcessDataDyn& data)
			{
				DataReadLock sl(ed, 0);
				if (!sl.isLocked() || data.getNumChannels() == 0)
					return;

				// Mix a looping audio file into the first channel.
				block samples;
				ed.referBlockTo(samples, 0);
				if (samples.size() == 0)
					return;

				auto channel = data[0];
				for (auto& sample : channel)
				{
					if (position >= samples.size())
						position = 0;
					sample += samples[position++];
				}
			})cpp")
		.withMethod(isLocked());
}
} // namespace snex::docs::DataReadLock

namespace snex::docs::ProcessData
{
inline auto begin()
{
	return Method("begin")
		.withDescription("Starts channel iteration. Prefer `for (auto& ch : data)` to calling this directly.")
		.withReturnType("ChannelPtr", "Handle to the first channel, not a sample buffer.");
}

inline auto size()
{
	return Method("size")
		.withDescription("Counts the channels visited by a range loop over this block.")
		.withReturnType("int", "Number of channels. Use `getNumSamples()` for the length of each channel.");
}

inline auto toChannelData()
{
	return Method("toChannelData")
		.withDescription("Access a channel from a range loop without copying samples. "
			"For a known channel index, use `data[index]` instead.")
		.withReturnType("dyn<float>", "Writable view of one channel, valid only for this callback.")
		.withArgument("ChannelPtr", "channelPtr", "Channel handle from a loop over this same block.")
		.withExample(R"cpp(
			void process(ProcessDataDyn& data)
			{
				for (auto& ch : data)
					for (float& sample : data.toChannelData(ch))
						sample *= 0.5f;
			})cpp");
}

inline auto toEventData()
{
	return Method("toEventData")
		.withDescription("Iterate over the events supplied with this block. Use `getTimeStamp()` on each "
			"event to locate it within the audio.")
		.withReturnType("dyn<HiseEvent>", "Borrowed event view for this callback. It may be empty.");
}

inline auto toFrameData()
{
	return Method("toFrameData")
		.withDescription("Process one sample from every channel together. Use this for stereo operations or "
			"to advance a shared smoother once per frame.")
		.withReturnType("FrameProcessor<NumChannels>", "Iterator over this block. Call `next()` until it "
			"returns 0 so the last frame is written back.")
		.withExample(R"cpp(
			void process(ProcessData<2>& data)
			{
				auto frame = data.toFrameData();
				while (frame.next())
					frame[1] = frame[0];
			})cpp");
}

inline auto getNumChannels()
{
	return Method("getNumChannels")
		.withDescription("Check the channel count before accessing a channel by its zero-based index.")
		.withReturnType("int", "Number of audio channels available in this view.");
}

inline auto getNumSamples()
{
	return Method("getNumSamples")
		.withDescription("Use this as the sample loop bound. The current block can be shorter than "
			"`PrepareSpecs::blockSize`.")
		.withReturnType("int", "Samples per channel in this callback, not the sum across channels.");
}

inline auto as()
{
	return Method("as")
		.withDescription("View the same block through another processing type. Check `getNumChannels()` "
			"before requesting a fixed layout. This does not add, mix or copy channels.")
		.withTypeTemplateParameter("T", "`ProcessDataDyn` or `ProcessData<N>` with no more than the available channels.")
		.withReturnType("T&", "Reference to the same block, valid for this callback.");
}

inline auto common(const juce::String& name)
{
	return Class(name)
		.withMember("const pointer", "events", "Internal event storage. Use `toEventData()` to read the events.")
		.withMember("int", "numSamples", "Samples per channel in this callback. Use `getNumSamples()` for loop bounds.")
		.withMember("int", "numEvents", "Number of events available through `toEventData()`, possibly zero.")
		.withMember("int", "numChannels", "Channel count stored in the block. Use `getNumChannels()` for the "
			"width of the current view.")
		.withMember("int", "shouldReset", "Reserved for internal use. Handle state resets in `reset()` instead.")
		.withMethod(begin())
		.withMethod(size())
		.withMethod(toChannelData())
		.withMethod(toEventData())
		.withMethod(getNumChannels())
		.withMethod(getNumSamples())
		.withMethod(as());
}

inline auto create()
{
	return common("ProcessData")
		.withDescription("Use `ProcessData` in `process()` when the channel count is known at compile time. "
			"Edit channels in place with `data[0]`, `data[1]` and so on, or use `toFrameData()` to work across "
			"channels one frame at a time.")
		.withIntTemplateParameter("NumChannels", "Number of channels in the fixed layout, for example 2 for stereo.")
		.withMethod(toFrameData());
}
} // namespace snex::docs::ProcessData

namespace snex::docs::ProcessDataDyn
{
inline auto create()
{
	return ProcessData::common("ProcessDataDyn")
		.withDescription("Use `ProcessDataDyn` in `process()` to handle a channel count known only at runtime. "
			"Loop over the channels or check `getNumChannels()` before taking a fixed view with `as<T>()`.")
		.withExample(R"cpp(
			void process(ProcessDataDyn& data)
			{
				if (data.getNumChannels() != 2)
					return;

				auto& stereo = data.as<ProcessData<2>>();
				auto frame = stereo.toFrameData();
				while (frame.next())
				{
					float mid = (frame[0] + frame[1]) * 0.5f;
					frame[0] = mid;
					frame[1] = mid;
				}
			})cpp");
}
} // namespace snex::docs::ProcessDataDyn

namespace snex::docs::FrameProcessor
{
inline auto begin()
{
	return Method("begin")
		.withDescription("Starts channel iteration within the current frame. Prefer a range loop over the frame.")
		.withReturnType("float&", "Reference to the first channel's sample in the current frame.");
}

inline auto size()
{
	return Method("size")
		.withDescription("Counts the samples in a single frame, not the frames in the block.")
		.withReturnType("int", "One sample per channel, so this equals `NumChannels`.");
}

inline auto next()
{
	return Method("next")
		.withDescription("The first call makes the first frame available. Each later call writes back your edits "
			"before advancing.")
		.withWarning("Breaking out early can leave the current frame unwritten. Call `next()` until it returns 0.")
		.withReturnType("int", "Nonzero while a frame is available. The final call writes the last frame and returns 0.");
}

inline auto toSpan()
{
	return Method("toSpan")
		.withDescription("Pass the current frame to a `processFrame()` function without copying its samples.")
		.withReturnType("span<float, NumChannels>&", "Writable frame storage reused by the next call to `next()`.")
		.withExample(R"cpp(
			void processFrame(span<float, 2>& frame)
			{
				frame *= 0.5f;
			}

			void process(ProcessData<2>& data)
			{
				auto frame = data.toFrameData();
				while (frame.next())
					processFrame(frame.toSpan());
			})cpp");
}

inline auto create()
{
	return Class("FrameProcessor")
		.withDescription("Get a frame iterator from `ProcessData::toFrameData()` to process all channels at one "
			"sample position. Inside `while (frame.next())`, use `frame[channel]` to read or edit each sample.")
		.withIntTemplateParameter("NumChannels", "Inherited from the fixed channel count of the source block.")
		.withMember("const pointer", "channels", "Internal channel storage. Access samples through `frame[channel]`.")
		.withMember("int", "frameLimit", "Number of frames in the source block. Use `next()` to detect the end.")
		.withMember("int", "frameIndex", "Internal iterator position. Advance with `next()` rather than editing it.")
		.withMember("span<float, NumChannels>", "frameData", "Current frame storage. "
			"Use `toSpan()` to pass it by reference.")
		.withMethod(begin())
		.withMethod(size())
		.withMethod(next())
		.withMethod(toSpan());
}
} // namespace snex::docs::FrameProcessor

namespace snex::docs::OscProcessData
{
inline auto create()
{
	return Class("OscProcessData")
		.withDescription("An oscillator receives a mono output buffer and its starting phase in `process()`. "
			"Generate one value per sample and advance the phase by `delta` each time.")
		.withMember("block", "data", "Writable mono output for this callback. Do not retain the buffer.")
		.withMember("double", "uptime", "Oscillator position in cycles at the start of the block. "
			"Multiply by 2 pi to convert cycles to radians for `Math.sin()`.")
		.withMember("double", "delta", "Cycles per sample, calculated from frequency, ratio and sample rate.")
		.withExample(R"cpp(
			void process(OscProcessData& data)
			{
				double phase = data.uptime;
				for (auto& sample : data.data)
				{
					sample = (float)Math.sin(phase * 6.283185307179586);
					phase += data.delta;
				}
			})cpp");
}
} // namespace snex::docs::OscProcessData

namespace snex::docs::ranges
{
inline auto bounds(const char* name)
{
	return Method(name)
		.withArgument("double", "min", "Range start, corresponding to position 0.")
		.withArgument("double", "max", "Range end, corresponding to position 1. Must differ from the start.");
}

inline auto skew(const char* name)
{
	return bounds(name).withArgument("double", "skew", "Positive curve factor. Use 1 for a linear response.");
}

inline auto step(const char* name)
{
	return bounds(name)
		.withArgument("double", "step", "Positive spacing in the original range units.")
		.withHint("Steps are multiples of `step` measured from zero, not `min`. Snapping moves toward zero, "
			"so a range endpoint off the grid can move outside the range.");
}

inline auto create()
{
	return Class("ranges")
		.withDescription("Use `ranges::` to convert between normalised control positions and parameter values. "
			"Supply the bounds first and the value last. The functions do not clamp their inputs.")
		.withMethod(bounds("from0To1")
			.withDescription("Map a normalised position linearly into a parameter range.")
			.withReturnType("double", "Parameter value. Positions outside `[0, 1]` extrapolate.")
			.withArgument("double", "value", "Normalised position."))
		.withMethod(bounds("to0To1")
			.withDescription("Convert a parameter value to its linear position between the two bounds.")
			.withReturnType("double", "Normalised position, outside `[0, 1]` for out-of-range values.")
			.withArgument("double", "value", "Parameter value in the original units."))
		.withMethod(skew("from0To1Skew")
			.withDescription("Shape the normalised position before mapping it. A skew below 1 gives finer "
				"control near the start of the range.")
			.withReturnType("double", "Parameter value at position `value` raised to the power `1 / skew`.")
			.withArgument("double", "value", "Normalised position in `[0, 1]`.")
			.withExample(R"cpp(
				double cutoffHz(double position)
				{
					// Halfway up the control gives a quarter of the frequency span.
					return ranges::from0To1Skew(20.0, 20000.0, 0.5, position);
				})cpp"))
		.withMethod(skew("to0To1Skew")
			.withDescription("Recover the control position using the same skew as `from0To1Skew()`.")
			.withReturnType("double", "Linear position raised to the power `skew`.")
			.withArgument("double", "value", "Parameter value between the two bounds."))
		.withMethod(step("from0To1Step")
			.withDescription("Map the position linearly, then snap the result to a step.")
			.withReturnType("double", "Stepped parameter value in the original units.")
			.withArgument("double", "value", "Normalised control position."))
		.withMethod(step("to0To1Step")
			.withDescription("Snap the parameter value to a step before normalising it.")
			.withReturnType("double", "Linear position of the snapped value.")
			.withArgument("double", "value", "Parameter value in the original units."));
}
} // namespace snex::docs::ranges

namespace snex::docs::ranges::Identity
{
inline auto create()
{
	return Class("ranges::Identity")
		.withDescription("Use this range when a parameter already receives normalised values. "
			"It passes the input through without scaling or clamping.")
		.withMethod(Method("to0To1")
			.withDescription("Pass the input through unchanged, even outside `[0, 1]`.")
			.withReturnType("static double", "The original input.")
			.withArgument("double", "input", "Position that needs no conversion."));
}
} // namespace snex::docs::ranges::Identity

namespace snex::docs::ChannelPtr
{
inline auto create()
{
	return Class("ChannelPtr")
		.withDescription("Iterating over a processing block yields one handle per channel. "
			"Pass the handle to `data.toChannelData()` to access that channel's samples.")
		.withMember("const pointer", "ptr", "Borrowed channel address. Do not retain it after processing the block.");
}
} // namespace snex::docs::ChannelPtr

namespace snex::docs::RuntimeTargetConnection
{
inline auto create()
{
	return Class("runtime_target::connection")
		.withDescription("The host supplies this opaque connection by const reference to `connectToRuntimeTarget`. "
			"Forward it to child nodes for both connection and disconnection. Do not retain the reference.");
}
} // namespace snex::docs::RuntimeTargetConnection

namespace snex::docs::RuntimeTargetFixed
{
inline auto create()
{
	return Class("runtime_target::fixed")
		.withDescription("Select a runtime resource by its compile-time hash. The host supplies the live "
			"resource when it connects the node.")
		.withIntTemplateParameter("Hash", "Hash of the resource to match.");
}
} // namespace snex::docs::RuntimeTargetFixed

namespace snex::docs::ExternalFunctionMap
{
inline auto create()
{
	return Class("ExternalFunctionMap")
		.withDescription("The host supplies this opaque table of callbacks. Pass it by reference to "
			"`ExternalFunction.init()` with the slot number agreed with the host.");
}
} // namespace snex::docs::ExternalFunctionMap

namespace snex::docs::Globals
{
inline auto create()
{
	return Class("Globals")
		.withDescription("These constants and type aliases are available without an include or a namespace prefix.")
		.withConstant("int", "NumChannels", "Channel count configured at compile time. Use it for fixed layouts "
			"such as `ProcessData<NumChannels>`. For a dynamic block use `data.getNumChannels()` instead.")
		.withAlias("dyn<float>", "block", "Borrow a contiguous buffer of float samples without copying. "
			"The source must remain valid while you read or write the block.")
		.withAlias("span<float, 4>", "float4", "Four inline float values. Use this type for a group of four samples.")
		.withAlias("span<block, NumChannels>", "ChannelData", "One borrowed sample block per configured channel. "
			"Index by channel first, then sample position.")
		.withAlias("dyn<span<float, NumChannels>>", "FrameData", "Borrow a sequence of frames. "
			"Index by frame first, then channel.")
		.withAlias("dyn<HiseEvent>", "HiseEventBuffer", "A borrowed view of events such as the one returned by "
			"`data.toEventData()`. Finish reading it within the current callback.");
}
} // namespace snex::docs::Globals
