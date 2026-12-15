#pragma once

namespace snex { namespace Types
{
/** Window origins in samples, relative to reset. The first frame has zero deltas. */
struct alignas(16) FFTInfo
{
	int fftSize = 0;
	int numBins = 0;
	int hopSize = 0;
	int frameIndex = 0;
	double sampleRate = 0.0;
	double inputPosition = 0.0;
	double outputPosition = 0.0;
	double inputDelta = 0.0;
	double outputDelta = 0.0;
};

static_assert(sizeof(FFTInfo) == 64, "Check the FFTInfo layout before changing its SNEX binding");
}}

namespace scriptnode { namespace wrap { namespace fft_detail
{
/** One time-domain workspace and one pair of aligned spectral planes per channel.
    JUCE owns the backend packing and scaling. Only the unique bins are exposed. */
class RealFFT
{
public:
	void prepare(int order, int numChannels, bool forceFallback = false);
	float* time() noexcept { return scratch.getData(); }
	float* real(int c) noexcept { return planes[2 * c]; }
	float* imag(int c) noexcept { return planes[2 * c + 1]; }
	int getNumBins() const noexcept { return size / 2 + 1; }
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

/** Mutable STFT state belongs to one processor instance. Settings take effect at prepare(). */
class Processor
{
public:
	using WindowType = hise::FFTHelpers::WindowType;
	enum class ProcessingMode { Inplace, ExternalData, Analysis, Synthesis };

	void setFFTOrder(double order);
	void setFFTSize(double size);
	void setWindowType(double type);
	void setOverlap(double value) { overlap = juce::jlimit(0.0, 0.99, value); }
	void setNormalise(double value) { normalise = value >= 0.5; }
	void setProcessingMode(ProcessingMode mode) { requestedMode = mode; }
	void setProcessingMode(double mode);
	int getFFTOrder() const { return order; }
	int getFFTSize() const { return 1 << order; }
	int getHopSize() const { return juce::jmax(1, juce::roundToInt(getFFTSize() * (1.0 - overlap))); }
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

/** Invoke T once per spectral frame, exposing real/imaginary channel pairs. */
template <class T> struct fft : public fft_detail::Processor
{
	SN_DEFAULT_INIT(T);
	SN_DEFAULT_MOD(T);
	SN_GET_SELF_AS_OBJECT(fft);

	void handleHiseEvent(HiseEvent& e)
	{
		if constexpr (prototypes::check::handleHiseEvent<T>::value)
			obj.handleHiseEvent(e);
	}

	void prepare(PrepareSpecs ps)
	{
		auto spectral = prepareEngine(ps);
		if constexpr (prototypes::check::prepare<T>::value)
			obj.prepare(spectral);
	}

	void reset()
	{
		resetEngine();
		if constexpr (prototypes::check::reset<T>::value)
			obj.reset();
	}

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
