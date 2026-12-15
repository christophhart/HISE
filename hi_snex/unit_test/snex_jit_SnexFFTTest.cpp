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

/** Setup: Default and forced fallback plans.
 *  Scenario: Transform the same noise with each plan.
 *  Expected: Equivalent positive spectra, including the endpoints.
 */
void SnexFFTTest::testFallback()
{
	if (!shouldRunTest("fallback-parity"))
		return;

	scriptnode::wrap::fft_detail::RealFFT a, b;
	juce::Random rng(478);
	for (int order : { 6, 11, 14 })
	{
		a.prepare(order, 1);
		b.prepare(order, 1, true);
		for (int i = 0; i < (1 << order); ++i)
			a.time()[i] = b.time()[i] = rng.nextFloat() - 0.5f;
		a.forward(0);
		b.forward(0);
		for (int k = 0; k < a.getNumBins(); ++k)
		{
			expectWithinAbsoluteError<float>(a.real(0)[k], b.real(0)[k], 0.0001f);
			expectWithinAbsoluteError<float>(a.imag(0)[k], b.imag(0)[k], 0.0001f);
		}
	}
}

/** Setup: Stereo identity and gain without an FFTInfo callback.
 *  Scenario: Repartition a render across resets, using fractional overlap and very large blocks.
 *  Expected: Exact N-sample latency, including the first and last samples and no stale overlap.
 */
void SnexFFTTest::testInplace()
{
	if (!shouldRunTest("inplace-reconstruction"))
		return;

	struct Gain
	{
		void process(Types::ProcessDataDyn& d)
		{
			for (int i = 2; i < 4; ++i)
				d[i] *= 0.5f;
		}
	};

	scriptnode::wrap::fft<Gain> node;
	constexpr int n = 256;
	constexpr int samples = 2431;
	juce::AudioBuffer<float> source(2, samples + n);
	source.clear();
	juce::Random rng(93);
	for (int c = 0; c < 2; ++c)
		for (int i = 0; i < samples; ++i)
			source.setSample(c, i, rng.nextFloat() * 2.0f - 1.0f);
	source.setSample(0, 0, 1.0f);

	node.setFFTSize(n);
	for (bool normalise : { true, false })
	{
		node.setNormalise(normalise);
		for (double overlap : { 0.75, 0.61, 0.0 })
		{
			node.setWindowType(overlap == 0.0 ? 0 : 3);
			node.setOverlap(overlap);
			node.prepare({ 48000.0, 1024, 2 });
			expectEquals(node.getLatency(), n);
			for (int blockSize : { 1, 63, 512, 1024 })
			{
				node.reset();
				juce::AudioBuffer<float> audio;
				audio.makeCopyOf(source);
				for (int i = 0; i < samples + n; i += blockSize)
				{
					float* channels[] = { audio.getWritePointer(0, i), audio.getWritePointer(1, i) };
					Types::ProcessData<2> data(channels, juce::jmin(blockSize, samples + n - i));
					node.process(data);
				}

				for (int c = 0; c < 2; ++c)
				{
					float error = 0.0f;
					for (int i = 0; i < samples + n; ++i)
					{
						float ref = i < n ? 0.0f : source.getSample(c, i - n) * (c == 0 ? 1.0f : 0.5f);
						error = juce::jmax(error, std::abs(audio.getSample(c, i) - ref));
					}
					expect(error < 2.0e-6f);
				}
			}
		}
	}
}

/** Setup: DC, Nyquist and a bin-centred cosine processed together.
 *  Scenario: Observe frame zero and the first complete window with both scaling settings.
 *  Expected: Window origins, setup and amplitudes match the public spectral contract.
 */
void SnexFFTTest::testLevels()
{
	if (!shouldRunTest("spectral-levels"))
		return;

	struct Probe
	{
		Types::PrepareSpecs specs;
		Types::FFTInfo info;
		int count = 0;
		bool valid = true;
		float dc = 0, tone = 0, nyquist = 0;
		void prepare(Types::PrepareSpecs ps) { specs = ps; }
		void reset() { count = 0; }
		void setFFTInfo(const Types::FFTInfo& frame) { info = frame; }
		void process(Types::ProcessDataDyn& d)
		{
			const int hop = info.fftSize / 4;
			valid &= info.frameIndex == count && info.inputPosition == (count - 3) * hop;
			valid &= info.inputPosition == info.outputPosition && info.hopSize == hop;
			valid &= info.inputDelta == info.outputDelta && info.inputDelta == (count ? hop : 0);
			valid &= info.sampleRate == specs.sampleRate && info.numBins == d.getNumSamples();
			++count;
			dc = d[0][0];
			tone = d[0][16];
			nyquist = d[0][info.numBins - 1];
		}
	};

	scriptnode::wrap::fft<Probe> node;
	for (int n : { 256, 2048 })
	{
		node.setFFTSize(n);
		for (int window : { 0, 3 })
		{
			node.setWindowType(window);
			for (bool normalise : { true, false })
			{
				node.setNormalise(normalise);
				node.prepare({ 48000.0, n, 1 });
				node.reset();
				juce::AudioBuffer<float> signal(1, n);
				for (int i = 0; i < n; ++i)
				{
					auto a = juce::MathConstants<double>::twoPi * 16 * i / n;
					signal.setSample(0, i, ((i & 1) ? 0.125f : 0.375f) + 0.5f * (float)std::cos(a));
				}
				auto* p = signal.getWritePointer(0);
				Types::ProcessDataDyn data(&p, n, 1);
				node.process(data);
				auto& probe = node.obj;
				expect(probe.valid && probe.specs.numChannels == 2 && probe.specs.blockSize == n / 2 + 1);
				expectEquals(probe.count, 4);
				const float scale = normalise ? 1.0f : (window == 0 ? (float)n : (n - 1) * 0.5f);
				expectWithinAbsoluteError<float>(probe.dc / scale, 0.25f, 0.0001f);
				expectWithinAbsoluteError<float>(probe.nyquist / scale, 0.125f, 0.0001f);
				expectWithinAbsoluteError<float>(probe.tone / scale, normalise ? 0.5f : 0.25f, 0.0001f);
			}
		}
	}
}
}
