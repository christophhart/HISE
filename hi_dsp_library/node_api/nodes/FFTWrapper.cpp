namespace scriptnode { namespace wrap { namespace fft_detail
{
void RealFFT::prepare(int order, int numChannels, bool forceFallback)
{
	size = 1 << order;
	channels = numChannels;
	plan = std::make_unique<juce::dsp::FFT>(order, forceFallback);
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

void Processor::setFFTOrder(double value)
{
	if (value >= 4 && value <= 16 && value == std::floor(value))
		order = static_cast<int>(value);
	else
		Error::throwError(Error::IllegalBlockSize);
}

void Processor::setFFTSize(double value)
{
	if (value >= 16 && value <= 65536 && value == std::floor(value) && juce::isPowerOfTwo((int)value))
		setFFTOrder(juce::roundToInt(std::log2(value)));
	else
		Error::throwError(Error::IllegalBlockSize);
}

void Processor::setWindowType(double value)
{
	if (value >= 0 && value < WindowType::numWindowType && value == std::floor(value))
		windowType = static_cast<WindowType>((int)value);
	else
		Error::throwError(Error::IllegalBlockSize);
}

void Processor::setProcessingMode(double value)
{
	if (value >= 0 && value <= 3 && value == std::floor(value))
		setProcessingMode(static_cast<ProcessingMode>((int)value));
	else
		Error::throwError(Error::IllegalBlockSize);
}

PrepareSpecs Processor::prepareEngine(PrepareSpecs ps)
{
	channels = 0;
	if (ps.numChannels < 1 || ps.numChannels > NUM_MAX_CHANNELS / 2)
		Error::throwError(Error::ChannelMismatch, NUM_MAX_CHANNELS / 2, ps.numChannels);
	if (requestedMode == ProcessingMode::ExternalData && ps.numChannels > 2)
		Error::throwError(Error::ChannelMismatch, 2, ps.numChannels);
	if (requestedMode < ProcessingMode::Inplace || requestedMode > ProcessingMode::Synthesis)
		Error::throwError(Error::IllegalBlockSize);

	mode = requestedMode;
	scaleEndpoints = normalise;
	const int n = getFFTSize();
	const int hop = getHopSize();
	prepareWindows(n, hop);
	transform.prepare(order, ps.numChannels);
	channels = ps.numChannels;
	input.setSize(needsHostInput() ? channels : 0, n);
	output.setSize(mode == ProcessingMode::Analysis ? 0 : channels, n);
	info = { n, transform.getNumBins(), hop, 0, ps.sampleRate };
	resetEngine();
	resetSelection();
	return ps.withNumChannels(channels * 2).withBlockSize(info.numBins, true);
}

void Processor::prepareWindows(int n, int hop)
{
	const bool generator = mode == ProcessingMode::Synthesis;
	analysis.allocate(n, false);
	FloatVectorOperations::fill(analysis, 1.0f, n);
	FFTHelpers::applyWindow(windowType, analysis, n, false);

	if (normalise && !generator)
	{
		double sum = 0.0;
		for (int i = 0; i < n; ++i)
			sum += analysis[i];
		FloatVectorOperations::multiply(analysis, (float)(2.0 / sum), n);
	}

	if (mode == ProcessingMode::Analysis)
	{
		synthesis.free();
		return;
	}

	// Generated spectra have no analysis taper. Sum one window, not its square,
	// and undo the normalised single-sided bin convention before overlap-add.
	synthesis.allocate(n, false);
	const auto peak = FloatVectorOperations::findMaximum(analysis, n);
	const double minWeight = generator ? 1.0e-4 * peak : 1.0e-8 * peak * peak;
	const double gain = generator && normalise ? n * 0.5 : 1.0;

	// Sum by hop residue, not by N/hop: the final overlap can be partial.
	for (int r = 0; r < hop; ++r)
	{
		double weight = 0.0;
		for (int i = r; i < n; i += hop)
			weight += generator ? analysis[i] : (double)analysis[i] * analysis[i];
		if (std::abs(weight) <= minWeight)
			Error::throwError(Error::IllegalBlockSize, n, hop);
		for (int i = r; i < n; i += hop)
			synthesis[i] = (float)(gain * analysis[i] / weight);
	}
}

void Processor::resetSelection()
{
	// Never select an arbitrary zone before the voice receives its note-on.
	if (usesExternalData() && !source.isXYZ())
	{
		selectSample(HiseEvent(HiseEvent::Type::NoteOn, 60, 127));
		return;
	}

	sample.clear();
	sample.setLoopRange({});
	sourceRate = 0.0;
}

void Processor::selectSample(const HiseEvent& e)
{
	sample.clear();
	sample.setLoopRange({});
	sourceRate = 0.0;
	if (source.dataType != snex::ExternalData::DataType::AudioFile || source.isEmpty())
		return;

	if (source.obj != nullptr)
	{
		snex::ExternalData::getSampleWithRate(&source, &sample, e, sourceRate);
	}
	else if (!source.isXYZ())
	{
		// A non-owning, immutable channel array need not have a UI object.
		sample.fromHiseEvent(e);
		sample.rootNote = sample.noteNumber;
		sourceRate = source.sampleRate;
		for (int c = 0; c < 2; ++c)
			source.referBlockTo(sample.data[c], c);
	}
}

void Processor::seek(double samples)
{
	position = std::round(jlimit(0.0, (double)getSampleLength(), samples));
	info.inputPosition = position + info.outputPosition;
}

void Processor::readSampleWindow(int channel)
{
	const int n = info.fftSize;
	const int length = getSampleLength();
	auto* dst = transform.time();
	if (info.inputPosition >= length || info.inputPosition <= -n)
	{
		FloatVectorOperations::clear(dst, n);
		return;
	}

	const int start = (int)info.inputPosition;
	const int padding = jmax(0, -start);
	const int offset = jmax(0, start);
	const int count = jmin(n - padding, length - offset);
	const auto* src = sample.data[channel].begin() + offset;
	if (padding > 0)
		FloatVectorOperations::clear(dst, padding);
	FloatVectorOperations::multiply(dst + padding, src, analysis.getData() + padding, count);
	if (padding + count < n)
		FloatVectorOperations::clear(dst + padding + count, n - padding - count);
}

void Processor::resetEngine()
{
	if (channels == 0)
		return;

	input.clear();
	output.clear();
	head = 0;
	position = 0.0;
	// Include each negative-origin window that contributes to sample zero.
	remaining = 1 + (info.fftSize - 1) % info.hopSize;
	info.outputPosition = remaining - info.fftSize;
	info.inputPosition = mode == ProcessingMode::Synthesis ? 0.0 : info.outputPosition;
	if (!needsHostInput())
		remaining = 0;
	info.inputDelta = info.outputDelta = 0.0;
	info.frameIndex = 0;
}

int Processor::transfer(float** data, int offset, int count)
{
	const int length = jmin(count, remaining, info.fftSize - head);
	for (int c = 0; c < channels; ++c)
	{
		auto* host = data[c] + offset;
		if (needsHostInput())
			FloatVectorOperations::copy(input.getWritePointer(c, head), host, length);
		if (mode == ProcessingMode::Analysis)
			continue;
		auto* out = output.getWritePointer(c, head);
		FloatVectorOperations::copy(host, out, length);
		FloatVectorOperations::clear(out, length);
	}

	if (usesExternalData())
		position = jmin((double)getSampleLength(), position + length);
	head = (head + length) % info.fftSize;
	remaining -= length;
	return length;
}

void Processor::beginFrame()
{
	// At the frame boundary head points to both the oldest input and the next output.
	const int first = info.fftSize - head;
	for (int c = 0; c < channels; ++c)
	{
		if (mode == ProcessingMode::Synthesis)
		{
			FloatVectorOperations::clear(transform.real(c), info.numBins);
			FloatVectorOperations::clear(transform.imag(c), info.numBins);
			continue;
		}

		if (usesExternalData())
			readSampleWindow(c);
		else
		{
			auto* src = input.getReadPointer(c);
			FloatVectorOperations::multiply(transform.time(), src + head, analysis, first);
			if (head > 0)
				FloatVectorOperations::multiply(transform.time() + first, src, analysis.getData() + first, head);
		}
		transform.forward(c);
		if (scaleEndpoints)
		{
			transform.real(c)[0] *= 0.5f;
			transform.real(c)[info.numBins - 1] *= 0.5f;
		}
	}
}

void Processor::endFrame()
{
	// During generator priming the ring stays anchored at output sample zero.
	const int skip = !needsHostInput() && info.outputPosition < 0.0 ? (int)-info.outputPosition : 0;
	const int first = info.fftSize - head - skip;
	for (int c = 0; c < output.getNumChannels(); ++c)
	{
		if (scaleEndpoints)
		{
			transform.real(c)[0] *= 2.0f;
			transform.real(c)[info.numBins - 1] *= 2.0f;
		}
		transform.inverse(c);
		auto* dst = output.getWritePointer(c);
		FloatVectorOperations::addWithMultiply(dst + head, transform.time() + skip, synthesis.getData() + skip, first);
		if (head > 0)
			FloatVectorOperations::addWithMultiply(dst, transform.time() + first, synthesis.getData() + first, head);
	}

	remaining = skip > 0 ? 0 : info.hopSize;
	info.inputDelta = mode == ProcessingMode::Synthesis ? 0 : info.hopSize;
	info.outputDelta = info.hopSize;
	info.inputPosition += info.inputDelta;
	info.outputPosition += info.outputDelta;
	++info.frameIndex;
}
}}}
