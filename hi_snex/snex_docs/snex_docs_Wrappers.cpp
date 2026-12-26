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
	return node(Class("wrap::init")
		.withDescription("Apply custom settings when the node is constructed. Give the initialiser a constructor "
			"that accepts the child by reference so it can configure that instance.")
		.withTypeTemplateParameter("ObjectClass", "Node to initialise before processing.")
		.withTypeTemplateParameter("InitialiserClass", "Type constructed with an `ObjectClass&`.")
		.withMember("InitialiserClass", "initialiser", "Initialiser stored alongside the node."), true);
}
}

namespace Data
{
inline auto create()
{
	return node(Class("wrap::data")
		.withDescription("Route external resources through a handler rather than binding them directly on the node. "
			"Forward the host's `setExternalData()` callback to this wrapper.")
		.withTypeTemplateParameter("ObjectClass", "Node whose resources the handler configures.")
		.withTypeTemplateParameter("DataHandler", "Handler with `NumAudioFiles`, `NumTables` and `NumSliderPacks` "
			"and a `setExternalData` callback taking the node, descriptor and slot.")
		.withMember("DataHandler", "initialiser", "Handler that maps resource slots to the node."), true)
		.withMethod(Method("setExternalData")
			.withDescription("Ask the handler to bind this resource to the exposed child.")
			.withArgument("const ExternalData&", "data", "Host resource descriptor.")
			.withArgument("int", "index", "Resource slot.", 0));
}
}

namespace Event
{
inline auto create()
{
	return node(Class("wrap::event")
		.withDescription("Deliver events at their sample offsets instead of once per block. Pass the original block "
			"to `process()` and let the wrapper dispatch its events.")
		.withTypeTemplateParameter("ObjectClass", "Node with `process()` and `handleHiseEvent()` callbacks."), false,
		"Split the block at non-ignored events and call `handleHiseEvent()` between the audio slices.");
}
}

namespace Fix
{
inline auto create()
{
	return node(Class("wrap::fix")
		.withDescription("Select a fixed channel count for a processor with several channel layouts. "
			"Supply blocks and frames matching the selected layout.")
		.withIntTemplateParameter("NumChannels", "Registered channel count matching any fixed layout on the child.")
		.withTypeTemplateParameter("ObjectClass", "Node supporting the selected channel count."), false);
}
}

namespace FixBlock
{
inline auto create()
{
	return node(Class("wrap::fix_block")
		.withDescription("Limit the size of blocks reaching a node. The wrapper adjusts the child's preparation "
			"settings but does not pad short blocks.")
		.withExample(R"cpp(
			#include <wrap>
			#include <core>
			wrap::fix_block<64, core::gain<1>> gain;

			void prepare(PrepareSpecs specs) { gain.prepare(specs); }
			void process(ProcessData<2>& data) { gain.process(data); }
		)cpp")
		.withIntTemplateParameter("BlockSize", "Positive maximum number of samples per child call.")
		.withTypeTemplateParameter("ObjectClass", "Node that accepts blocks up to `BlockSize` samples."), false,
		"Split the block into chunks with their events. The last chunk may be shorter than `BlockSize`.")
		.withMethod(forwardSource());
}
}

namespace Frame
{
inline auto create()
{
	return node(Class("wrap::frame")
		.withDescription("Run a frame processor on blocks without writing a block loop in the child. "
			"Implement `processFrame()` for the selected channel count.")
		.withIntTemplateParameter("NumChannels", "Frame width matching any fixed channel count on the child.")
		.withTypeTemplateParameter("ObjectClass", "Node that processes one sample across channels."), false,
		"Visit each frame in order and pass its writable samples to the child's `processFrame()`.");
}
}

namespace Mod
{
inline auto create()
{
	return node(Class("wrap::mod")
		.withDescription("Send modulation changes to a parameter after each processing call. "
			"Connect the target through `getParameter()` before processing.")
		.withTypeTemplateParameter("ParameterClass", "SNEX parameter type that receives changes via `call()`.")
		.withTypeTemplateParameter("ObjectClass", "Modulation source implementing `int handleModulation(double&)`.")
		.withMember("ParameterClass", "p", "Parameter connection used for modulation updates."), true,
		"Process the block, then check for a modulation update.",
		"Process one frame, then check for a modulation update.")
		.withMethod(Method("checkModValue")
			.withDescription("Poll `handleModulation()` and call the parameter only if it reports a change."))
		.withMethod(Method("getParameter").withDescription("Access the modulation target for connection.")
			.withReturnType("ParameterClass&", "Reference to the wrapper's parameter connection."));
}
}

namespace Node
{
inline auto create()
{
	return node(Class("wrap::node")
		.withDescription("Expose a processor as a node using its nested `metadata` declaration. "
			"Use the declared channel count when passing blocks or frames.")
		.withTypeTemplateParameter("ObjectClass", "Processor with `NodeId` and `NumChannels` in `metadata`."), true)
		.withMethod(externalData("Forward a host resource to the child's `setExternalData()` callback."));
}
}

namespace Midi
{
inline auto create()
{
	return node(Class("core::midi")
		.withDescription("Turn incoming events into modulation without changing the audio. "
			"Include `<core>` for the namespace as well as `<wrap>` for the template. "
			"Forward events to `handleHiseEvent()` and poll `handleModulation()` for changes.")
		.withTypeTemplateParameter("ObjectClass", "Converter with `prepare()` and `getMidiValue(e, value)` "
			"that writes a double and reports whether it supplied a value.")
		.withMember("ModValue", "v", "Pending modulation value from the converter."), true,
		"Leave the block unchanged; supply events separately.", "Leave the frame unchanged.", true)
		.withMethod(Method("handleModulation").withDescription("Consume the pending modulation change, if any.")
			.withReturnType("int", "Nonzero if a change was consumed.")
			.withArgument("double&", "value", "Receives the new value only when a change is pending."));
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
	return fft(Class("wrap::fft")
		.withDescription("Modify incoming audio in the frequency domain and reconstruct it in place. "
			"Prepare the wrapper with host settings and edit the spectrum in the child's block callback.")
		.withExample(R"cpp(
			#include <wrap>
			struct Spectrum
			{
				void process(ProcessDataDyn& spectrum) {}
			};
			using Effect = wrap::fft<Spectrum>;
			Effect effect;

			void prepare(PrepareSpecs specs)
			{
				effect.setFFTSize(Effect::FFTSize::S1024);
				effect.prepare(specs);
			}
			void process(ProcessData<2>& audio) { effect.process(audio); }
		)cpp"), "FFTState", "Transform the input, process each spectrum and replace the block with delayed audio.");
}
}

namespace Analyser
{
inline auto create()
{
	return fft(Class("wrap::fft_analyser")
		.withDescription("Inspect spectra without changing or delaying the input. "
			"Prepare with host settings, then pass each block to `process()` to collect complete windows."),
		"FFTAnalyserState", "Send complete spectra to the child and leave the host audio unchanged.")
		.withMethod(forwardSource());
}
}

namespace Synthesiser
{
inline auto create()
{
	return fft(Class("wrap::fft_synthesiser")
		.withDescription("Generate audio from spectra rather than transforming the input. "
			"Fill the cleared spectral planes in the child's `process()` callback."),
		"FFTSynthesiserState", "Replace the block with audio reconstructed from child-generated spectra.")
		.withMethod(outputHop());
}
}

namespace Player
{
inline auto create()
{
	auto owner = fft(Class("wrap::fft_player")
		.withDescription("Play a RAM audio file or sample map through a spectral processor. "
			"Bind slot zero via `setExternalData()` and forward note-ons to select map zones."),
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
		.withMethod(Method("getCurrentSample").withDescription("Inspect this voice's selection. Set `roundRobin` "
			"before a note-on to choose a one-based sample group.")
			.withReturnType("FFTCurrentSample&", "Borrowed selection. Check `isEmpty()` before reading it.")
			.withWarning("Hold the provider's read lock while reading audio. A note-on, reset or source change "
				"can replace the selection."))
		.withMethod(Method("getPosition").withDescription("Read the playback cursor or requested manual centre.")
			.withReturnType("double", "Normalised position including pending seeks, or zero without a sample."))
		.withMethod(Method("setExternalData").withDescription("Bind the source or refresh it after storage changes.")
			.withArgument("const ExternalData&", "data", "RAM audio file or sample map.")
			.withArgument("int", "index", "Use slot zero for the playback source."))
		.withMethod(event("Select the matching sample on a note-on and restart playback."));
}
}

namespace CurrentSample
{
inline auto create()
{
	return Class("FFTCurrentSample").withInclude("wrap")
		.withDescription("Read the `StereoSample` selected by `wrap::fft_player::getCurrentSample()`, "
			"including its own source rate. Check `isEmpty()` after sample changes.")
		.withMember("double", "sampleRate", "Selected zone's rate in Hz. Zero denotes host-rate data.");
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
