namespace snex
{
/** Setup: Stereo transforms and deterministic input with independent DC and Nyquist components.
 *  Scenario: Compare every exposed bin to a direct DFT, then invert each channel.
 *  Expected: Aligned split planes, negative forward sign, unity round trip.
 */
void SnexFFTTest::testSpectrum()
{
	if (!shouldRunTest("canonical-spectrum"))
		return;

	scriptnode::wrap::fft_detail::RealFFT fft;
	juce::Random random(7123);

	for (int order = 4; order <= 14; ++order)
	{
		const int n = 1 << order;
		fft.prepare(order, 2);
		auto data = fft.spectrum();
		expectEquals(data.getNumSamples(), n / 2 + 1);
		expectEquals(data.getNumChannels(), 4);
		juce::AudioBuffer<float> input(2, n);

		for (int c = 0; c < 2; ++c)
		{
			auto* x = input.getWritePointer(c);
			for (int i = 0; i < n; ++i)
				x[i] = fft.time()[i] = random.nextFloat() + ((i & 1) ? -0.25f : 0.25f);

			fft.forward(c);
		}

		for (int c = 0; c < 2; ++c)
		{
			auto* x = input.getReadPointer(c);
			auto re = data[2 * c];
			auto im = data[2 * c + 1];
			expect(reinterpret_cast<uintptr_t>(re.begin()) % 64 == 0);
			expect(reinterpret_cast<uintptr_t>(im.begin()) % 64 == 0);
			expect(im[0] == 0.0f && im[n / 2] == 0.0f);

			// Check all bins at small sizes and representative bins at large sizes.
			for (int k = 0; k <= n / 2; ++k)
			{
				if (n > 256 && k != 0 && k != 3 && k != n / 2)
					continue;

				double r = 0.0, b = 0.0;
				for (int i = 0; i < n; ++i)
				{
					const auto a = juce::MathConstants<double>::twoPi * i * k / n;
					r += x[i] * std::cos(a);
					b -= x[i] * std::sin(a);
				}

				expectWithinAbsoluteError<double>(re[k], r, n * 2.0e-7);
				expectWithinAbsoluteError<double>(im[k], b, n * 2.0e-7);
			}

			fft.inverse(c);
			float error = 0.0f;
			for (int i = 0; i < n; ++i)
				error = juce::jmax(error, std::abs(x[i] - fft.time()[i]));
			expect(error < 2.0e-6f);
		}
	}
}

/** Setup: Manually populate DC, Nyquist and a sine bin, including invalid endpoint imaginary values.
 *  Scenario: Invert without a preceding forward transform.
 *  Expected: Endpoint imaginary values are ignored and the inverse is normalised by N.
 */
void SnexFFTTest::testInverse()
{
	if (!shouldRunTest("inverse-scaling"))
		return;

	scriptnode::wrap::fft_detail::RealFFT fft;
	fft.prepare(6, 1);
	fft.real(0)[0] = 64.0f;
	fft.real(0)[32] = 16.0f;
	fft.imag(0)[0] = fft.imag(0)[32] = 99.0f;
	fft.imag(0)[1] = -32.0f;
	fft.inverse(0);

	for (int i = 0; i < 64; ++i)
	{
		const double expected = ((i & 1) ? 0.75 : 1.25) + std::sin(juce::MathConstants<double>::twoPi * i / 64);
		expectWithinAbsoluteError<double>(fft.time()[i], expected, 1.0e-6);
	}
}
}
