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
	return Method("prepare").withArgument("PrepareSpecs", "specs", "");
}

inline auto size()
{
	return Method("size").withReturnType("int", "");
}

inline auto get()
{
	return Method("get").withReturnType("ElementType&", "");
}

inline auto getVoiceIndexForData()
{
	return Method("getVoiceIndexForData").withReturnType("int", "")
		.withArgument("const ElementType&", "data", "");
}

inline auto create()
{
	return Class("PolyData")
		.withTypeTemplateParameter("ElementType", "")
		.withIntTemplateParameter("NumVoices", "")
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
	/** @method ModValue.getChangedValue
	 *  Reads the pending modulation value and clears the change flag.
	 *  @returns 1 if a change was pending, otherwise 0.
	 *  @param value: Receives the stored value. Unchanged if no change was pending.
	 *  @example
	 *  ```cpp
	 *  ModValue mod;
	 *
	 *  int handleModulation(double& value)
	 *  {
	 *  	return mod.getChangedValue(value);
	 *  }
	 *  ```
	 */
	return Method("getChangedValue")
		.withReturnType("int", "")
		.withArgument("double&", "value", "");
}

inline auto getModValue()
{
	/** @method ModValue.getModValue
	 *  Reads the modulation value without clearing the change flag.
	 *  @returns The current modulation value.
	 */
	return Method("getModValue")
		.withReturnType("double", "");
}

inline auto setModValue()
{
	/** @method ModValue.setModValue
	 *  Sets the change flag even if the value stays the same.
	 *  @param newValue: The modulation value to store.
	 */
	return Method("setModValue")
		.withArgument("double", "newValue", "");
}

inline auto setModValueIfChanged()
{
	/** @method ModValue.setModValueIfChanged
	 *  Updates the value and sets the change flag only if the stored float would change.
	 *  @param newValue: The modulation value to compare and store.
	 */
	return Method("setModValueIfChanged")
		.withArgument("double", "newValue", "");
}

inline auto create()
{
	/** @class ModValue
	 *  Stores a modulation value between processing and `handleModulation()`. Use `setModValueIfChanged()` to avoid
	 *  sending the same value twice, then consume the update with `getChangedValue()` in the callback.
	 *  @member changed: Set when an update is pending. `getChangedValue()` clears this flag.
	 *  @member modValue: Stored value. Use `setModValue()` to also set the change flag.
	 */
	return Class("ModValue")
		.withMember("int", "changed", "")
		.withMember("float", "modValue", "")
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
	/** @class sfloat
	 *  Smooth a `float` parameter such as gain with a linear ramp. Set the duration in `prepare()`, call `set()`
	 *  when the target changes, then call `advance()` once per audio frame.
	 *  @example
	 *  ```cpp
	 *  sfloat gain;
	 *
	 *  void prepare(PrepareSpecs specs)
	 *  {
	 *  	gain.prepare(specs.sampleRate, 20.0);
	 *  	gain.set(1.0f);
	 *  	gain.reset();
	 *  }
	 *
	 *  void setGain(float target)
	 *  {
	 *  	gain.set(target);
	 *  }
	 *
	 *  void processFrame(span<float, 2>& frame)
	 *  {
	 *  	frame *= gain.advance();
	 *  }
	 *  ```
	 */
	return Ramp::create("sfloat", "float");
}
} // namespace snex::docs::sfloat

namespace snex::docs::sdouble
{
inline auto create()
{
	/** @class sdouble
	 *  Use this double-precision linear ramp instead of `sfloat` when the target and intermediate values need
	 *  `double` precision. Call `prepare()` with the update rate and duration, then `set()` a target and
	 *  `advance()` once per update.
	 */
	return Ramp::create("sdouble", "double");
}
} // namespace snex::docs::sdouble

namespace snex::docs::HiseEvent
{
inline auto getNoteNumber()
{
	/** @method HiseEvent.getNoteNumber
	 *  Reads the note number before event transposition. Use `getFrequency()` for the pitch including transposition
	 *  and tuning.
	 *  @returns MIDI note number from 0 to 127. Middle C is 60.
	 */
	return Method("getNoteNumber")
		.withReturnType("int", "");
}

inline auto getVelocity()
{
	/** @method HiseEvent.getVelocity
	 *  Reads the note velocity in MIDI units, not as a normalised gain.
	 *  @returns Velocity from 0 to 127.
	 */
	return Method("getVelocity")
		.withReturnType("int", "");
}

inline auto getChannel()
{
	/** @method HiseEvent.getChannel
	 *  Reads the event's MIDI channel, not an audio channel index.
	 *  @returns MIDI channel from 1 to 16 for a channel message.
	 */
	return Method("getChannel")
		.withReturnType("int", "");
}

inline auto setChannel()
{
	/** @method HiseEvent.setChannel
	 *  Changes the MIDI channel of this event in place.
	 *  @param channel: Destination MIDI channel from 1 to 16.
	 */
	return Method("setChannel")
		.withArgument("int", "channel", "");
}

inline auto setVelocity()
{
	/** @method HiseEvent.setVelocity
	 *  Changes the velocity without changing the event type. A zero value does not turn a note-on into a note-off.
	 *  @param velocity: MIDI velocity from 0 to 127.
	 */
	return Method("setVelocity")
		.withArgument("int", "velocity", "");
}

inline auto setNoteNumber()
{
	/** @method HiseEvent.setNoteNumber
	 *  Replaces the stored note number. This changes only the event you pass in.
	 *  @param noteNumber: New MIDI note number from 0 to 127.
	 */
	return Method("setNoteNumber")
		.withArgument("int", "noteNumber", "");
}

inline auto getTimeStamp()
{
	/** @method HiseEvent.getTimeStamp
	 *  Locates the event within the current block, not on the host timeline.
	 *  @returns Sample offset from the block start. Zero means the first sample.
	 */
	return Method("getTimeStamp")
		.withReturnType("int", "");
}

inline auto getTimestamp()
{
	/** @method HiseEvent.getTimestamp
	 *  HiseScript spelling of `getTimeStamp()`.
	 *  @returns Sample offset from the block start.
	 */
	return Method("getTimestamp")
		.withReturnType("int", "");
}

inline auto setTimestamp()
{
	/** @method HiseEvent.setTimestamp
	 *  Replaces the event timestamp without reordering the event buffer.
	 *  @param samples: Non-negative sample offset from the block start.
	 */
	return Method("setTimestamp")
		.withArgument("int", "samples", "");
}

inline auto delayEvent()
{
	/** @method HiseEvent.delayEvent
	 *  Adds to the stored timestamp. This does not schedule another callback.
	 *  @param samples: Relative delay in samples. Negative shifts stop at zero.
	 */
	return Method("delayEvent")
		.withArgument("int", "samples", "");
}

inline auto getStartOffset()
{
	/** @method HiseEvent.getStartOffset
	 *  Reads the playback start offset, independent of the event timestamp.
	 *  @returns Start offset in samples.
	 */
	return Method("getStartOffset")
		.withReturnType("int", "");
}

inline auto setStartOffset()
{
	/** @method HiseEvent.setStartOffset
	 *  Sets the playback start offset without changing the timestamp.
	 *  @param samples: Start offset from 0 to 65535 samples.
	 */
	return Method("setStartOffset")
		.withArgument("int", "samples", "");
}

inline auto isNoteOn()
{
	/** @method HiseEvent.isNoteOn
	 *  Tests the event type, not the velocity. Check this before editing note-on data.
	 *  @returns 1 for a note-on event, otherwise 0.
	 *  @example
	 *  ```cpp
	 *  void handleHiseEvent(HiseEvent& e)
	 *  {
	 *  	if (e.isNoteOn())
	 *  		e.setVelocity(100);
	 *  }
	 *  ```
	 */
	return Method("isNoteOn")
		.withReturnType("int", "");
}

inline auto isNoteOff()
{
	/** @method HiseEvent.isNoteOff
	 *  Tests for an explicit note-off, not just the absence of a note-on.
	 *  @returns 1 for a note-off event, otherwise 0.
	 */
	return Method("isNoteOff")
		.withReturnType("int", "");
}

inline auto setType()
{
	/** @method HiseEvent.setType
	 *  Changes only the type. Invalid types leave the event unchanged.
	 *  @param type: 0 Empty, 1 NoteOn, 2 NoteOff, 3 Controller, 4 PitchBend, 5 Aftertouch, 6 AllNotesOff, 7
	 *  SongPosition, 8 MidiStart, 9 MidiStop, 10 VolumeFade, 11 PitchFade, 12 TimerEvent, 13 ProgramChange.
	 */
	return Method("setType")
		.withArgument("int", "type", "");
}

inline auto ignoreEvent()
{
	/** @method HiseEvent.ignoreEvent
	 *  Changes the ignored flag without clearing the event.
	 *  @param ignore: Pass 1 to mark the event ignored or 0 to clear the flag.
	 */
	return Method("ignoreEvent")
		.withArgument("int", "ignore", "");
}

inline auto isArtificial()
{
	/** @method HiseEvent.isArtificial
	 *  Checks the event's artificial flag.
	 *  @returns 1 if marked artificial, otherwise 0.
	 */
	return Method("isArtificial")
		.withReturnType("int", "");
}

inline auto isProgramChange()
{
	/** @method HiseEvent.isProgramChange
	 *  Checks for a MIDI program change.
	 *  @returns 1 for a program change, otherwise 0.
	 */
	return Method("isProgramChange")
		.withReturnType("int", "");
}

inline auto getProgramChangeNumber()
{
	/** @method HiseEvent.getProgramChangeNumber
	 *  Reads the program number without changing the active program.
	 *  @returns Program from 0 to 127, or -1 for other event types.
	 */
	return Method("getProgramChangeNumber")
		.withReturnType("int", "");
}

inline auto isController()
{
	/** @method HiseEvent.isController
	 *  Includes pitch wheel and aftertouch messages, as in HiseScript.
	 *  @returns 1 for a CC, pitch wheel or aftertouch event, otherwise 0.
	 */
	return Method("isController")
		.withReturnType("int", "");
}

inline auto getControllerNumber()
{
	/** @method HiseEvent.getControllerNumber
	 *  Identifies the controller after `isController()` returns 1.
	 *  @returns CC from 0 to 127, 128 for pitch wheel or 129 for aftertouch.
	 */
	return Method("getControllerNumber")
		.withReturnType("int", "");
}

inline auto setControllerNumber()
{
	/** @method HiseEvent.setControllerNumber
	 *  Ordinary CC numbers change only the number. Use `setType(3)` to select a CC event.
	 *  @param number: CC from 0 to 127, or select pitch wheel (128) or aftertouch (129).
	 */
	return Method("setControllerNumber")
		.withArgument("int", "number", "");
}

inline auto getControllerValue()
{
	/** @method HiseEvent.getControllerValue
	 *  Reads both MIDI data bytes for the pitch wheel.
	 *  @returns 0 to 127 for CC and aftertouch, or 0 to 16383 for pitch wheel (centre 8192).
	 */
	return Method("getControllerValue")
		.withReturnType("int", "");
}

inline auto setControllerValue()
{
	/** @method HiseEvent.setControllerValue
	 *  Set the controller type first so pitch wheel values use both data bytes.
	 *  @param value: 0 to 127 for CC and aftertouch, or 0 to 16383 for pitch wheel.
	 */
	return Method("setControllerValue")
		.withArgument("int", "value", "");
}

inline auto isMonophonicAfterTouch()
{
	/** @method HiseEvent.isMonophonicAfterTouch
	 *  HISE stores channel and polyphonic pressure under the same aftertouch type.
	 *  @returns 1 for aftertouch, otherwise 0.
	 */
	return Method("isMonophonicAfterTouch")
		.withReturnType("int", "");
}

inline auto getMonophonicAftertouchPressure()
{
	/** @method HiseEvent.getMonophonicAftertouchPressure
	 *  Reads the channel pressure value.
	 *  @returns MIDI pressure from 0 to 127.
	 */
	return Method("getMonophonicAftertouchPressure")
		.withReturnType("int", "");
}

inline auto setMonophonicAfterTouchPressure()
{
	/** @method HiseEvent.setMonophonicAfterTouchPressure
	 *  Writes channel pressure without changing the event type.
	 *  @param pressure: MIDI pressure from 0 to 127.
	 */
	return Method("setMonophonicAfterTouchPressure")
		.withArgument("int", "pressure", "");
}

inline auto isPolyAftertouch()
{
	/** @method HiseEvent.isPolyAftertouch
	 *  Tests the same aftertouch type as `isMonophonicAfterTouch()`.
	 *  @returns 1 for aftertouch, otherwise 0.
	 */
	return Method("isPolyAftertouch")
		.withReturnType("int", "");
}

inline auto getPolyAfterTouchNoteNumber()
{
	/** @method HiseEvent.getPolyAfterTouchNoteNumber
	 *  Reads the key associated with polyphonic pressure.
	 *  @returns MIDI note number from 0 to 127.
	 */
	return Method("getPolyAfterTouchNoteNumber")
		.withReturnType("int", "");
}

inline auto getPolyAfterTouchPressureValue()
{
	/** @method HiseEvent.getPolyAfterTouchPressureValue
	 *  Reads the pressure on the key returned by `getPolyAfterTouchNoteNumber()`.
	 *  @returns MIDI pressure from 0 to 127.
	 */
	return Method("getPolyAfterTouchPressureValue")
		.withReturnType("int", "");
}

inline auto setPolyAfterTouchNoteNumberAndPressureValue()
{
	/** @method HiseEvent.setPolyAfterTouchNoteNumberAndPressureValue
	 *  Writes both polyphonic pressure fields without changing the event type.
	 *  @param noteNumber: MIDI note number from 0 to 127.
	 *  @param pressure: MIDI pressure from 0 to 127.
	 */
	return Method("setPolyAfterTouchNoteNumberAndPressureValue")
		.withArgument("int", "noteNumber", "")
		.withArgument("int", "pressure", "");
}

inline auto getGain()
{
	/** @method HiseEvent.getGain
	 *  Reads the event gain, independent of note velocity.
	 *  @returns Gain in decibels.
	 */
	return Method("getGain")
		.withReturnType("int", "");
}

inline auto setGain()
{
	/** @method HiseEvent.setGain
	 *  Sets event gain without changing velocity.
	 *  @param decibels: Gain in dB, clamped to -100 through 36.
	 */
	return Method("setGain")
		.withArgument("int", "decibels", "");
}

inline auto getTransposeAmount()
{
	/** @method HiseEvent.getTransposeAmount
	 *  Reads the note transposition separately from the stored note number.
	 *  @returns Signed transposition in semitones.
	 */
	return Method("getTransposeAmount")
		.withReturnType("int", "");
}

inline auto setTransposeAmount()
{
	/** @method HiseEvent.setTransposeAmount
	 *  Transposes the note without replacing the stored note number.
	 *  @param semitones: Signed transposition in semitones.
	 */
	return Method("setTransposeAmount")
		.withArgument("int", "semitones", "");
}

inline auto getCoarseDetune()
{
	/** @method HiseEvent.getCoarseDetune
	 *  Reads the coarse tuning component of the event pitch.
	 *  @returns Signed offset in semitones.
	 */
	return Method("getCoarseDetune")
		.withReturnType("int", "");
}

inline auto setCoarseDetune()
{
	/** @method HiseEvent.setCoarseDetune
	 *  Sets coarse tuning independently of fine tuning.
	 *  @param semitones: Signed offset in semitones.
	 */
	return Method("setCoarseDetune")
		.withArgument("int", "semitones", "");
}

inline auto getFineDetune()
{
	/** @method HiseEvent.getFineDetune
	 *  Reads the fine tuning component of the event pitch.
	 *  @returns Signed offset in cents.
	 */
	return Method("getFineDetune")
		.withReturnType("int", "");
}

inline auto setFineDetune()
{
	/** @method HiseEvent.setFineDetune
	 *  Sets fine tuning independently of coarse tuning.
	 *  @param cents: Signed offset in cents. 100 cents equals one semitone.
	 */
	return Method("setFineDetune")
		.withArgument("int", "cents", "");
}

inline auto getFrequency()
{
	/** @method HiseEvent.getFrequency
	 *  Converts the note to a frequency including the event's transposition and pitch factor.
	 *  @returns Note frequency in Hz.
	 */
	return Method("getFrequency")
		.withReturnType("double", "");
}

inline auto isEmpty()
{
	/** @method HiseEvent.isEmpty
	 *  Checks whether this event is empty, for example after `clear()`.
	 *  @returns 1 for an empty event, otherwise 0.
	 */
	return Method("isEmpty")
		.withReturnType("int", "");
}

inline auto getEventId()
{
	/** @method HiseEvent.getEventId
	 *  Match a note-off to its note-on by ID when several notes of the same pitch overlap.
	 *  @returns HISE event ID shared by the related note-on and note-off.
	 */
	return Method("getEventId")
		.withReturnType("int", "");
}

inline auto clear()
{
	/** @method HiseEvent.clear
	 *  Clears the event in place. `isEmpty()` then returns 1. This does not send a note-off.
	 */
	return Method("clear");
}

inline auto create()
{
	/** @class HiseEvent
	 *  Inspect or edit a MIDI or internal HISE event in `handleHiseEvent(HiseEvent& e)`. Check the event type
	 *  before reading note data. Changes through the reference affect the original event.
	 */
	return Class("HiseEvent")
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
	/** @method DataReadLock.isLocked
	 *  Check this before reading the resource. If the lock failed, skip the read or use a fallback.
	 *  @hint A successful lock does not guarantee that the buffer contains samples. Check its size too.
	 *  @returns 1 if the lock is held, otherwise 0.
	 *  @example
	 *  ```cpp
	 *  float readFirst(ExternalData& table)
	 *  {
	 *  	DataReadLock lock(table, 0);
	 *  	if (lock.isLocked() && table.numSamples > 0)
	 *  	{
	 *  		block values;
	 *  		table.referBlockTo(values, 0);
	 *  		if (values.size() > 0)
	 *  			return values[0];
	 *  	}
	 *  	return 0.0f;
	 *  }
	 *  ```
	 */
	return Method("isLocked")
		.withReturnType("int", "");
}

inline auto create()
{
	/** @class DataReadLock
	 *  Use `DataReadLock` before reading `ExternalData` in `process()`. The second argument defaults to 0 (try
	 *  once). Check `isLocked()` before accessing the resource.
	 *  @warning Audio thread: Passing 1 waits for the lock. Never wait on the audio thread. Pass 0 and skip the
	 *  read if the lock fails.
	 *  @hint Finish using borrowed views before the lock goes out of scope.
	 *  @example
	 *  ```cpp
	 *  ExternalData ed;
	 *  int position = 0;
	 *
	 *  void setExternalData(const ExternalData& source, int index)
	 *  {
	 *  	if (index == 0)
	 *  	{
	 *  		ed = source;
	 *  		position = 0;
	 *  	}
	 *  }
	 *
	 *  void process(ProcessDataDyn& data)
	 *  {
	 *  	DataReadLock sl(ed, 0);
	 *  	if (!sl.isLocked() || data.getNumChannels() == 0)
	 *  		return;
	 *
	 *  	// Mix a looping audio file into the first channel.
	 *  	block samples;
	 *  	ed.referBlockTo(samples, 0);
	 *  	if (samples.size() == 0)
	 *  		return;
	 *
	 *  	auto channel = data[0];
	 *  	for (auto& sample : channel)
	 *  	{
	 *  		if (position >= samples.size())
	 *  			position = 0;
	 *  		sample += samples[position++];
	 *  	}
	 *  }
	 *  ```
	 */
	return Class("DataReadLock")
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
	/** @class ProcessData
	 *  Use `ProcessData` in `process()` when the channel count is known at compile time. Edit channels in place
	 *  with `data[0]`, `data[1]` and so on, or use `toFrameData()` to work across channels one frame at a time.
	 *  @param NumChannels: Number of channels in the fixed layout, for example 2 for stereo.
	 */
	return common("ProcessData")
		.withIntTemplateParameter("NumChannels", "")
		.withMethod(toFrameData());
}
} // namespace snex::docs::ProcessData

namespace snex::docs::ProcessDataDyn
{
inline auto create()
{
	/** @class ProcessDataDyn
	 *  Use `ProcessDataDyn` in `process()` to handle a channel count known only at runtime. Loop over the channels
	 *  or check `getNumChannels()` before taking a fixed view with `as<T>()`.
	 *  @example
	 *  ```cpp
	 *  void process(ProcessDataDyn& data)
	 *  {
	 *  	if (data.getNumChannels() != 2)
	 *  		return;
	 *
	 *  	auto& stereo = data.as<ProcessData<2>>();
	 *  	auto frame = stereo.toFrameData();
	 *  	while (frame.next())
	 *  	{
	 *  		float mid = (frame[0] + frame[1]) * 0.5f;
	 *  		frame[0] = mid;
	 *  		frame[1] = mid;
	 *  	}
	 *  }
	 *  ```
	 */
	return ProcessData::common("ProcessDataDyn");
}
} // namespace snex::docs::ProcessDataDyn

namespace snex::docs::FrameProcessor
{
inline auto begin()
{
	/** @method FrameProcessor.begin
	 *  Starts channel iteration within the current frame. Prefer a range loop over the frame.
	 *  @returns Reference to the first channel's sample in the current frame.
	 */
	return Method("begin")
		.withReturnType("float&", "");
}

inline auto size()
{
	/** @method FrameProcessor.size
	 *  Counts the samples in a single frame, not the frames in the block.
	 *  @returns One sample per channel, so this equals `NumChannels`.
	 */
	return Method("size")
		.withReturnType("int", "");
}

inline auto next()
{
	/** @method FrameProcessor.next
	 *  The first call makes the first frame available. Each later call writes back your edits before advancing.
	 *  @warning Breaking out early can leave the current frame unwritten. Call `next()` until it returns 0.
	 *  @returns Nonzero while a frame is available. The final call writes the last frame and returns 0.
	 */
	return Method("next")
		.withReturnType("int", "");
}

inline auto toSpan()
{
	/** @method FrameProcessor.toSpan
	 *  Pass the current frame to a `processFrame()` function without copying its samples.
	 *  @returns Writable frame storage reused by the next call to `next()`.
	 *  @example
	 *  ```cpp
	 *  void processFrame(span<float, 2>& frame)
	 *  {
	 *  	frame *= 0.5f;
	 *  }
	 *
	 *  void process(ProcessData<2>& data)
	 *  {
	 *  	auto frame = data.toFrameData();
	 *  	while (frame.next())
	 *  		processFrame(frame.toSpan());
	 *  }
	 *  ```
	 */
	return Method("toSpan")
		.withReturnType("span<float, NumChannels>&", "");
}

inline auto create()
{
	/** @class FrameProcessor
	 *  Get a frame iterator from `ProcessData::toFrameData()` to process all channels at one sample position.
	 *  Inside `while (frame.next())`, use `frame[channel]` to read or edit each sample.
	 *  @param NumChannels: Inherited from the fixed channel count of the source block.
	 *  @member channels: Internal channel storage. Access samples through `frame[channel]`.
	 *  @member frameLimit: Number of frames in the source block. Use `next()` to detect the end.
	 *  @member frameIndex: Internal iterator position. Advance with `next()` rather than editing it.
	 *  @member frameData: Current frame storage. Use `toSpan()` to pass it by reference.
	 */
	return Class("FrameProcessor")
		.withIntTemplateParameter("NumChannels", "")
		.withMember("const pointer", "channels", "")
		.withMember("int", "frameLimit", "")
		.withMember("int", "frameIndex", "")
		.withMember("span<float, NumChannels>", "frameData", "")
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
	/** @class OscProcessData
	 *  An oscillator receives a mono output buffer and its starting phase in `process()`. Generate one value per
	 *  sample and advance the phase by `delta` each time.
	 *  @member data: Writable mono output for this callback. Do not retain the buffer.
	 *  @member uptime: Oscillator position in cycles at the start of the block. Multiply by 2 pi to convert cycles
	 *  to radians for `Math.sin()`.
	 *  @member delta: Cycles per sample, calculated from frequency, ratio and sample rate.
	 *  @example
	 *  ```cpp
	 *  void process(OscProcessData& data)
	 *  {
	 *  	double phase = data.uptime;
	 *  	for (auto& sample : data.data)
	 *  	{
	 *  		sample = (float)Math.sin(phase * 6.283185307179586);
	 *  		phase += data.delta;
	 *  	}
	 *  }
	 *  ```
	 */
	return Class("OscProcessData")
		.withMember("block", "data", "")
		.withMember("double", "uptime", "")
		.withMember("double", "delta", "");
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
	/** @namespace ranges
	 *  Use `ranges::` to convert between normalised control positions and parameter values. Supply the bounds first
	 *  and the value last. The functions do not clamp their inputs.
	 */
	return Class("ranges")
		/** @method ranges.from0To1
		 *  Map a normalised position linearly into a parameter range.
		 *  @returns Parameter value. Positions outside `[0, 1]` extrapolate.
		 *  @param value: Normalised position.
		 */
		.withMethod(bounds("from0To1")
			.withReturnType("double", "")
			.withArgument("double", "value", ""))
		/** @method ranges.to0To1
		 *  Convert a parameter value to its linear position between the two bounds.
		 *  @returns Normalised position, outside `[0, 1]` for out-of-range values.
		 *  @param value: Parameter value in the original units.
		 */
		.withMethod(bounds("to0To1")
			.withReturnType("double", "")
			.withArgument("double", "value", ""))
		/** @method ranges.from0To1Skew
		 *  Shape the normalised position before mapping it. A skew below 1 gives finer control near the start of
		 *  the range.
		 *  @returns Parameter value at position `value` raised to the power `1 / skew`.
		 *  @param value: Normalised position in `[0, 1]`.
		 *  @example
		 *  ```cpp
		 *  double cutoffHz(double position)
		 *  {
		 *  	// Halfway up the control gives a quarter of the frequency span.
		 *  	return ranges::from0To1Skew(20.0, 20000.0, 0.5, position);
		 *  }
		 *  ```
		 */
		.withMethod(skew("from0To1Skew")
			.withReturnType("double", "")
			.withArgument("double", "value", ""))
		/** @method ranges.to0To1Skew
		 *  Recover the control position using the same skew as `from0To1Skew()`.
		 *  @returns Linear position raised to the power `skew`.
		 *  @param value: Parameter value between the two bounds.
		 */
		.withMethod(skew("to0To1Skew")
			.withReturnType("double", "")
			.withArgument("double", "value", ""))
		/** @method ranges.from0To1Step
		 *  Map the position linearly, then snap the result to a step.
		 *  @returns Stepped parameter value in the original units.
		 *  @param value: Normalised control position.
		 */
		.withMethod(step("from0To1Step")
			.withReturnType("double", "")
			.withArgument("double", "value", ""))
		/** @method ranges.to0To1Step
		 *  Snap the parameter value to a step before normalising it.
		 *  @returns Linear position of the snapped value.
		 *  @param value: Parameter value in the original units.
		 */
		.withMethod(step("to0To1Step")
			.withReturnType("double", "")
			.withArgument("double", "value", ""));
}
} // namespace snex::docs::ranges

namespace snex::docs::ranges::Identity
{
inline auto create()
{
	/** @class ranges::Identity
	 *  Use this range when a parameter already receives normalised values. It passes the input through without
	 *  scaling or clamping.
	 */
	return Class("ranges::Identity")
		/** @method ranges::Identity.to0To1
		 *  Pass the input through unchanged, even outside `[0, 1]`.
		 *  @returns The original input.
		 *  @param input: Position that needs no conversion.
		 */
		.withMethod(Method("to0To1")
			.withReturnType("static double", "")
			.withArgument("double", "input", ""));
}
} // namespace snex::docs::ranges::Identity

namespace snex::docs::ChannelPtr
{
inline auto create()
{
	/** @class ChannelPtr
	 *  Iterating over a processing block yields one handle per channel. Pass the handle to `data.toChannelData()`
	 *  to access that channel's samples.
	 *  @member ptr: Borrowed channel address. Do not retain it after processing the block.
	 */
	return Class("ChannelPtr")
		.withMember("const pointer", "ptr", "");
}
} // namespace snex::docs::ChannelPtr

namespace snex::docs::RuntimeTargetConnection
{
inline auto create()
{
	/** @class runtime_target::connection
	 *  The host supplies this opaque connection by const reference to `connectToRuntimeTarget`. Forward it to child
	 *  nodes for both connection and disconnection. Do not retain the reference.
	 */
	return Class("runtime_target::connection");
}
} // namespace snex::docs::RuntimeTargetConnection

namespace snex::docs::RuntimeTargetFixed
{
inline auto create()
{
	/** @class runtime_target::fixed
	 *  Select a runtime resource by its compile-time hash. The host supplies the live resource when it connects the
	 *  node.
	 *  @param Hash: Hash of the resource to match.
	 */
	return Class("runtime_target::fixed")
		.withIntTemplateParameter("Hash", "");
}
} // namespace snex::docs::RuntimeTargetFixed

namespace snex::docs::ExternalFunctionMap
{
inline auto create()
{
	/** @class ExternalFunctionMap
	 *  The host supplies this opaque table of callbacks. Pass it by reference to `ExternalFunction.init()` with the
	 *  slot number agreed with the host.
	 */
	return Class("ExternalFunctionMap");
}
} // namespace snex::docs::ExternalFunctionMap

namespace snex::docs::Globals
{
inline auto create()
{
	/** @namespace Globals
	 *  These constants and type aliases are available without an include or a namespace prefix.
	 */
	return Class("Globals")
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
