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

template <class Value> void Processor::changeSetting(Value& setting, Value value)
{
	// Like dynamic oversampling, a structural edit prepares the child synchronously.
	// AudioThreadGuard is diagnostic only; callers must not modulate these controls.
	jassert(!juce::AudioThreadGuard::isAudioThread());

	SimpleReadWriteLock::ScopedMultiWriteLock write(configurationLock);
	if (setting == value)
		return;

	setting = value;
	if (originalSpecs)
		rebuild(originalSpecs, true);
}

void Processor::setOverlap(double value)
{
	if (std::isfinite(value))
		changeSetting(overlap, jlimit(0.0, 0.99, value));
}

void Processor::setFFTSize(double index)
{
	if (index >= 0 && index <= (int)FFTSize::S16384 && index == std::floor(index))
		changeSetting(order, firstOrder + static_cast<int>(index));
	else
		Error::throwError(Error::IllegalBlockSize);
}

void Processor::setDataFormat(double index)
{
	if (index >= 0 && index <= (int)DataFormat::NormalisedMagPhase && index == std::floor(index))
		changeSetting(requestedFormat, static_cast<DataFormat>((int)index));
	else
		Error::throwError(Error::IllegalBlockSize);
}

void Processor::setWindowType(double value)
{
	if (value >= 0 && value < WindowType::numWindowType && value == std::floor(value))
		changeSetting(windowType, static_cast<WindowType>((int)value));
	else
		Error::throwError(Error::IllegalBlockSize);
}

void Processor::rebuild(PrepareSpecs ps, bool reconfiguring)
{
	if (ps.numChannels < 1 || ps.numChannels > NUM_MAX_CHANNELS / 2)
		Error::throwError(Error::ChannelMismatch, NUM_MAX_CHANNELS / 2, ps.numChannels);
	if (mode == ProcessingMode::ExternalData && ps.numChannels > 2)
		Error::throwError(Error::ChannelMismatch, 2, ps.numChannels);

	const bool scale = ((int)requestedFormat & 2) != 0;
	const int n = getFFTSize();
	const int hop = getHopSize();
	if (!prepareWindows(n, hop, scale))
	{
		// Presets can set window and overlap in either order. Keep the last working
		// plan during an invalid intermediate combination, but reject invalid setup.
		if (reconfiguring)
			return;
		Error::throwError(Error::IllegalBlockSize, n, hop);
	}

	channels = 0;
	latency = 0;
	normalise = scale;
	polar = ((int)requestedFormat & 1) != 0;
	transform.prepare(order, ps.numChannels);
	input.setSize(needsHostInput() ? ps.numChannels : 0, n);
	output.setSize(mode == ProcessingMode::Analysis ? 0 : ps.numChannels, n);
	info = { n, transform.getNumBins(), hop, 0, ps.sampleRate };
	const auto spectral = ps.withNumChannels(ps.numChannels * 2).withBlockSize(info.numBins, false);
	prepareChild(spectral);
	if (reconfiguring)
		resetChild();
	channels = ps.numChannels;
	resetEngine(reconfiguring);
	originalSpecs = ps;
	latency = mode == ProcessingMode::Inplace ? n : 0;
}

bool Processor::prepareWindows(int n, int hop, bool scale)
{
	const bool generator = mode == ProcessingMode::Synthesis;
	juce::HeapBlock<float> window(n);
	FloatVectorOperations::fill(window, 1.0f, n);
	FFTHelpers::applyWindow(windowType, window, n, false);

	if (scale && !generator)
	{
		double sum = 0.0;
		for (int i = 0; i < n; ++i)
			sum += window[i];
		FloatVectorOperations::multiply(window, (float)(2.0 / sum), n);
	}

	if (mode == ProcessingMode::Analysis)
	{
		analysis.swapWith(window);
		return true;
	}

	// Generated spectra have no analysis taper. Sum one window, not its square,
	// and undo the normalised single-sided bin convention before overlap-add.
	juce::HeapBlock<float> inverseWindow(n);
	const auto peak = FloatVectorOperations::findMaximum(window, n);
	const double minWeight = generator ? 1.0e-4 * peak : 1.0e-8 * peak * peak;
	const double gain = generator && scale ? n * 0.5 : 1.0;

	// Sum by hop residue, not by N/hop: the final overlap can be partial.
	for (int r = 0; r < hop; ++r)
	{
		double weight = 0.0;
		for (int i = r; i < n; i += hop)
			weight += generator ? window[i] : (double)window[i] * window[i];
		if (std::abs(weight) <= minWeight)
			return false;
		for (int i = r; i < n; i += hop)
			inverseWindow[i] = (float)(gain * window[i] / weight);
	}

	analysis.swapWith(window);
	synthesis.swapWith(inverseWindow);
	return true;
}

void PlayerProcessor::setExternalData(const snex::ExternalData& d, int index)
{
	if (index != 0)
		return;

	// The caller holds the provider write lock. Also serialise descriptor swaps
	// and disconnects with plan changes and readers of the previous provider.
	SimpleReadWriteLock::ScopedMultiWriteLock write(configurationLock);
	scriptnode::data::base::setExternalData(d, index);
	clearPlayback();
	resetSelection();
}

void PlayerProcessor::resetEngine(bool reconfiguring)
{
	Processor::resetEngine();
	if (!reconfiguring)
	{
		position = 0.0;
		resetSelection();
	}
}

void PlayerProcessor::clearPlayback()
{
	if (info.frameIndex != 0)
	{
		Processor::resetEngine();
		resetChild();
	}
	position = 0.0;
	info.inputPosition = info.outputPosition;
}

void PlayerProcessor::startNote(const HiseEvent& e)
{
	clearPlayback();
	selectSample(e);
}

bool PlayerProcessor::preparePlayback()
{
	if (!hasSample())
		return false;

	if (const auto target = pendingPosition.exchange(-1.0); target >= 0.0)
	{
		clearPlayback();
		seek(target * getSampleLength());
	}
	return true;
}

void PlayerProcessor::resetSelection()
{
	pendingPosition.store(-1.0);
	// Never select an arbitrary zone before the voice receives its note-on.
	if (!externalData.isXYZ())
	{
		selectSample(HiseEvent(HiseEvent::Type::NoteOn, 60, 127));
		return;
	}

	sample.clear();
	sample.setLoopRange({});
	sample.sampleRate = 0.0;
}

void PlayerProcessor::selectSample(const HiseEvent& e)
{
	const auto& source = externalData;
	pendingPosition.store(-1.0);
	sample.clear();
	sample.setLoopRange({});
	sample.sampleRate = 0.0;
	if (source.dataType != snex::ExternalData::DataType::AudioFile || source.isEmpty())
		return;

	if (source.obj != nullptr)
	{
		snex::ExternalData::getSampleWithRate(&source, &sample, e, sample.sampleRate);
	}
	else if (!source.isXYZ())
	{
		// A non-owning, immutable channel array need not have a UI object.
		sample.fromHiseEvent(e);
		sample.rootNote = sample.noteNumber;
		sample.sampleRate = source.sampleRate;
		for (int c = 0; c < 2; ++c)
			source.referBlockTo(sample.data[c], c);
	}
}

void PlayerProcessor::seek(double samples)
{
	position = std::round(jlimit(0.0, (double)getSampleLength(), samples));
	info.inputPosition = position + info.outputPosition;
}

void PlayerProcessor::readSampleWindow(int channel)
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

void Processor::resetEngine(bool)
{
	if (channels == 0)
		return;

	input.clear();
	output.clear();
	head = 0;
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

	head = (head + length) % info.fftSize;
	remaining -= length;
	return length;
}

int PlayerProcessor::transfer(float** data, int offset, int count)
{
	const int length = Processor::transfer(data, offset, count);
	// Derive the audible cursor from the current hop, not the host block partition.
	position = inputOrigin + inputStep * (info.hopSize - remaining) / info.hopSize;
	return length;
}

void PlayerProcessor::beginFrame()
{
	// Anchor all priming frames to the requested audible start. A rate edit
	// changes the next displacement, not the hop already being drained.
	if (info.outputPosition <= 0.0)
	{
		if (info.frameIndex == 0)
			inputStep = inputFactor.load() * info.hopSize;
		inputOrigin = position + (info.outputPosition / info.hopSize) * inputStep;
	}
	else
		inputOrigin += inputStep;

	if (info.outputPosition >= 0.0)
		inputStep = inputFactor.load() * info.hopSize;

	const double origin = std::round(inputOrigin);
	info.inputDelta = info.frameIndex == 0 ? 0.0 : origin - info.inputPosition;
	info.inputPosition = origin;

	for (int c = 0; c < channels; ++c)
	{
		readSampleWindow(c);
		analyseChannel(c);
	}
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

		auto* src = input.getReadPointer(c);
		FloatVectorOperations::multiply(transform.time(), src + head, analysis, first);
		if (head > 0)
			FloatVectorOperations::multiply(transform.time() + first, src, analysis.getData() + first, head);
		analyseChannel(c);
	}
}

void Processor::analyseChannel(int c)
{
	transform.forward(c);
	if (normalise)
	{
		transform.real(c)[0] *= 0.5f;
		transform.real(c)[info.numBins - 1] *= 0.5f;
	}
	if (polar)
		FFTHelpers::complexToMagPhase(transform.real(c), transform.imag(c), info.numBins);
}

void Processor::endFrame()
{
	// During generator priming the ring stays anchored at output sample zero.
	const int skip = !needsHostInput() && info.outputPosition < 0.0 ? (int)-info.outputPosition : 0;
	const int first = info.fftSize - head - skip;
	for (int c = 0; c < output.getNumChannels(); ++c)
	{
		if (polar)
			FFTHelpers::magPhaseToComplex(transform.real(c), transform.imag(c), info.numBins);
		if (normalise)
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
	if (needsHostInput())
	{
		info.inputDelta = info.hopSize;
		info.inputPosition += info.inputDelta;
	}
	info.outputDelta = info.hopSize;
	info.outputPosition += info.outputDelta;
	++info.frameIndex;
}
}}}
