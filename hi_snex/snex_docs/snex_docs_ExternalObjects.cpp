namespace snex::docs::PrepareSpecs
{
inline auto create()
{
	return Class("PrepareSpecs")
		.withDescription("The host passes `PrepareSpecs` to `prepare()` so you can size buffers and calculate "
			"coefficients before processing starts. Use `blockSize` for capacity, but use the current block's "
			"`getNumSamples()` to decide how many samples to process.")
		.withMember("double", "sampleRate", "Processing rate in Hz for this node. Use this rate for filters and "
			"ramps even when oversampling makes it different from the host rate.")
		.withMember("int", "blockSize", "Maximum number of samples per channel. Allocate scratch buffers for "
			"this many samples in `prepare()`. Blocks can be shorter, so use `getNumSamples()` for loop bounds.")
		.withMember("int", "numChannels", "Number of audio channels processed by this node. "
			"Use it to size per-channel state such as filter histories.");
}
} // namespace snex::docs::PrepareSpecs

namespace snex::docs::FFTInfo
{
inline auto getBinFrequency()
{
	return Method("getBinFrequency")
		.withDescription("Convert a bin index to its centre frequency. Bin 0 is DC.")
		.withReturnType("double", "Frequency in Hz, or 0 if the FFT size is not positive.")
		.withArgument("int", "bin", "Zero-based bin index. The last bin is `numBins - 1`.");
}

inline auto getBinIndex()
{
	return Method("getBinIndex")
		.withDescription("Locate a frequency between spectral bins. The result is neither rounded nor clamped.")
		.withReturnType("double", "Fractional bin position, or 0 if the sample rate is not positive.")
		.withArgument("double", "frequency", "Frequency in Hz.")
		.withHint("Check the range before indexing a plane. At Nyquist there is no next bin to interpolate with.");
}

inline auto getFrequencyResolution()
{
	return Method("getFrequencyResolution")
		.withDescription("Find the frequency spacing between adjacent bins.")
		.withReturnType("double", "`sampleRate / fftSize` in Hz, or 0 if the FFT size is not positive.");
}

inline auto getExpectedPhaseAdvance()
{
	return Method("getExpectedPhaseAdvance")
		.withDescription("Predict the phase rotation of a sinusoid at the bin centre using the actual "
			"`inputDelta`, not the nominal `hopSize`.")
		.withReturnType("double", "Unwrapped phase advance in radians. A backwards input step reverses the sign.")
		.withArgument("int", "bin", "Zero-based analysis bin.")
		.withHint("Subtract this advance from the measured phase difference before wrapping the residual.");
}

inline auto getInputTime()
{
	return Method("getInputTime")
		.withDescription("Convert the start of the analysis window to time.")
		.withReturnType("double", "Signed input position in seconds, or 0 if the sample rate is not positive.");
}

inline auto getOutputTime()
{
	return Method("getOutputTime")
		.withDescription("Convert the start of the synthesis window to time, before latency compensation.")
		.withReturnType("double", "Signed output position in seconds, or 0 if the sample rate is not positive.");
}

inline auto create()
{
	return Class("FFTInfo")
		.withDescription("The FFT wrapper passes the current frame layout and timing to `setFFTInfo()`. "
			"Use `numBins` for spectral loops and the actual window displacements for phase calculations.")
		.withMember("int", "fftSize", "Number of time-domain samples per transform.")
		.withMember("int", "numBins", "Bins per plane, including DC at 0 and Nyquist at `numBins - 1`.")
		.withMember("int", "hopSize", "Nominal spacing in samples for the configured overlap.")
		.withMember("int", "frameIndex", "Zero-based frame number since the last reset.")
		.withMember("double", "sampleRate", "Audio sample rate in Hz, not the spectral frame rate.")
		.withMember("double", "inputPosition", "Start of the analysis window in samples.")
		.withMember("double", "outputPosition", "Start of the synthesis window in samples before latency compensation.")
		.withMember("double", "inputDelta", "Signed sample displacement since the previous analysis window.")
		.withMember("double", "outputDelta", "Signed sample displacement since the previous synthesis window.")
		.withExample(R"cpp(
			// Cache the bin nearest 1 kHz, or -1 if it lies outside the spectrum.
			int targetBin = -1;

			void setFFTInfo(const FFTInfo& frame)
			{
				targetBin = -1;
				if (frame.sampleRate >= 2000.0 && frame.numBins > 0)
					targetBin = (int)(frame.getBinIndex(1000.0) + 0.5);
			})cpp")
		.withMethod(getBinFrequency())
		.withMethod(getBinIndex())
		.withMethod(getFrequencyResolution())
		.withMethod(getExpectedPhaseAdvance())
		.withMethod(getInputTime())
		.withMethod(getOutputTime());
}
} // namespace snex::docs::FFTInfo

namespace snex::docs::SampleData
{
inline auto getPitchFactor()
{
	return Method("getPitchFactor")
		.withDescription("Convert the difference between `noteNumber` and `rootNote` to a playback speed ratio.")
		.withReturnType("double", "1 at the root note, 2 an octave above and 0.5 an octave below.")
		.withHint("This ratio does not compensate for differences between source and processing sample rates.");
}

inline auto isEmpty()
{
	return Method("isEmpty")
		.withDescription("Check the view before reading a sample or calculating playback speed.")
		.withReturnType("int", "1 if the first channel has no samples, otherwise 0.");
}

inline auto setLoopRange()
{
	return Method("setLoopRange")
		.withDescription("Copy this sample's loop boundaries to a looped index. Call it again after changing samples.")
		.withArgument("auto&", "index", "The index to configure. This does not change the sample's loop points.");
}

inline auto fromHiseEvent()
{
	return Method("fromHiseEvent")
		.withDescription("Clear the current view and copy the transposed note number and velocity from an event. "
			"This does not look up audio. The `ExternalData` sample getters already perform this step.")
		.withArgument("const HiseEvent&", "event", "Event supplying the new selection criteria.");
}

inline auto clear()
{
	return Method("clear")
		.withDescription("Release the channel views and reset the loop range and root note without deleting audio. "
			"The note number, velocity and round-robin selection are preserved.");
}

inline auto common(const juce::String& name, const juce::String& channels)
{
	return Class(name)
		.withWarning("The channels borrow the resource's audio. Hold a `DataReadLock` while reading them "
			"and repeat the lookup after the resource changes.")
		.withMember("double", "rootNote", "MIDI note for untransposed playback. A cleared sample has a root of -1.")
		.withMember("double", "noteNumber", "MIDI note including event transposition.")
		.withMember("span<int, 2, 8>", "loopRange", "Loop start and exclusive end in samples.")
		.withMember("int", "velocity", "MIDI velocity used to select the sample layer.")
		.withMember("int", "roundRobin", "Set the requested group before the lookup. Defaults to 1.")
		.withMember(channels, "data", "Borrowed audio indexed as `data[channel][position]`.")
		.withMethod(getPitchFactor())
		.withMethod(isEmpty())
		.withMethod(setLoopRange())
		.withMethod(fromHiseEvent())
		.withMethod(clear());
}
} // namespace snex::docs::SampleData

namespace snex::docs::MonoSample
{
inline auto create()
{
	return SampleData::common("MonoSample", "span<block, 1>")
		.withDescription("Use `ExternalData::getMonoSample()` to select audio for a note. "
			"`data[0]` refers to the first source channel, not a stereo mixdown.")
		.withExample(R"cpp(
			// Select a round-robin group and read its pitch without accessing the audio buffers.
			double pitchForGroup(ExternalData& audio, const HiseEvent& event, int group)
			{
				MonoSample sample;
				sample.roundRobin = group;
				if (!audio.getMonoSample(sample, event))
					return 0.0;
				return sample.getPitchFactor();
			})cpp");
}
} // namespace snex::docs::MonoSample

namespace snex::docs::StereoSample
{
inline auto create()
{
	return SampleData::common("StereoSample", "span<block, 2>")
		.withDescription("Use `ExternalData::getStereoSample()` to select audio for a note. "
			"Read both channels at one position with `sample[position]`. For a mono file both channels "
			"refer to the same samples.")
		.withExample(R"cpp(
			// Call while holding the source's read lock.
			float readMid(StereoSample& sample, int position)
			{
				if (position < 0 || position >= sample.data[0].size())
					return 0.0f;

				auto frame = sample[position];
				return 0.5f * (frame[0] + frame[1]);
			})cpp");
}
} // namespace snex::docs::StereoSample

namespace snex::docs::ExternalData
{
inline auto referBlockTo()
{
	return Method("referBlockTo")
		.withDescription("Point a block at a table, slider pack or one channel of a single audio file or display "
			"buffer without copying. An empty resource clears the view.")
		.withArgument("dyn<float>&", "destination", "Block to redirect. Check its size before indexing it.")
		.withArgument("int", "channelIndex", "Zero-based channel. Use 0 for a table or slider pack.")
		.withWarning("Keep the read lock for the entire lifetime of the view. For XYZ data, "
			"use `getMonoSample()` or `getStereoSample()` instead.");
}

inline auto setDisplayedValue()
{
	return Method("setDisplayedValue")
		.withDescription("Send a display update to the resource's UI without changing the audio or playback position.")
		.withArgument("double", "value", "Display index interpreted by the resource, for example a playhead position.");
}

inline auto isXYZ()
{
	return Method("isXYZ")
		.withDescription("Distinguish a mapped collection of samples from a single audio file.")
		.withReturnType("int", "1 for XYZ data, 0 for other resources.");
}

inline auto sampleLookup(const juce::String& name, const juce::String& type)
{
	return Method(name)
		.withDescription("Select audio by transposed note, velocity and round-robin group. For a single file "
			"the requested note becomes the root note, so the pitch factor is 1.")
		.withReturnType("int", "1 on success. A missing match, empty file or busy resource returns 0.")
		.withArgument(type, "sample", "Receives the borrowed channels. Set `sample.roundRobin` before calling.")
		.withArgument("const HiseEvent&", "event", "Note event used for selection.")
		.withWarning("A failed lookup clears the previous view. Check the return value before reading audio.");
}

inline auto create()
{
	return Class("ExternalData")
		.withDescription("The host supplies a resource through `setExternalData()`. Save the descriptor for "
			"the slot you need and replace it whenever the host updates that slot. Copying the descriptor "
			"does not copy the resource.")
		.withWarning("Use a non-blocking `DataReadLock` on the audio thread. Skip the read if the lock fails "
			"and finish using borrowed buffers before the lock goes out of scope.")
		.withMember("int", "dataType", "Kind of host resource attached to this descriptor.")
		.withMember("int", "numSamples", "Elements per channel for a single file, table or buffer. "
			"For XYZ data this counts map entries, not audio samples.")
		.withMember("int", "numChannels", "Resource channels, not output channels. XYZ data describes the first entry.")
		.withMember("const pointer", "data", "Internal storage. Use the block or sample accessors instead.")
		.withMember("const pointer", "obj", "Opaque handle to the backing resource.")
		.withMember("double", "sampleRate", "Source rate in Hz, not the processing rate. For XYZ data this "
			"describes the first entry, not necessarily the selected sample.")
		.withExample(R"cpp(
			ExternalData table;

			void setExternalData(const ExternalData& source, int index)
			{
				if (index == 0)
					table = source;
			}

			float readTable(int position)
			{
				DataReadLock lock(table, 0);
				if (!lock.isLocked())
					return 0.0f;

				block values;
				table.referBlockTo(values, 0);
				if (position < 0 || position >= values.size())
					return 0.0f;
				return values[position];
			})cpp")
		.withMethod(referBlockTo())
		.withMethod(setDisplayedValue())
		.withMethod(isXYZ())
		.withMethod(sampleLookup("getMonoSample", "MonoSample&"))
		.withMethod(sampleLookup("getStereoSample", "StereoSample&"));
}
} // namespace snex::docs::ExternalData

namespace snex::docs::ExternalFunction
{
inline auto ping(const char* type, const char* argument)
{
	return Method("ping")
		.withDescription("Call the selected host function synchronously. An unbound reference or an unregistered "
			"slot does nothing.")
		.withArgument(type, "value", argument)
		.withWarning("On the audio thread, only call a host function known to be realtime-safe.");
}

inline auto create()
{
	return Class("ExternalFunction")
		.withDescription("Bind a reference to a host callback with `init()`, then use `ping()` to send a value. "
			"The host owns the function map and must keep it alive while the reference is in use.")
		.withMethod(Method("init")
			.withDescription("Select a slot in the host's callback table without invoking it.")
			.withArgument("pointer&", "map", "Host-supplied `ExternalFunctionMap` passed by reference.")
			.withArgument("int", "index", "Slot registered by the host."))
		.withMethod(ping("float", "Single-precision value to send."))
		.withMethod(ping("int", "Integer value to send."))
		.withMethod(ping("double", "Double-precision value to send."))
		.withMethod(ping("pointer&", "Reference passed as a pointer. Agree on the data layout with the host."))
		.withExample(R"cpp(
			ExternalFunction notify;

			void bindNotification(ExternalFunctionMap& callbacks, int slot)
			{
				notify.init(callbacks, slot);
			}

			void reportSelection(int selection)
			{
				notify.ping(selection);
			})cpp");
}
} // namespace snex::docs::ExternalFunction
