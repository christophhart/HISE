#pragma once

namespace scriptnode { namespace wrap { namespace fft_detail
{
/** One time-domain workspace and one pair of aligned spectral planes per channel.
    JUCE owns the backend packing and scaling. Only the unique bins are exposed. */
class RealFFT
{
public:
	void prepare(int order, int numChannels);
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
}}}
