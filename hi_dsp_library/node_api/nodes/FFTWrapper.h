#pragma once

namespace snex { namespace Types
{
/** Describes the spectral frame about to be passed to a wrapped processor.

	Positions are window origins at the processing sample rate, not host callback offsets. The first
	few windows may start before sample zero so that their overlapping contributions
	are present from the start. Both deltas are zero for the first frame after reset.
	Synthesis has no input timeline, so its input position and delta stay at zero.

	@see scriptnode::wrap::fft
*/
struct alignas(16) FFTInfo
{
	int fftSize = 0;             /**< Number of time-domain samples per transform. */
	int numBins = 0;             /**< Number of bins per plane, including DC and Nyquist. */
	int hopSize = 0;             /**< Nominal hop in samples for the configured overlap. */
	int frameIndex = 0;          /**< Zero-based frame number since reset. */
	double sampleRate = 0.0;     /**< Audio sample rate in Hz, not the spectral frame rate. */
	double inputPosition = 0.0;  /**< Start of the analysis window. */
	double outputPosition = 0.0; /**< Start of the synthesis window, before latency compensation. */
	double inputDelta = 0.0;     /**< Displacement from the previous analysis window. */
	double outputDelta = 0.0;    /**< Displacement from the previous synthesis window. */

	/** Returns the centre frequency of a bin in Hz. */
	double getBinFrequency(int bin) const noexcept
	{
		return bin * getFrequencyResolution();
	}

	/** Returns a fractional bin index without rounding or clamping. */
	double getBinIndex(double frequency) const noexcept
	{
		return sampleRate > 0.0 ? frequency * fftSize / sampleRate : 0.0;
	}

	/** Returns the spacing between adjacent bins in Hz. */
	double getFrequencyResolution() const noexcept
	{
		return fftSize > 0 ? sampleRate / fftSize : 0.0;
	}

	/** Returns the unwrapped phase advance in radians at the bin centre over the actual analysis hop. */
	double getExpectedPhaseAdvance(int bin) const noexcept
	{
		return fftSize > 0 ? juce::MathConstants<double>::twoPi * bin * inputDelta / fftSize : 0.0;
	}

	/** Returns the signed analysis window origin in seconds. */
	double getInputTime() const noexcept
	{
		return sampleRate > 0.0 ? inputPosition / sampleRate : 0.0;
	}

	/** Returns the signed synthesis window origin in seconds, before latency compensation. */
	double getOutputTime() const noexcept
	{
		return sampleRate > 0.0 ? outputPosition / sampleRate : 0.0;
	}
};

static_assert(sizeof(FFTInfo) == 64, "Check the FFTInfo layout before changing its SNEX binding");
}}

namespace scriptnode { namespace wrap { namespace fft_detail
{
/** Adapts JUCE's real FFT to a split-complex spectrum for each audio channel.

	For a transform of size N, each plane contains N / 2 + 1 bins in ascending
	frequency order. DC and Nyquist occupy separate real bins. Their imaginary
	parts are zero on analysis and ignored on synthesis.

	All channels share a single time-domain workspace. Fill it before each forward
	transform and consume the result of each inverse transform before starting the
	next one. The spectral planes remain available for all channels at once.

	@see juce::dsp::FFT, Processor
*/
class RealFFT
{
public:
	/** Creates the plan and buffers for 2^order samples. Set forceFallback to
		compare JUCE's portable implementation with the default backend.
	*/
	void prepare(int order, int numChannels, bool forceFallback = false);

	/** Returns the shared workspace. Only the first N samples contain audio. */
	float* time() noexcept { return scratch.getData(); }

	/** Returns the real coefficients for audio channel c. */
	float* real(int c) noexcept { return planes[2 * c]; }

	/** Returns the imaginary coefficients for audio channel c. */
	float* imag(int c) noexcept { return planes[2 * c + 1]; }

	/** Returns the number of usable coefficients per plane, excluding alignment padding. */
	int getNumBins() const noexcept { return size / 2 + 1; }

	/** Returns a non-owning view of all real/imaginary pairs. Re-preparing invalidates the view. */
	snex::Types::ProcessDataDyn spectrum() noexcept { return { planes, getNumBins(), channels * 2 }; }

	/** Transform time() into the unscaled positive half-spectrum of channel c. */
	void forward(int c) noexcept;
	/** Transform channel c into time(), including the backend's 1/N scaling. */
	void inverse(int c) noexcept;

private:
	int size = 0;
	int channels = 0;
	std::unique_ptr<juce::dsp::FFT> plan;
	juce::HeapBlock<float> scratch, storage;
	juce::HeapBlock<float*> planes;
};

/** Holds the configuration, windows and audio history for one short-time Fourier transform.

	This is the non-templated part of wrap::fft. It divides host blocks at window
	boundaries and accumulates the overlapping inverse transforms. The wrapper calls
	the spectral processor between beginFrame() and endFrame().

	The default is a 2048-point Hann window with 75% overlap, normalised amplitudes
	and the effect wrapper uses Inplace processing. After prepare(), structural
	changes synchronously rebuild the transform and prepare the child again.
	Invalid size, window and format indices retain the previous value. Each explicit
	prepare reports them until a valid index is supplied for that setting.
	Only change size, window, overlap or format from a non-audio control thread.
	These are not modulation targets. Each playing voice needs its own instance.

	@see wrap::fft, snex::Types::FFTInfo
*/
class Processor
{
public:
	/** Uses the same window identifiers as HiseScript's FFT object. */
	using WindowType = hise::FFTHelpers::WindowType;

	/** Selects the source of each spectrum and the destination of the processed data. */
	enum class ProcessingMode
	{
		Inplace,      /**< Transform the input and replace it with the reconstructed signal. */
		ExternalData, /**< Read a RAM-resident audio file or the XYZ sample selected by the last note-on. */
		Analysis,     /**< Analyse the input without changing or delaying the host audio. */
		Synthesis     /**< Supply cleared spectra to the processor and render its output instead of the input. */
	};

	/** The FFTSize parameter uses these zero-based indices, not sample counts or orders. */
	enum class FFTSize { S32, S64, S128, S256, S512, S1024, S2048, S4096, S8192, S16384 };

	/** Selects the transform length. The default is S2048. */
	void setFFTSize(FFTSize size) { setFFTSize(static_cast<double>(size)); }

	/** Accepts an FFTSize index from a parameter callback. */
	void setFFTSize(double index);

	/** Selects a WindowType by its numeric ID, e.g. 3 for Hann. */
	void setWindowType(double type);

	/** Sets the fraction of a window shared by consecutive frames, clamped to [0, 0.99].

		For example, 0.75 advances by a quarter of the window length per frame.
		Modes that reconstruct audio require non-zero window coverage at every
		sample. Analysis alone can use a Hann window with no overlap.
	*/
	void setOverlap(double value);

	/** Bit 0 selects polar coordinates, bit 1 selects amplitude normalisation. */
	enum class DataFormat { Complex, MagPhase, NormalisedComplex, NormalisedMagPhase };

	/** Selects the spectral representation. The default is NormalisedMagPhase.

		With normalisation enabled, a bin-centred sinusoid of unit peak amplitude
		has a magnitude of approximately one, independent of the window gain. DC
		and Nyquist use single-sided endpoint scaling. This does not clip the bins
		or change the gain of an unmodified Inplace signal.
	*/
	void setDataFormat(DataFormat format) { setDataFormat(static_cast<double>(format)); }

	/** Accepts an integer DataFormat index from a parameter callback. */
	void setDataFormat(double index);

	/** Returns the requested transform length in samples, not the parameter index. */
	int getFFTSize() const { return 1 << order; }

	/** Returns the requested frame spacing, rounded to the nearest sample and at least one. */
	int getHopSize() const { return juce::jmax(1, juce::roundToInt(getFFTSize() * (1.0 - overlap))); }

	/** Returns the prepared audio latency in samples: one FFT length for Inplace, zero otherwise. */
	int getLatency() const { return latency.load(); }

protected:
	explicit Processor(ProcessingMode m) : mode(m) {}
	virtual ~Processor() = default;
	virtual void prepareChild(PrepareSpecs ps) = 0;
	virtual void resetChild() = 0;
	static constexpr int firstOrder = 5;
	static constexpr FFTSize defaultSize = FFTSize::S2048;
	void rebuild(PrepareSpecs ps, bool reconfiguring);
	hise::SimpleReadWriteLock configurationLock;
	virtual void resetEngine(bool reconfiguring = false);
	int transfer(float** data, int offset, int count);
	bool needsHostInput() const noexcept
	{
		return mode == ProcessingMode::Inplace || mode == ProcessingMode::Analysis;
	}
	void beginFrame();
	void scheduleOutputFrame();
	void setOutputFactor(double factor)
	{
		if (std::isfinite(factor))
			outputFactor.store(juce::jlimit(0.25, 4.0, factor));
	}
	void analyseInputRing(int start);
	void analyseChannel(int channel);
	void endFrame();

	RealFFT transform;
	FFTInfo info;
	int channels = 0;
	int remaining = 0;
	// Keep each constant-rate segment tied to its origin, including after rate edits.
	struct HopClock
	{
		double advance(double newStep) noexcept
		{
			if (newStep != step)
			{
				anchor = next;
				step = newStep;
				count = 0;
			}
			const double current = next;
			next = anchor + ++count * step;
			return current;
		}

		double anchor = 0.0, next = 0.0, step = 0.0;
		int64_t count = 0;
	};

	int outputHop = 0, primingFrames = 0;
	HopClock outputClock;
	std::atomic<double> outputFactor { 1.0 };
	juce::HeapBlock<float> analysis;
	juce::AudioBuffer<float> input; // Host history or the player's converted source window.

private:
	enum SettingBit { SizeBit = 1, FormatBit = 2, WindowBit = 4 };
	int invalidSettings = 0;
	bool pendingChange = false;
	template <class Value> void changeSetting(Value& setting, Value value, int bit = 0, bool valid = true);

	struct Windows
	{
		juce::HeapBlock<float> analysis, synthesis, weightTable;
		float minimumWeight = 0.0f;
		int maxOutputHop = 0;
	};

	bool prepareWindows(Windows& windows, int n, int hop, bool scale);
	PrepareSpecs originalSpecs;
	std::atomic<int> latency { 0 };
	int order = firstOrder + (int)defaultSize;
	WindowType windowType = WindowType::Hann;
	double overlap = 0.75;
	DataFormat requestedFormat = DataFormat::NormalisedMagPhase;
	const ProcessingMode mode;
	bool normalise = true;
	bool polar = true;
	int head = 0;
	juce::AudioBuffer<float> output;
	juce::HeapBlock<float> synthesis, weightTable, weights;
	float minimumWeight = 0.0f;
	int maxOutputHop = 0;
};

/** Adds a borrowed RAM source and per-voice sample selection to the FFT engine.
	Files with a known, different sample rate are converted to the host rate before
	analysis. The conversion uses the selected zone's rate, never its root pitch.
	A zero rate denotes host-rate data. Ratios outside [1/16, 16] produce silence.
	The public cursor and loop range always refer to the original source.
*/
struct PlayerProcessor : public Processor, public scriptnode::data::base
{
	/** Assigns slot zero under the provider write lock. Refresh the descriptor when storage changes.
		Single files are available immediately; XYZ maps wait for a note-on.
	*/
	void setExternalData(const snex::ExternalData& d, int index) override;

	/** A StereoSample with the rate of the selected zone, which may differ from the map's first zone. */
	struct CurrentSample : snex::StereoSample
	{
		double sampleRate = 0.0;
	};

	/** Returns this voice's current selection. Check isEmpty() before using the pitch or audio.

		Set roundRobin before handleHiseEvent() to select a one-based XYZ group for
		the next note-on. The group defaults to 1 and does not advance automatically.

		The selection changes on reset, note-on or source replacement. The channel blocks
		borrow the provider's memory; hold its read guard while accessing the samples and
		do not retain their pointers across source changes.
	*/
	CurrentSample& getCurrentSample() noexcept { return sample; }

	/** Returns a read-only reference to this voice's current selection. */
	const CurrentSample& getCurrentSample() const noexcept { return sample; }

	/** Playback advances by InputHopSize. Manual samples Position once per FFT frame. */
	enum class PositionMode { Playback, Manual };

	/** Changes transport mode at the next block boundary, restarting overlap once. */
	void setPositionMode(PositionMode mode) { requestedMode.store(mode); }

	/** Accepts the discrete PositionMode parameter index. */
	void setPositionMode(double index)
	{
		setPositionMode(index >= 0.5 ? PositionMode::Manual : PositionMode::Playback);
	}

	/** Returns the requested window centre in Manual mode, or the normalised audible
		cursor including any pending seek in Playback mode.
	*/
	double getPosition() const
	{
		if (!hasSample())
			return 0.0;

		if (requestedMode.load() == PositionMode::Manual)
			return positionControl.load();

		const auto target = pendingPosition.load();
		const auto length = getSampleLength();
		const auto cursor = target >= 0.0 ? std::round(target * length) : mapPosition(position);
		return juce::jlimit(0.0, 1.0, cursor / length);
	}

	/** Sets the analysis hop factor (-4 to 4, default 1), sampled per frame.
		One advances normally, zero freezes the window and negative values move its
		origin backwards. Samples within each window are always read forwards.
	*/
	void setInputHopSize(double factor)
	{
		if (std::isfinite(factor))
			inputFactor.store(juce::jlimit(-4.0, 4.0, factor));
	}

	/** Enables looping over the selected sample's [start, end) range, or the whole
		file if no valid range is set. Off by default. Changes take effect next block.
	*/
	void setLoopEnabled(double enabled) { loopEnabled.store(enabled >= 0.5); }

	/** Sets the normalised analysis centre (0 = start, 1 = end). Playback aligns
		this centre with output time zero on the next render. FFTInfo positions
		remain window origins, half an FFT before the corresponding centres.
		Manual moves the next analysis centre without resetting the child,
		discarding overlap or changing synthesis timing.
	*/
	void setPosition(double value)
	{
		if (!std::isfinite(value))
			return;

		value = juce::jlimit(0.0, 1.0, value);
		positionControl.store(value);
		if (requestedMode.load() == PositionMode::Playback)
			pendingPosition.store(value);
	}

protected:
	explicit PlayerProcessor(ProcessingMode mode);
	void resetEngine(bool reconfiguring = false) override;
	void startNote(const HiseEvent& e);
	bool preparePlayback();
	int transfer(float** data, int offset, int count);
	void beginFrame();

private:
	bool hasSample() const { return !sample.isEmpty(); }
	int getSampleLength() const { return sample.data[0].size(); }
	void selectSample(const HiseEvent& e);
	void resetSelection();
	void clearPlayback();
	double mapPosition(double value) const noexcept;
	void readSampleWindow(int channel);
	void readConvertedWindow(bool invalidate);
	double advancePlayback();
	void convertSample(int slot, double sourcePosition);
	double toSourcePosition(double hostPosition) const noexcept;
	static constexpr int sincRadius = 16, sincResolution = 256;
	const float* sincTable = nullptr;
	double sourceRatio = 1.0, sourceAnchor = 0.0, hostAnchor = 0.0;
	std::atomic<bool> loopEnabled { false };
	juce::Range<int> loop;
	bool wrapBeforeStart = false;
	std::atomic<PositionMode> requestedMode { PositionMode::Playback };
	PositionMode positionMode = PositionMode::Playback;
	std::atomic<double> positionControl { 0.0 }, pendingPosition { -1.0 }, inputFactor { 1.0 };
	HopClock inputClock;
	// Synthesis schedules centres half a window ahead of the audible cursor.
	struct CursorSegment
	{
		double output, input, speed;
	};
	juce::HeapBlock<CursorSegment> cursorQueue;
	int cursorCapacity = 0, cursorRead = 0, cursorWrite = 0;
	CurrentSample sample;
	double position = 0.0;
};

/** Parameter indices shared by native wrappers and SNEX registration, independent of the child. */
template <Processor::ProcessingMode Mode> struct ParameterLayout
{
	enum Parameters : int
	{
		FFTSize, WindowType, Overlap, DataFormat, Position, InputHopSize,
		OutputHopSize = Mode == Processor::ProcessingMode::ExternalData ? 6 : 4, LoopEnabled = 7, PositionMode
	};

	static constexpr int childOffset = Mode == Processor::ProcessingMode::ExternalData ? Parameters::PositionMode + 1
		: Mode == Processor::ProcessingMode::Synthesis ? Parameters::OutputHopSize + 1
		: Parameters::DataFormat + 1;
};
}

/** Runs a scriptnode processor in the frequency domain.

	T receives a ProcessDataDyn containing one pair of channels per audio channel.
	By default data[2*c] holds normalised magnitude and data[2*c + 1] phase in
	radians. In complex formats these planes hold the real and imaginary parts.
	Each has N / 2 + 1 bins, from DC to Nyquist. Modify these buffers in place
	and do not retain them after the callback.

	If T implements setFFTInfo(const FFTInfo&), it is called immediately before
	each spectral process() call. Copy any fields you need during that callback.
	One host block may produce no spectral callbacks or several of them.

	Use getObject() to configure the FFT and getWrappedObject() to access the
	innermost spectral processor, even when T is itself a wrapper.

	@code
	wrap::fft<SpectralGain> node;
	node.getObject().setFFTSize(decltype(node)::FFTSize::S2048);
	node.getWrappedObject().setGain(0.5);
	node.prepare(specs);
	@endcode

	@see fft_detail::Processor, snex::Types::FFTInfo
*/
template <class T, class Engine, fft_detail::Processor::ProcessingMode Mode> struct fft_base : public Engine,
	public ForwardAnalysisSource<fft_base<T, Engine, Mode>, Mode == fft_detail::Processor::ProcessingMode::Analysis
	                            && prototypes::check::setExternalData<T>::value>
{
	using ProcessingMode = fft_detail::Processor::ProcessingMode;
	fft_base() : Engine(Mode) {}

	SN_DEFAULT_INIT(T);
	SN_DEFAULT_MOD(T);
	SN_SELF_AWARE_WRAPPER(fft_base, T);

	static constexpr bool hasOutputHop = Mode == ProcessingMode::ExternalData || Mode == ProcessingMode::Synthesis;
	using Parameters = typename fft_detail::ParameterLayout<Mode>::Parameters;
	static constexpr int childOffset = fft_detail::ParameterLayout<Mode>::childOffset;

	/** Sets the synthesis hop factor (0.25 to 4, default 1) on players and synthesisers.
		The effective step is bounded by one sample and the window's usable coverage.
		FFTInfo::hopSize remains nominal; use outputDelta for the actual displacement.
	*/
	template <ProcessingMode M = Mode, std::enable_if_t<M == Mode && hasOutputHop, int> = 0>
	void setOutputHopSize(double factor)
	{
		this->setOutputFactor(factor);
	}

	/** FFTSize values are indices, not sample counts. */
	template <Parameters P> void setParameter(typename Engine::FFTSize size)
	{
		static_assert(P == Parameters::FFTSize, "FFTSize values require the FFTSize parameter");
		this->setFFTSize(size);
	}

	template <Parameters P, class E = Engine> void setParameter(typename E::PositionMode mode)
	{
		static_assert(Mode == ProcessingMode::ExternalData && P == Parameters::PositionMode,
		              "PositionMode values require the player's PositionMode parameter");
		this->setPositionMode(mode);
	}

	/** Compiled connections use the same indices as the dynamic parameter list. */
	template <int P> void setParameter(double value)
	{
		if constexpr (P == Parameters::FFTSize) this->setFFTSize(value);
		else if constexpr (P == Parameters::WindowType) this->setWindowType(value);
		else if constexpr (P == Parameters::Overlap) this->setOverlap(value);
		else if constexpr (P == Parameters::DataFormat) this->setDataFormat(value);
		else if constexpr (Mode == ProcessingMode::ExternalData && P == Parameters::Position)
			this->setPosition(value);
		else if constexpr (hasOutputHop && P == Parameters::OutputHopSize)
			setOutputHopSize(value);
		else if constexpr (Mode == ProcessingMode::ExternalData && P == Parameters::InputHopSize)
			this->setInputHopSize(value);
		else if constexpr (Mode == ProcessingMode::ExternalData && P == Parameters::LoopEnabled)
			this->setLoopEnabled(value);
		else if constexpr (P < childOffset) this->setPositionMode(value);
		else
		{
			using Target = typename T::ObjectType;
			Target::template setParameterStatic<P - childOffset>(&obj.getObject(), value);
		}
	}

	SN_FORWARD_PARAMETER_TO_MEMBER(fft_base);

	/** Registers wrapper controls first, followed by the child's own parameters.
		The child callbacks retain their original target and local index.
	*/
	void createParameters(ParameterDataList& list)
	{
		parameter::data size("FFTSize");
		size.setParameterCallbackWithIndex<fft_base, Parameters::FFTSize>(this);
		juce::StringArray names;
		for (int i = 0; i <= (int)Engine::FFTSize::S16384; ++i)
			names.add(juce::String(1 << (Engine::firstOrder + i)));
		size.setParameterValueNames(names);
		size.setDefaultValue((int)Engine::defaultSize);
		list.add(size);

		parameter::data window("WindowType");
		window.setParameterCallbackWithIndex<fft_base, Parameters::WindowType>(this);
		names.clear();
		for (auto type : hise::FFTHelpers::getAvailableWindowTypes())
			names.add(hise::FFTHelpers::getWindowType(type));
		window.setParameterValueNames(names);
		window.setDefaultValue((int)Engine::WindowType::Hann);
		list.add(window);

		parameter::data overlapParam("Overlap", { 0.0, 0.99 });
		overlapParam.setParameterCallbackWithIndex<fft_base, Parameters::Overlap>(this);
		overlapParam.setDefaultValue(0.75);
		list.add(overlapParam);

		parameter::data format("DataFormat");
		format.setParameterCallbackWithIndex<fft_base, Parameters::DataFormat>(this);
		format.setParameterValueNames({ "Complex", "MagPhase", "NormalisedComplex", "NormalisedMagPhase" });
		format.setDefaultValue((int)Engine::DataFormat::NormalisedMagPhase);
		list.add(format);

		if constexpr (Mode == ProcessingMode::ExternalData)
		{
			parameter::data pos("Position", { 0.0, 1.0 });
			pos.setParameterCallbackWithIndex<fft_base, Parameters::Position>(this);
			list.add(pos);

			parameter::data inputHop("InputHopSize", { -4.0, 4.0 });
			inputHop.setParameterCallbackWithIndex<fft_base, Parameters::InputHopSize>(this);
			inputHop.setDefaultValue(1.0);
			list.add(inputHop);
		}

		if constexpr (hasOutputHop)
		{
			parameter::data outputHop("OutputHopSize", { 0.25, 4.0 });
			outputHop.setParameterCallbackWithIndex<fft_base, Parameters::OutputHopSize>(this);
			outputHop.setDefaultValue(1.0);
			list.add(outputHop);
		}

		if constexpr (Mode == ProcessingMode::ExternalData)
		{
			parameter::data enabled("LoopEnabled");
			enabled.setParameterCallbackWithIndex<fft_base, Parameters::LoopEnabled>(this);
			enabled.setParameterValueNames({ "Off", "On" });
			enabled.setDefaultValue(0);
			list.add(enabled);

			parameter::data positionModeParam("PositionMode");
			positionModeParam.setParameterCallbackWithIndex<fft_base, Parameters::PositionMode>(this);
			positionModeParam.setParameterValueNames({ "Playback", "Manual" });
			positionModeParam.setDefaultValue((int)Engine::PositionMode::Playback);
			list.add(positionModeParam);
		}

		if constexpr (prototypes::check::createParameters<T>::value)
		{
			ParameterDataList child;
			obj.createParameters(child);
			for (auto& p : child)
			{
				p.info.index += childOffset;
				list.add(p);
			}
		}
	}

	/** In ExternalData mode a note-on selects the first matching key, velocity and
		round robin group and restarts playback. An unmatched note silences this voice.
		In other modes events are forwarded to T if it implements handleHiseEvent().
	*/
	void handleHiseEvent(HiseEvent& e)
	{
		SimpleReadWriteLock::ScopedTryReadLock read(this->configurationLock);
		if (!read)
			return;

		if constexpr (Mode == ProcessingMode::ExternalData)
		{
			if (e.isNoteOn())
				this->startNote(e);
			return;
		}

		if constexpr (prototypes::check::handleHiseEvent<T>::value)
			obj.handleHiseEvent(e);
	}

	/** Allocates the transform and prepares T with spectral rather than host dimensions.
		The sample rate is unchanged, the channel count doubles and the block size
		is the number of unique bins. Call this outside the audio callback.
	*/
	void prepare(PrepareSpecs ps)
	{
		SimpleReadWriteLock::ScopedMultiWriteLock write(this->configurationLock);
		this->rebuild(ps, false);
	}

	/** Discards pending audio and frame history, then resets T if supported.
		No transforms are performed until the next process() call.
	*/
	void reset()
	{
		SimpleReadWriteLock::ScopedTryReadLock read(this->configurationLock);
		if (!read)
			return;

		this->resetEngine();
		resetChild();
	}

	/** Processes a host audio block with the channel count supplied to prepare().
		The block length need not be a multiple of the hop or transform size.
	*/
	template <class Data> void process(Data& data)
	{
		SimpleReadWriteLock::ScopedTryReadLock read(this->configurationLock);
		if (!read || this->channels == 0)
		{
			if constexpr (Mode == ProcessingMode::ExternalData || Mode == ProcessingMode::Synthesis)
				clearOutput(data);
			return;
		}

		if (data.getNumChannels() != this->channels)
		{
			jassertfalse;
			return;
		}

		if constexpr (Mode == ProcessingMode::ExternalData)
		{
			// The provider writer may be waiting for configurationLock. Never wait
			// for it here, and keep borrowed sample memory guarded throughout render.
			if (this->externalData.obj != nullptr)
			{
				if (auto lock = DataTryReadLock(this))
					return renderPlayer(data);
				return clearOutput(data);
			}
			return renderPlayer(data); // Immutable, caller-owned channel array.
		}
		else
			render(data);
	}

	T obj;

private:
	template <class Data> static void clearOutput(Data& data)
	{
		for (int c = 0; c < data.getNumChannels(); ++c)
			juce::FloatVectorOperations::clear(data.getRawDataPointers()[c], data.getNumSamples());
	}

	template <class Data> void renderPlayer(Data& data)
	{
		if (this->preparePlayback())
			render(data);
		else
			clearOutput(data);
	}

	void prepareChild(PrepareSpecs ps) override
	{
		if constexpr (prototypes::check::prepare<T>::value)
			obj.prepare(ps);
	}

	void resetChild() override
	{
		if constexpr (prototypes::check::reset<T>::value)
			obj.reset();
	}

	template <class Data> void render(Data& data)
	{
		for (int offset = 0; offset < data.getNumSamples();)
		{
			if (this->remaining > 0)
				offset += this->transfer(data.getRawDataPointers(), offset, data.getNumSamples() - offset);

			// Analyse complete windows immediately, but only generate new output on demand.
			if (this->remaining == 0 && (this->needsHostInput() || offset < data.getNumSamples()))
			{
				if constexpr (hasOutputHop)
					this->scheduleOutputFrame();
				this->beginFrame();
				auto spectral = this->transform.spectrum();
				if constexpr (prototypes::check::setFFTInfo<T>::value)
					obj.setFFTInfo(std::as_const(this->info));
				obj.process(spectral);
				this->endFrame();
			}
		}
	}
};

/** Transforms the host input and replaces it with the reconstructed signal. */
template <class T> using fft = fft_base<T, fft_detail::Processor, fft_detail::Processor::ProcessingMode::Inplace>;

/** Analyses the input without changing or delaying the host audio. */
template <class T> using fft_analyser = fft_base<T, fft_detail::Processor,
	fft_detail::Processor::ProcessingMode::Analysis>;

/** Invokes T with empty spectra and synthesises audio without reading the host input. */
template <class T> using fft_synthesiser = fft_base<T, fft_detail::Processor,
	fft_detail::Processor::ProcessingMode::Synthesis>;

/** Plays a RAM file or an XYZ zone. Only this wrapper exposes sample selection and seeking. */
template <class T> using fft_player = fft_base<T, fft_detail::PlayerProcessor,
	fft_detail::Processor::ProcessingMode::ExternalData>;
}}
