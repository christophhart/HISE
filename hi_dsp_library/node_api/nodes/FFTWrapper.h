#pragma once

namespace snex { namespace Types
{
/** Describes the spectral frame about to be passed to a wrapped processor.

	Positions are window origins in samples, not host callback offsets. The first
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
	and Inplace processing. Set the configuration before calling wrap::fft::prepare().
	Changing a setting does not rebuild the active plan until the next prepare call.
	Each independently playing voice needs its own instance.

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
		ExternalData, /**< Reserved for playback from an external source. Not yet supported. */
		Analysis,     /**< Analyse the input without changing or delaying the host audio. */
		Synthesis     /**< Supply cleared spectra to the processor and render its output instead of the input. */
	};

	/** Sets the base-2 logarithm of the transform size. The order must be an integer from 4 to 16. */
	void setFFTOrder(double order);

	/** Sets the transform length in samples. The size must be a power of two from 16 to 65536. */
	void setFFTSize(double size);

	/** Selects a WindowType by its numeric ID, e.g. 3 for Hann. */
	void setWindowType(double type);

	/** Sets the fraction of a window shared by consecutive frames, clamped to [0, 0.99].

		For example, 0.75 advances by a quarter of the window length per frame.
		Modes that reconstruct audio require non-zero window coverage at every
		sample. Analysis alone can use a Hann window with no overlap.
	*/
	void setOverlap(double value) { overlap = juce::jlimit(0.0, 0.99, value); }

	/** Selects amplitude-normalised bins (1.0, the default) or raw DFT coefficients (0.0).

		With normalisation enabled, a bin-centred sinusoid of unit peak amplitude
		has a magnitude of approximately one, independent of the window gain. DC
		and Nyquist use single-sided endpoint scaling. This does not clip the bins
		or change the gain of an unmodified Inplace signal.
	*/
	void setNormalise(double value) { normalise = value >= 0.5; }

	/** Selects the processing mode to use at the next prepare call. */
	void setProcessingMode(ProcessingMode mode) { requestedMode = mode; }

	/** Accepts an integer ProcessingMode index from a parameter callback. */
	void setProcessingMode(double mode);

	/** Returns the requested transform order. */
	int getFFTOrder() const { return order; }

	/** Returns the requested transform length in samples. */
	int getFFTSize() const { return 1 << order; }

	/** Returns the requested frame spacing, rounded to the nearest sample and at least one. */
	int getHopSize() const { return juce::jmax(1, juce::roundToInt(getFFTSize() * (1.0 - overlap))); }

	/** Returns the prepared audio latency in samples: one FFT length for Inplace, zero otherwise. */
	int getLatency() const { return mode == ProcessingMode::Inplace ? info.fftSize : 0; }

protected:
	PrepareSpecs prepareEngine(PrepareSpecs ps);
	void resetEngine();
	int transfer(float** data, int offset, int count);
	bool needsHostInput() const noexcept
	{
		return mode == ProcessingMode::Inplace || mode == ProcessingMode::Analysis;
	}
	void beginFrame();
	void endFrame();

	RealFFT transform;
	FFTInfo info;
	int channels = 0;
	int remaining = 0;

private:
	void prepareWindows(int n, int hop);

	int order = 11;
	WindowType windowType = WindowType::Hann;
	double overlap = 0.75;
	bool normalise = true;
	ProcessingMode requestedMode = ProcessingMode::Inplace;
	ProcessingMode mode = ProcessingMode::Inplace;
	bool scaleEndpoints = false;
	int head = 0;
	juce::AudioBuffer<float> input, output;
	juce::HeapBlock<float> analysis, synthesis;
};
}

/** Runs a scriptnode processor in the frequency domain.

	T receives a ProcessDataDyn containing one pair of channels per audio channel.
	For channel c, data[2*c] holds the real part and data[2*c + 1] the imaginary
	part. Each has N / 2 + 1 bins, from DC to Nyquist. Modify these buffers in
	place and do not retain them after the callback.

	If T implements setFFTInfo(const FFTInfo&), it is called immediately before
	each spectral process() call. Copy any fields you need during that callback.
	One host block may produce no spectral callbacks or several of them.

	Use getObject() to configure the FFT and getWrappedObject() to access the
	innermost spectral processor, even when T is itself a wrapper.

	@code
	wrap::fft<SpectralGain> node;
	node.getObject().setFFTSize(2048);
	node.getWrappedObject().setGain(0.5);
	node.prepare(specs);
	@endcode

	@see fft_detail::Processor, snex::Types::FFTInfo
*/
template <class T> struct fft : public fft_detail::Processor
{
	SN_DEFAULT_INIT(T);
	SN_DEFAULT_MOD(T);
	SN_SELF_AWARE_WRAPPER(fft, T);

	/** Forwards the event if T implements handleHiseEvent(). */
	void handleHiseEvent(HiseEvent& e)
	{
		if constexpr (prototypes::check::handleHiseEvent<T>::value)
			obj.handleHiseEvent(e);
	}

	/** Allocates the transform and prepares T with spectral rather than host dimensions.
		The sample rate is unchanged, the channel count doubles and the block size
		is the number of unique bins. Call this outside the audio callback.
	*/
	void prepare(PrepareSpecs ps)
	{
		auto spectral = prepareEngine(ps);
		if constexpr (prototypes::check::prepare<T>::value)
			obj.prepare(spectral);
	}

	/** Discards pending audio and frame history, then resets T if supported.
		No transforms are performed until the next process() call.
	*/
	void reset()
	{
		resetEngine();
		if constexpr (prototypes::check::reset<T>::value)
			obj.reset();
	}

	/** Processes a host audio block with the channel count supplied to prepare().
		The block length need not be a multiple of the hop or transform size.
	*/
	template <class Data> void process(Data& data)
	{
		if (channels == 0 || data.getNumChannels() != channels)
		{
			jassertfalse;
			return;
		}

		for (int offset = 0; offset < data.getNumSamples();)
		{
			if (remaining > 0)
				offset += transfer(data.getRawDataPointers(), offset, data.getNumSamples() - offset);

			// Analyse complete windows immediately, but only generate new output on demand.
			if (remaining == 0 && (needsHostInput() || offset < data.getNumSamples()))
			{
				beginFrame();
				auto spectral = transform.spectrum();
				if constexpr (prototypes::check::setFFTInfo<T>::value)
					obj.setFFTInfo(std::as_const(info));
				obj.process(spectral);
				endFrame();
			}
		}
	}

	T obj;
};
}}
