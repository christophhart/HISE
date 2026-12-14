namespace scriptnode { namespace wrap { namespace fft_detail
{
void RealFFT::prepare(int order, int numChannels)
{
	size = 1 << order;
	channels = numChannels;
	plan = std::make_unique<juce::dsp::FFT>(order);
	scratch.calloc(2 * size);
	planes.allocate(2 * channels, false);

	constexpr int alignment = 64;
	constexpr int padding = alignment / sizeof(float) - 1;
	const int stride = (getNumBins() + padding) & ~padding;
	storage.calloc(2 * channels * stride + padding);
	auto* base = juce::snapPointerToAlignment(storage.getData(), alignment);

	for (int i = 0; i < 2 * channels; ++i)
		planes[i] = base + i * stride;
}

void RealFFT::forward(int c) noexcept
{
	plan->performRealOnlyForwardTransform(time(), true);

	for (int k = 0; k < getNumBins(); ++k)
	{
		real(c)[k] = scratch[2 * k];
		imag(c)[k] = scratch[2 * k + 1];
	}

	imag(c)[0] = imag(c)[size / 2] = 0.0f;
}

void RealFFT::inverse(int c) noexcept
{
	imag(c)[0] = imag(c)[size / 2] = 0.0f;

	for (int k = 0; k < getNumBins(); ++k)
	{
		scratch[2 * k] = real(c)[k];
		scratch[2 * k + 1] = imag(c)[k];
	}

	plan->performRealOnlyInverseTransform(time());
}
}}}
