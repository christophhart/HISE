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

template <class Value> void Processor::changeSetting(Value& setting, Value value, int bit, bool valid)
{
	// Like dynamic oversampling, a structural edit prepares the child synchronously.
	// AudioThreadGuard is diagnostic only; callers must not modulate these controls.
	jassert(!juce::AudioThreadGuard::isAudioThread());

	SimpleReadWriteLock::ScopedMultiWriteLock write(configurationLock);
	if (!valid)
	{
		invalidSettings |= bit;
		return;
	}

	invalidSettings &= ~bit;
	pendingChange |= setting != value;
	setting = value;
	if (originalSpecs && pendingChange && invalidSettings == 0)
	{
		// Runtime edits can prepare the child outside a host preparation scope.
		snex::Types::PolyHandler::ScopedPrepareError scope(originalSpecs.voiceIndex);
		rebuild(originalSpecs, true);
	}
}

void Processor::setOverlap(double value)
{
	if (std::isfinite(value))
		changeSetting(overlap, jlimit(0.0, 0.99, value));
}

void Processor::setFFTSize(double index)
{
	const bool valid = index >= 0 && index <= (int)FFTSize::S16384 && index == std::floor(index);
	changeSetting(order, valid ? firstOrder + static_cast<int>(index) : 0, SizeBit, valid);
}

void Processor::setDataFormat(double index)
{
	const bool valid = index >= 0 && index <= (int)DataFormat::NormalisedMagPhase && index == std::floor(index);
	changeSetting(requestedFormat, valid ? static_cast<DataFormat>((int)index) : DataFormat::Complex, FormatBit, valid);
}

void Processor::setWindowType(double value)
{
	const bool valid = value >= 0 && value < WindowType::numWindowType && value == std::floor(value);
	changeSetting(windowType, valid ? static_cast<WindowType>((int)value) : WindowType::Hann, WindowBit, valid);
}

void Processor::rebuild(PrepareSpecs ps, bool reconfiguring)
{
	if (invalidSettings != 0)
	{
		for (auto bit : { SizeBit, FormatBit, WindowBit })
			if ((invalidSettings & bit) != 0)
				ps.reportError(Error::IllegalBlockSize, 0, 0);
		return;
	}

	if (ps.numChannels < 1 || ps.numChannels > NUM_MAX_CHANNELS / 2)
	{
		ps.reportError(Error::ChannelMismatch, NUM_MAX_CHANNELS / 2, ps.numChannels);
		return;
	}
	if (mode == ProcessingMode::ExternalData && ps.numChannels > 2)
	{
		ps.reportError(Error::ChannelMismatch, 2, ps.numChannels);
		return;
	}

	const bool scale = ((int)requestedFormat & 2) != 0;
	const int n = getFFTSize();
	const int hop = getHopSize();
	Windows windows;
	if (!prepareWindows(windows, n, hop, scale))
	{
		// Presets can set window and overlap in either order. Keep the last working
		// plan during an invalid intermediate combination, but reject invalid setup.
		if (!reconfiguring)
			ps.reportError(Error::IllegalBlockSize, n, hop);
		return;
	}

	// Do not replace the live windows or transform until the child accepts the new dimensions.
	const auto spectral = ps.withNumChannels(ps.numChannels * 2).withBlockSize(n / 2 + 1, false);
	ScopedErrorDetector detector(ps);
	prepareChild(spectral);
	if (!detector.isOk())
		return;

	analysis.swapWith(windows.analysis);
	synthesis.swapWith(windows.synthesis);
	weightTable.swapWith(windows.weightTable);
	maxOutputHop = windows.maxOutputHop;
	minimumWeight = windows.minimumWeight;
	if (!needsHostInput())
		weights.allocate(n, true);
	normalise = scale;
	polar = ((int)requestedFormat & 1) != 0;
	transform.prepare(order, ps.numChannels);
	input.setSize(mode == ProcessingMode::Synthesis ? 0 : ps.numChannels, n);
	output.setSize(mode == ProcessingMode::Analysis ? 0 : ps.numChannels, n);
	info = { n, transform.getNumBins(), hop, 0, ps.sampleRate };
	pendingChange = false;
	if (reconfiguring)
		resetChild();
	channels = ps.numChannels;
	resetEngine(reconfiguring);
	originalSpecs = ps;
	latency = mode == ProcessingMode::Inplace ? n : 0;
}

bool Processor::prepareWindows(Windows& windows, int n, int hop, bool scale)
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
		windows.analysis.swapWith(window);
		return true;
	}

	// Generated spectra have no analysis taper. Sum one window, not its square,
	// and undo the normalised single-sided bin convention before overlap-add.
	juce::HeapBlock<float> inverseWindow(n);
	const auto peak = FloatVectorOperations::findMaximum(window, n);
	const double minWeight = generator ? 1.0e-4 * peak : 1.0e-8 * peak * peak;
	const double gain = generator && scale ? n * 0.5 : 1.0;

	if (!needsHostInput())
	{
		// Variable hops invalidate fixed overlap sums. Use a nonnegative synthesis
		// taper for generators so negative FlatTop lobes cannot cancel the weights.
		juce::HeapBlock<float> table(n);
		int run = 0, longest = 0;
		for (int i = 0; i < n; ++i)
		{
			const float taper = generator ? std::abs(window[i]) : window[i];
			inverseWindow[i] = (float)(gain * taper);
			table[i] = generator ? taper : taper * taper;
			run = table[i] > minWeight ? run + 1 : 0;
			longest = jmax(longest, run);
		}

		// Every pair of successive frames must cover the interval between them.
		if (hop > longest)
			return false;

		windows.maxOutputHop = longest;
		windows.minimumWeight = (float)minWeight;
		windows.weightTable.swapWith(table);
		windows.analysis.swapWith(window);
		windows.synthesis.swapWith(inverseWindow);
		return true;
	}

	// Sum by hop residue, not by N/hop: the final overlap can be partial.
	for (int r = 0; r < hop; ++r)
	{
		double weight = 0.0;
		for (int i = r; i < n; i += hop)
			weight += (double)window[i] * window[i];
		if (std::abs(weight) <= minWeight)
			return false;
		for (int i = r; i < n; i += hop)
			inverseWindow[i] = (float)(window[i] / weight);
	}

	windows.analysis.swapWith(window);
	windows.synthesis.swapWith(inverseWindow);
	return true;
}

PlayerProcessor::PlayerProcessor(ProcessingMode m) : Processor(m)
{
	// Shared immutable half-kernel. Initialise during player construction, never
	// on note-on: different XYZ zones may require different cutoff frequencies.
	static const auto kernel = []
	{
		std::array<float, sincRadius * sincResolution + 2> result {};
		result[0] = 1.0f;
		for (int i = 1; i < sincRadius * sincResolution; ++i)
		{
			const double x = MathConstants<double>::pi * i / sincResolution;
			const double angle = x / sincRadius;
			const double window = 0.42 + 0.5 * std::cos(angle) + 0.08 * std::cos(2.0 * angle);
			result[i] = (float)(window * std::sin(x) / x);
		}
		return result;
	}();
	sincTable = kernel.data();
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
	// Only a plan rebuild changes the size. Allow one segment per sample of
	// lookahead, the current segment and a spare slot for fractional rounding.
	if (channels != 0 && cursorCapacity != info.fftSize / 2 + 3)
	{
		cursorCapacity = info.fftSize / 2 + 3;
		cursorQueue.malloc(cursorCapacity);
	}
	if (!reconfiguring)
	{
		loop = {};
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
	loop = {};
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

	// A missing rate means the caller supplied host-rate audio. Reject corrupt
	// metadata and bound the work of the downsampling filter per output sample.
	const double ratio = sample.sampleRate == 0.0 ? 1.0 : sample.sampleRate / info.sampleRate;
	if (!(ratio >= 1.0 / 16.0 && ratio <= 16.0))
		return false;

	juce::Range<int> requested;
	if (loopEnabled.load())
	{
		const int start = sample.loopRange[0], end = sample.loopRange[1];
		requested = start >= 0 && end > start && end <= getSampleLength()
			? juce::Range<int>(start, end) : juce::Range<int>(0, getSampleLength());
	}

	const auto nextMode = requestedMode.load();
	const auto target = pendingPosition.exchange(-1.0);
	const bool seek = nextMode == PositionMode::Playback && target >= 0.0;
	if (seek || nextMode != positionMode || requested != loop || sourceRatio != ratio)
	{
		// Pending overlap was read with the old boundary policy. Restart from the
		// audible cursor, not the next analysis origin or a previous loop cycle.
		const double cursor = seek ? std::round(target * getSampleLength()) : mapPosition(position);
		clearPlayback();
		positionMode = nextMode;
		sourceRatio = ratio;
		loop = requested;
		wrapBeforeStart = cursor >= loop.getStart();
		position = mapPosition(cursor);
	}
	return true;
}

double PlayerProcessor::mapPosition(double value) const noexcept
{
	if (loop.isEmpty() || (value < loop.getEnd() && (!wrapBeforeStart || value >= loop.getStart())))
		return value;

	const double offset = std::fmod(value - loop.getStart(), (double)loop.getLength());
	return loop.getStart() + (offset < 0.0 ? offset + loop.getLength() : offset);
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

double PlayerProcessor::toSourcePosition(double hostPosition) const noexcept
{
	// Keep the exact native seek point even when it falls between host samples.
	return sourceRatio == 1.0 ? hostPosition : sourceAnchor + (hostPosition - hostAnchor) * sourceRatio;
}

void PlayerProcessor::convertSample(int slot, double sourcePosition)
{
	const int length = getSampleLength();
	const double centre = mapPosition(sourcePosition);
	if (centre < 0.0 || centre >= length)
	{
		for (int c = 0; c < channels; ++c)
			input.setSample(c, slot, 0.0f);
		return;
	}

	// Stretch the filter in source samples when downsampling. Normalising by
	// the actual coefficient sum preserves DC at arbitrary fractional phases.
	const double width = jmax(1.0, sourceRatio);
	const double scale = sincResolution / width;
	const double radius = sincRadius * width;
	const double first = std::ceil(sourcePosition - radius);
	const int count = (int)(std::floor(sourcePosition + radius) - first) + 1;
	const auto* left = sample.data[0].begin();
	const auto* right = sample.data[1].begin();
	const int end = loop.isEmpty() ? length : loop.getEnd();
	int index = (int)mapPosition(first);
	double sum = 0.0, l = 0.0, r = 0.0;
	for (int i = 0; i < count; ++i)
	{
		const double x = jmin((double)(sincRadius * sincResolution), std::abs(first - sourcePosition + i) * scale);
		const int k = (int)x;
		const double weight = sincTable[k] + (x - k) * (sincTable[k + 1] - sincTable[k]);
		// Extend one-shot endpoints inside the kernel, but zero centres outside
		// the file. Loop taps wrap even for loops shorter than the kernel.
		const int tap = jmax(0, index);
		l += left[tap] * weight;
		if (channels == 2)
			r += right[tap] * weight;
		sum += weight;
		if (++index == end)
			index = loop.isEmpty() ? length - 1 : loop.getStart();
	}
	input.setSample(0, slot, (float)(l / sum));
	if (channels == 2)
		input.setSample(1, slot, (float)(r / sum));
}

void PlayerProcessor::readConvertedWindow(bool invalidate)
{
	// Cache unwindowed host-rate samples by absolute time modulo N. Reuse the
	// intersection with the previous frame in either direction, including freeze.
	const int n = info.fftSize;
	int slot = (int)std::fmod(info.inputPosition, (double)n);
	if (slot < 0)
		slot += n;
	const int delta = invalidate ? n : (int)jlimit(-(double)n, (double)n, info.inputDelta);
	const int start = delta > 0 ? n - delta : 0;
	const int end = delta > 0 ? n : -delta;
	for (int i = start; i < end; ++i)
		convertSample((slot + i) % n, toSourcePosition(info.inputPosition + i));

	analyseInputRing(slot);
}

void PlayerProcessor::readSampleWindow(int channel)
{
	const int n = info.fftSize;
	const int length = getSampleLength();
	auto* dst = transform.time();
	const double origin = mapPosition(info.inputPosition);
	if (origin >= length || origin <= -n)
	{
		FloatVectorOperations::clear(dst, n);
		return;
	}

	const auto* src = sample.data[channel].begin();
	const int end = loop.isEmpty() ? length : loop.getEnd();
	int offset = jmax(0, (int)origin);
	int written = jmax(0, -(int)origin);
	if (written > 0)
		FloatVectorOperations::clear(dst, written);

	// A short loop can repeat several times within a single analysis window.
	while (written < n)
	{
		const int count = jmin(n - written, end - offset);
		FloatVectorOperations::multiply(dst + written, src + offset, analysis.getData() + written, count);
		written += count;
		if (loop.isEmpty())
			break;
		offset = loop.getStart();
	}
	if (written < n)
		FloatVectorOperations::clear(dst + written, n - written);
}

void Processor::resetEngine(bool)
{
	if (channels == 0)
		return;

	input.clear();
	output.clear();
	head = 0;
	if (needsHostInput())
	{
		remaining = 1 + (info.fftSize - 1) % info.hopSize;
		info.inputPosition = info.outputPosition = remaining - info.fftSize;
	}
	else
	{
		// Output-driven modes choose their priming origins at the first render.
		info.inputPosition = info.outputPosition = 0.0;
		remaining = 0;
		FloatVectorOperations::clear(weights, info.fftSize);
	}
	info.inputDelta = info.outputDelta = 0.0;
	info.frameIndex = 0;
}

int Processor::transfer(float** data, int offset, int count)
{
	const int length = jmin(count, remaining, info.fftSize - head);
	if (!needsHostInput())
	{
		// These slots are final. Compute one reciprocal per sample for all channels.
		for (int i = head; i < head + length; ++i)
			weights[i] = weights[i] > minimumWeight ? 1.0f / weights[i] : 0.0f;
	}
	for (int c = 0; c < channels; ++c)
	{
		auto* host = data[c] + offset;
		if (needsHostInput())
			FloatVectorOperations::copy(input.getWritePointer(c, head), host, length);
		if (mode == ProcessingMode::Analysis)
			continue;
		auto* out = output.getWritePointer(c, head);
		if (needsHostInput())
			FloatVectorOperations::copy(host, out, length);
		else
			FloatVectorOperations::multiply(host, out, weights.getData() + head, length);
		FloatVectorOperations::clear(out, length);
	}

	if (!needsHostInput())
		FloatVectorOperations::clear(weights.getData() + head, length);
	head = (head + length) % info.fftSize;
	remaining -= length;
	return length;
}

int PlayerProcessor::transfer(float** data, int offset, int count)
{
	const int length = Processor::transfer(data, offset, count);
	if (positionMode == PositionMode::Playback)
	{
		// Follow the continuous centre clocks. A rate change is audible at the
		// corresponding centre, not when its left edge enters the output ring.
		const double time = info.outputPosition + outputHop - remaining;
		while (cursorRead != cursorWrite && cursorQueue[cursorRead].output <= time)
			cursorRead = (cursorRead + 1) % cursorCapacity;
		const auto& segment = cursorQueue[(cursorRead + cursorCapacity - 1) % cursorCapacity];
		position = sourceAnchor + (segment.input + (time - segment.output) * segment.speed) * sourceRatio;
	}
	return length;
}

void Processor::scheduleOutputFrame()
{
	const auto step = [this]
	{
		return jlimit(1.0, (double)maxOutputHop, outputFactor.load() * info.hopSize);
	};

	const int centre = mode == ProcessingMode::ExternalData ? info.fftSize / 2 : 0;
	if (info.frameIndex == 0)
	{
		// Count back from centre zero for players, origin zero for generators.
		const int extent = info.fftSize - centre;
		outputClock = {};
		outputClock.step = step();
		primingFrames = (int)std::floor((extent - 0.5) / outputClock.step);
		if (std::round(primingFrames * outputClock.step) >= extent)
			--primingFrames;
	}
	else if (primingFrames > 0)
		--primingFrames;

	const double origin = std::round(primingFrames > 0 ? -primingFrames * outputClock.step
	                                                  : outputClock.advance(step())) - centre;
	info.outputDelta = info.frameIndex == 0 ? 0.0 : origin - info.outputPosition;
	info.outputPosition = origin;
	outputHop = 0;
	if (primingFrames == 0)
	{
		const int delta = (int)(std::round(outputClock.next) - centre - origin);
		jassert(delta >= 1 && delta <= maxOutputHop);
		outputHop = jlimit(1, maxOutputHop, delta);
	}
}

double PlayerProcessor::advancePlayback()
{
	// Anchor all priming frames to the requested audible start. A rate edit
	// changes the next displacement, not the hop already being drained.
	if (info.frameIndex == 0)
	{
		inputClock = {};
		sourceAnchor = position;
		hostAnchor = std::round(position / sourceRatio);
		cursorRead = cursorWrite = 0;
		inputClock.step = inputFactor.load() * info.hopSize;
	}

	const double displacement = primingFrames > 0 ? -primingFrames * inputClock.step
	                                              : inputClock.advance(inputFactor.load() * info.hopSize);
	if (primingFrames == 0)
	{
		const double time = outputClock.anchor + (outputClock.count - 1) * outputClock.step;
		cursorQueue[cursorWrite] = { time, displacement, inputClock.step / outputClock.step };
		cursorWrite = (cursorWrite + 1) % cursorCapacity;
		jassert(cursorWrite != cursorRead);
	}
	return hostAnchor + std::round(displacement) - info.fftSize / 2;
}

void PlayerProcessor::beginFrame()
{
	const bool previousWrap = wrapBeforeStart;
	double origin;
	if (positionMode == PositionMode::Manual)
	{
		// Use one fixed host-rate grid for every scrub position. Even the negative
		// priming frames analyse the same window when the control is stationary.
		sourceAnchor = hostAnchor = 0.0;
		const double centre = std::round(positionControl.load() * getSampleLength() / sourceRatio);
		origin = centre - info.fftSize / 2;
		position = toSourcePosition(centre);
		wrapBeforeStart = !loop.isEmpty() && position >= loop.getStart();
	}
	else
	{
		origin = advancePlayback();
		// A direction change after the attack stays inside the sustain loop.
		if (!loop.isEmpty() && primingFrames == 0 && inputClock.step < 0.0
		    && toSourcePosition(origin + info.fftSize / 2) >= loop.getStart())
			wrapBeforeStart = true;
	}

	info.inputDelta = info.frameIndex == 0 ? 0.0 : origin - info.inputPosition;
	info.inputPosition = origin;
	if (sourceRatio != 1.0)
		return readConvertedWindow(info.frameIndex == 0 || previousWrap != wrapBeforeStart);

	for (int c = 0; c < channels; ++c)
	{
		readSampleWindow(c);
		analyseChannel(c);
	}
}

void Processor::beginFrame()
{
	if (needsHostInput())
		return analyseInputRing(head);

	for (int c = 0; c < channels; ++c)
	{
		FloatVectorOperations::clear(transform.real(c), info.numBins);
		FloatVectorOperations::clear(transform.imag(c), info.numBins);
	}
}

void Processor::analyseInputRing(int start)
{
	const int first = info.fftSize - start;
	for (int c = 0; c < channels; ++c)
	{
		const auto* src = input.getReadPointer(c);
		FloatVectorOperations::multiply(transform.time(), src + start, analysis, first);
		if (start > 0)
			FloatVectorOperations::multiply(transform.time() + first, src, analysis.getData() + first, start);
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

	if (needsHostInput())
	{
		remaining = info.hopSize;
		info.inputDelta = info.outputDelta = info.hopSize;
		info.inputPosition += info.inputDelta;
		info.outputPosition += info.outputDelta;
	}
	else
	{
		FloatVectorOperations::add(weights.getData() + head, weightTable.getData() + skip, first);
		if (head > 0)
			FloatVectorOperations::add(weights, weightTable.getData() + first, head);
		// A centred grid need not have an origin at zero. Drain only the
		// audible suffix of the hop straddling zero.
		remaining = jmax(0, outputHop - skip);
	}
	++info.frameIndex;
}
}}}
