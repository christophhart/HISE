namespace snex::docs::wrappers
{
using juce::String;

inline auto exposedObject(bool self)
{
	return Method("getObject")
		.withDescription("Access the node exposed to parameter connections.")
		.withReturnType("auto&", self ? "Reference to this wrapper, including its controls."
			: "Reference to the first node or wrapper that exposes itself along the chain.");
}

inline auto wrappedObject(bool opaque = false)
{
	return Method("getWrappedObject")
		.withDescription("Look through nested wrappers to reach the underlying processor.")
		.withReturnType("auto&", opaque ? "Reference to this opaque MIDI wrapper, not its event converter."
			: "Reference to the innermost processor, stopping at an opaque wrapper.");
}

inline auto prepare(const String& description)
{
	return Method("prepare").withDescription(description)
		.withArgument("PrepareSpecs", "specs", "Host sample rate, maximum block size, channel and voice settings.");
}

inline auto event(const String& description)
{
	return Method("handleHiseEvent").withDescription(description)
		.withArgument("HiseEvent&", "e", "Incoming event to inspect or modify.");
}

inline auto externalData(const String& description)
{
	return Method("setExternalData").withDescription(description)
		.withArgument("const ExternalData&", "data", "Host resource descriptor.")
		.withArgument("int", "index", "Resource slot.");
}

inline auto forwardSource()
{
	return externalData("Pass the host resource through to the child before processing it.")
		.withAvailability("Only available when `ObjectClass` provides `setExternalData()`.");
}

// The wrapper registers concrete callback overloads, not a method template. A mono compiler
// omits the stereo overload. Fixed-channel wrappers redirect the bodies, not the signatures.
inline auto blocks(Class owner, const String& description, const String& frame = {})
{
	for (int channels : { 1, 2 })
	{
		auto add = [&](Method method)
		{
			if (channels == 2)
				method = method.withAvailability("When the compiler registers stereo callbacks.");
			owner = std::move(owner).withMethod(method);
		};
		add(Method("process").withDescription(description)
			.withArgument("ProcessData<" + String(channels) + ">&", "data", "Current audio block and events."));
		if (frame.isNotEmpty())
			add(Method("processFrame").withDescription(frame)
				.withArgument("span<float, " + String(channels) + ">&", "frame", "One sample per channel."));
	}
	return owner;
}

inline auto node(Class owner, bool self, const String& process = "Process the block with the wrapped node.",
                 const String& frame = "Process one frame with the wrapped node.", bool midi = false)
{
	owner = owner.withInclude("wrap")
		.withMember("ObjectClass", "obj", "The immediate child owned by this wrapper.")
		.withMethod(exposedObject(self))
		.withMethod(wrappedObject(midi))
		.withMethod(prepare("Configure the child before processing starts."))
		.withMethod(Method("reset").withDescription(midi ? "Leave the pending MIDI value unchanged."
			: "Clear the wrapped node's processing state."))
		.withMethod(event(midi ? "Ask `getMidiValue()` for an update and store it if the value changed."
			: "Forward an individual event to the wrapped node."));
	if (self && !midi)
		owner = std::move(owner).withMethod(Method("setParameter")
			.withDescription("Forward a parameter update to the wrapped node.")
			.withIntTemplateParameter("P", "Compile-time parameter index on the child.")
			.withArgument("double", "value", "Value in the child parameter's range."));
	return blocks(std::move(owner), process, frame);
}

namespace Init
{
inline auto create()
{
	/** @class wrap::init
	 *  @internal
	 *  Apply custom settings when the node is constructed. Give the initialiser a constructor that accepts the
	 *  child by reference so it can configure that instance.
	 *  @param ObjectClass: Node to initialise before processing.
	 *  @param InitialiserClass: Type constructed with an `ObjectClass&`.
	 *  @member initialiser: Initialiser stored alongside the node.
	 */
	return node(Class("wrap::init")
		.withTypeTemplateParameter("ObjectClass", "")
		.withTypeTemplateParameter("InitialiserClass", "")
		.withMember("InitialiserClass", "initialiser", ""), true);
}
}

namespace Data
{
inline auto create()
{
	/** @class wrap::data
	 *  Route external resources through a handler rather than binding them directly on the node. Forward the host's
	 *  `setExternalData()` callback to this wrapper.
	 *  @param ObjectClass: Node whose resources the handler configures.
	 *  @param DataHandler: Handler with `NumAudioFiles`, `NumTables` and `NumSliderPacks` and a `setExternalData`
	 *  callback taking the node, descriptor and slot.
	 *  @member initialiser: Handler that maps resource slots to the node.
	 */
	return node(Class("wrap::data")
		.withTypeTemplateParameter("ObjectClass", "")
		.withTypeTemplateParameter("DataHandler", "")
		.withMember("DataHandler", "initialiser", ""), true)
		/** @method wrap::data.setExternalData
		 *  Ask the handler to bind this resource to the exposed child.
		 *  @param data: Host resource descriptor.
		 *  @param index: Resource slot.
		 */
		.withMethod(Method("setExternalData")
			.withArgument("const ExternalData&", "data", "")
			.withArgument("int", "index", "", 0));
}
}

namespace Event
{
inline auto create()
{
	/** @class wrap::event
	 *  Deliver events at their sample offsets instead of once per block. Pass the original block to `process()` and
	 *  let the wrapper dispatch its events.
	 *  @param ObjectClass: Node with `process()` and `handleHiseEvent()` callbacks.
	 */
	return node(Class("wrap::event")
		.withTypeTemplateParameter("ObjectClass", ""), false,
		"Split the block at non-ignored events and call `handleHiseEvent()` between the audio slices.");
}
}

namespace Fix
{
inline auto create()
{
	/** @class wrap::fix
	 *  Select a fixed channel count for a processor with several channel layouts. Supply blocks and frames matching
	 *  the selected layout.
	 *  @param NumChannels: Registered channel count matching any fixed layout on the child.
	 *  @param ObjectClass: Node supporting the selected channel count.
	 */
	return node(Class("wrap::fix")
		.withIntTemplateParameter("NumChannels", "")
		.withTypeTemplateParameter("ObjectClass", ""), false);
}
}

namespace FixBlock
{
inline auto create()
{
	/** @class wrap::fix_block
	 *  Limit the size of blocks reaching a node. The wrapper adjusts the child's preparation settings but does not
	 *  pad short blocks.
	 *  @example
	 *  ```cpp
	 *  #include <wrap>
	 *  #include <core>
	 *  wrap::fix_block<64, core::gain<1>> gain;
	 *
	 *  void prepare(PrepareSpecs specs) { gain.prepare(specs); }
	 *  void process(ProcessData<2>& data) { gain.process(data); }
	 *  ```
	 *  @param BlockSize: Positive maximum number of samples per child call.
	 *  @param ObjectClass: Node that accepts blocks up to `BlockSize` samples.
	 */
	return node(Class("wrap::fix_block")
		.withIntTemplateParameter("BlockSize", "")
		.withTypeTemplateParameter("ObjectClass", ""), false,
		"Split the block into chunks with their events. The last chunk may be shorter than `BlockSize`.")
		.withMethod(forwardSource());
}
}

namespace Frame
{
inline auto create()
{
	/** @class wrap::frame
	 *  Run a frame processor on blocks without writing a block loop in the child. Implement `processFrame()` for
	 *  the selected channel count.
	 *  @param NumChannels: Frame width matching any fixed channel count on the child.
	 *  @param ObjectClass: Node that processes one sample across channels.
	 */
	return node(Class("wrap::frame")
		.withIntTemplateParameter("NumChannels", "")
		.withTypeTemplateParameter("ObjectClass", ""), false,
		"Visit each frame in order and pass its writable samples to the child's `processFrame()`.");
}
}

namespace Mod
{
inline auto create()
{
	/** @class wrap::mod
	 *  Send modulation changes to a parameter after each processing call. Connect the target through
	 *  `getParameter()` before processing.
	 *  @param ParameterClass: SNEX parameter type that receives changes via `call()`.
	 *  @param ObjectClass: Modulation source implementing `int handleModulation(double&)`.
	 *  @member p: Parameter connection used for modulation updates.
	 */
	return node(Class("wrap::mod")
		.withTypeTemplateParameter("ParameterClass", "")
		.withTypeTemplateParameter("ObjectClass", "")
		.withMember("ParameterClass", "p", ""), true,
		"Process the block, then check for a modulation update.",
		"Process one frame, then check for a modulation update.")
		/** @method wrap::mod.checkModValue
		 *  Poll `handleModulation()` and call the parameter only if it reports a change.
		 */
		.withMethod(Method("checkModValue"))
		/** @method wrap::mod.getParameter
		 *  Access the modulation target for connection.
		 *  @returns Reference to the wrapper's parameter connection.
		 */
		.withMethod(Method("getParameter")
			.withReturnType("ParameterClass&", ""));
}
}

namespace Node
{
inline auto create()
{
	/** @class wrap::node
	 *  Expose a processor as a node using its nested `metadata` declaration. Use the declared channel count when
	 *  passing blocks or frames.
	 *  @param ObjectClass: Processor with `NodeId` and `NumChannels` in `metadata`.
	 */
	return node(Class("wrap::node")
		.withTypeTemplateParameter("ObjectClass", ""), true)
		.withMethod(externalData("Forward a host resource to the child's `setExternalData()` callback."));
}
}

namespace Midi
{
inline auto create()
{
	/** @class core::midi
	 *  Turn incoming events into modulation without changing the audio. Include `<core>` for the namespace as well
	 *  as `<wrap>` for the template. Forward events to `handleHiseEvent()` and poll `handleModulation()` for
	 *  changes.
	 *  @param ObjectClass: Converter with `prepare()` and `getMidiValue(e, value)` that writes a double and reports
	 *  whether it supplied a value.
	 *  @member v: Pending modulation value from the converter.
	 */
	return node(Class("core::midi")
		.withTypeTemplateParameter("ObjectClass", "")
		.withMember("ModValue", "v", ""), true,
		"Leave the block unchanged; supply events separately.", "Leave the frame unchanged.", true)
		/** @method core::midi.handleModulation
		 *  Consume the pending modulation change, if any.
		 *  @returns Nonzero if a change was consumed.
		 *  @param value: Receives the new value only when a change is pending.
		 */
		.withMethod(Method("handleModulation")
			.withReturnType("int", "")
			.withArgument("double&", "value", ""));
}
}

inline auto control(const String& name, const String& description, const String& help, const String& type = "double")
{
	return Method(name).withDescription(description).withArgument(type, "value", help);
}

inline auto fft(Class owner, const String& state, const String& process)
{
	owner = owner.withInclude("wrap")
		.withWarning("Set size, window, overlap and format outside audio callbacks. Changes can rebuild the transform "
			"and prepare and reset the child. Use a separate wrapper for each playing voice.")
		.withTypeTemplateParameter("ObjectClass", "Spectral processor with `void process(ProcessDataDyn& spectrum)`. "
			"Optionally implement `void setFFTInfo(const FFTInfo& info)` to receive layout and timing before each frame.")
		.withMember("ObjectClass", "obj", "Child that processes the spectral planes.")
		.withMember(state, "engine", "Internal transform storage. Use the wrapper controls rather than editing it.")
		.withMethod(exposedObject(true))
		.withMethod(wrappedObject());
	for (auto type : { "double", "int" })
	{
		owner = std::move(owner)
			.withMethod(Method("setParameter")
				.withDescription("Set a wrapper control or forward a higher index to the child. "
					"Change structural controls only outside audio processing.")
				.withIntTemplateParameter("P", "Nonnegative `Parameters` index. Child indices start after all "
					"wrapper controls, including transport controls.")
				.withArgument(type, "value", "Value in the selected control's units."))
			.withMethod(control("setFFTSize", "Select the transform length before preparing the wrapper.",
				"`FFTSize` index such as `FFTSize::S1024`, not the sample count.", type))
			.withMethod(control("setWindowType", "Choose the window before preparing the wrapper.",
				"`WindowType` index such as `WindowType::Hann`.", type));
	}
	return blocks(std::move(owner)
		.withMethod(control("setOverlap", "Set the shared portion of adjacent windows before preparation.",
			"Fraction from 0 to 0.99. A value of 0.75 advances by a quarter window."))
		.withMethod(control("setDataFormat", "Choose the spectral plane layout before preparation.",
			"0 for real/imaginary or 1 for magnitude/phase. Add 2 for amplitude normalisation."))
		.withMethod(Method("getFFTSize").withDescription("Read the requested transform length.")
			.withReturnType("int", "Window length in samples, not the `FFTSize` index."))
		.withMethod(Method("getHopSize").withDescription("Read the nominal spacing derived from size and overlap.")
			.withReturnType("int", "Samples per hop before transport scaling, at least one."))
		.withMethod(Method("getLatency").withDescription("Read the prepared audio delay.")
			.withReturnType("int", "One transform length in samples for `wrap::fft`, zero for the other modes."))
		.withMethod(prepare("Prepare the transform, then pass spectral processing settings to the child if supported."))
		.withMethod(Method("reset").withDescription("Clear transform history and reset the child if supported."))
		.withMethod(Method("process").withDescription(process)
			.withArgument("ProcessDataDyn&", "data", "Host audio block with a runtime channel count.")), process);
}

inline auto outputHop()
{
	return control("setOutputHopSize", "Scale the interval between synthesised frames without rebuilding the FFT.",
		"Factor from 0.25 to 4 applied to the nominal hop, not a sample count.");
}

namespace FFT
{
inline auto create()
{
	/** @class wrap::fft
	 *  Modify incoming audio in the frequency domain and reconstruct it in place. Prepare the wrapper with host
	 *  settings and edit the spectrum in the child's block callback.
	 *  @example
	 *  ```cpp
	 *  #include <wrap>
	 *  struct Spectrum
	 *  {
	 *  	void process(ProcessDataDyn& spectrum) {}
	 *  };
	 *  using Effect = wrap::fft<Spectrum>;
	 *  Effect effect;
	 *
	 *  void prepare(PrepareSpecs specs)
	 *  {
	 *  	effect.setFFTSize(Effect::FFTSize::S1024);
	 *  	effect.prepare(specs);
	 *  }
	 *  void process(ProcessData<2>& audio) { effect.process(audio); }
	 *  ```
	 */
	return fft(Class("wrap::fft"), "FFTState", "Transform the input, process each spectrum and replace the block with delayed audio.");
}
}

namespace Analyser
{
inline auto create()
{
	/** @class wrap::fft_analyser
	 *  Inspect spectra without changing or delaying the input. Prepare with host settings, then pass each block to
	 *  `process()` to collect complete windows.
	 */
	return fft(Class("wrap::fft_analyser"),
		"FFTAnalyserState", "Send complete spectra to the child and leave the host audio unchanged.")
		.withMethod(forwardSource());
}
}

namespace Synthesiser
{
inline auto create()
{
	/** @class wrap::fft_synthesiser
	 *  Generate audio from spectra rather than transforming the input. Fill the cleared spectral planes in the
	 *  child's `process()` callback.
	 */
	return fft(Class("wrap::fft_synthesiser"),
		"FFTSynthesiserState", "Replace the block with audio reconstructed from child-generated spectra.")
		.withMethod(outputHop());
}
}

namespace Player
{
inline auto create()
{
	/** @class wrap::fft_player
	 *  Play a RAM audio file or sample map through a spectral processor. Bind slot zero via `setExternalData()` and
	 *  forward note-ons to select map zones.
	 */
	auto owner = fft(Class("wrap::fft_player"),
		"FFTPlayerState", "Replace the block with audio reconstructed from the selected sample's spectra.")
		.withMethod(outputHop())
		.withMethod(control("setPosition", "Seek in playback mode or move the next analysis centre in manual mode.",
			"Normalised position from 0 (start) to 1 (end)."))
		.withMethod(control("setInputHopSize", "Control how far the analysis window moves per playback frame.",
			"Factor from -4 to 4. Use 1 for normal speed, 0 to freeze or a negative value to move backwards."))
		.withMethod(control("setLoopEnabled", "Loop the sample range or the whole file if no range is set.",
			"Values of 0.5 or greater enable looping from the next block."));
	for (auto type : { "double", "int" })
		owner = std::move(owner).withMethod(control("setPositionMode", "Switch transport at the next block boundary.",
			"`PositionMode::Playback` advances automatically; `PositionMode::Manual` reads the position each frame.", type));
	return std::move(owner)
		/** @method wrap::fft_player.getCurrentSample
		 *  Inspect this voice's selection. Set `roundRobin` before a note-on to choose a one-based sample group.
		 *  @returns Borrowed selection. Check `isEmpty()` before reading it.
		 *  @warning Hold the provider's read lock while reading audio. A note-on, reset or source change can
		 *  replace the selection.
		 */
		.withMethod(Method("getCurrentSample")
			.withReturnType("FFTCurrentSample&", ""))
		/** @method wrap::fft_player.getPosition
		 *  Read the playback cursor or requested manual centre.
		 *  @returns Normalised position including pending seeks, or zero without a sample.
		 */
		.withMethod(Method("getPosition")
			.withReturnType("double", ""))
		/** @method wrap::fft_player.setExternalData
		 *  Bind the source or refresh it after storage changes.
		 *  @param data: RAM audio file or sample map.
		 *  @param index: Use slot zero for the playback source.
		 */
		.withMethod(Method("setExternalData")
			.withArgument("const ExternalData&", "data", "")
			.withArgument("int", "index", ""))
		.withMethod(event("Select the matching sample on a note-on and restart playback."));
}
}

namespace CurrentSample
{
inline auto create()
{
	/** @class FFTCurrentSample
	 *  Read the `StereoSample` selected by `wrap::fft_player::getCurrentSample()`, including its own source rate.
	 *  Check `isEmpty()` after sample changes.
	 *  @member sampleRate: Selected zone's rate in Hz. Zero denotes host-rate data.
	 */
	return Class("FFTCurrentSample").withInclude("wrap")
		.withMember("double", "sampleRate", "");
}
}
} // namespace snex::docs::wrappers

namespace snex::docs
{
void addWrapperDocs(hise::ValidatedJSON::MetadataItem& root)
{
	root.children.add(wrappers::CurrentSample::create().toMetadata());
	root.children.add(wrappers::FFT::create().toMetadata());
	root.children.add(wrappers::Analyser::create().toMetadata());
	root.children.add(wrappers::Synthesiser::create().toMetadata());
	root.children.add(wrappers::Player::create().toMetadata());
	root.children.add(wrappers::Init::create().toMetadata());
	root.children.add(wrappers::Data::create().toMetadata());
	root.children.add(wrappers::Event::create().toMetadata());
	root.children.add(wrappers::Fix::create().toMetadata());
	root.children.add(wrappers::FixBlock::create().toMetadata());
	root.children.add(wrappers::Frame::create().toMetadata());
	root.children.add(wrappers::Mod::create().toMetadata());
	root.children.add(wrappers::Node::create().toMetadata());
	root.children.add(wrappers::Midi::create().toMetadata());
}
} // namespace snex::docs
