namespace hise
{
struct AnalysisStorageTests : public juce::UnitTest
{
	AnalysisStorageTests() : UnitTest("analysis_storage_tests", "node_tests") {}

	using Buffer = MultiChannelAudioBuffer;
	using View = Buffer::AnalysisView;
	using Layout = Buffer::AnalysisLayout;

	struct Regions
	{
		static constexpr int AnalysisIndex = 99;
		static constexpr int ProcessingBufferSize = 32;
		static constexpr bool IsSegmented = true;
		struct Peak { int offset = 0; float level = 0.0f; };
		SNEX_ANALYSER_NODE(Peak);
		Writer result;
	};

	template <int Key, int Policy, int Limit = -1, int Tail = 0> struct Measure
	{
		static constexpr int AnalysisIndex = Key;
		static constexpr int ProcessingBufferSize = Limit;
		static constexpr int AnalysisTailSize = Tail;
		static constexpr int StoragePolicy = Policy;
		static constexpr bool IsSegmented = false;
		SNEX_ANALYSER_NODE(int);
		Writer result;
		Array<int> lengths;
		Array<double> rates;
		int callbacks = 0, resets = 0, failLength = -1, remaining = 0;
		bool metadataOnly = false, clean = true;

		void setExternalData(const snex::ExternalData& ed, int index)
		{
			++callbacks;
			remaining = ed.numSamples;
			rates.add(ed.sampleRate);
			result.setExternalData(ed, index);
			result.getData().setSize(1);
			if (result.getData().size() != 1 || remaining == failLength)
				return result.fail();

			result.getCurrentElement() = remaining;
			if (metadataOnly)
				result.flushElements();
		}

		void prepare(snex::Types::PrepareSpecs ps)
		{
			clean &= ps.blockSize == (Limit == -1 ? remaining : Limit) && ps.sampleRate == rates.getLast();
		}

		void process(snex::Types::ProcessDataDyn& d)
		{
			lengths.add(d.getNumSamples());
			clean &= d.getNumEvents() == 0;
			for (int c = 0; c < d.getNumChannels(); ++c)
			{
				for (auto& sample : d[c])
				{
					clean &= sample == (remaining == 0 ? 0.0f : 1.0f);
					sample = -1.0f;
				}
			}

			if (remaining > 0 && (remaining -= d.getNumSamples()) == 0)
				result.flushElements();
		}

		void reset()
		{
			++resets;
			result.flushAnalysis();
		}
	};

	using Prerequisite = Measure<4, Buffer::Temporary>;
	struct Consumer : Measure<5, Buffer::Persistent>
	{
		scriptnode::sample_analysis::processor<Prerequisite> dependencies;
		Prerequisite::Reader input;

		void setExternalData(const snex::ExternalData& ed, int index)
		{
			dependencies.setExternalData(ed, index);
			input.setExternalData(ed, index);
			metadataOnly = true;
			Measure::setExternalData(ed, index);
			if (!input.isValid() || input.getData().size() != 1 || input.getData()[0] != ed.numSamples)
				result.fail();
		}
	};

	/** Setup: Destructive stereo, whole-file and metadata-only children sharing one processor.
	 *  Scenario: Repeat a hit, invalidate one key and rerun over a short range.
	 *  Expected: Exact chunking, cleared tails and selective execution without modifying the source.
	 */
	void testProcessor()
	{
		using namespace scriptnode::sample_analysis;
		using Chunks = Measure<1, Resident, 512, 600>;
		using Whole = Measure<2, Persistent, -1, 1000>;
		using Meta = Measure<3, Persistent>;
		processor<Chunks, Whole, Meta, Consumer> p;
		auto& [chunks, whole, meta, consumer] = p.objects;
		meta.metadataOnly = true;
		Buffer buffer;
		AudioSampleBuffer audio(2, 1000);
		for (int c = 0; c < 2; ++c)
			std::fill_n(audio.getWritePointer(c), 1000, 1.0f);

		buffer.loadBuffer(audio, 48000.0);
		const snex::ExternalData ed(&buffer, 0);
		p.setExternalData(ed, 7);
		expect(p.lastError == Scope::None);
		expect(chunks.clean && chunks.lengths == Array<int>({ 512, 488, 512, 88 }));
		expect(whole.clean && whole.lengths == Array<int>({ 1000, 1000 }));
		expect(meta.resets == 1 && meta.lengths.isEmpty());
		expect(buffer.getBuffer().getSample(1, 999) == 1.0f);
		p.setExternalData(ed, 7);
		expect(chunks.callbacks == 1 && meta.callbacks == 1 && std::get<0>(consumer.dependencies.objects).callbacks == 1);
		{
			SimpleReadWriteLock::ScopedWriteLock lock(buffer.getDataLock());
			expect(!ed.hasAnalysisData(4, Prerequisite::Writer::layout));
			expect(ed.hasAnalysisData(5, Consumer::Writer::layout));
			ed.clearAnalysisData(3);
		}
		p.setExternalData(ed, 7);
		expect(meta.callbacks == 2 && chunks.callbacks == 1);
		buffer.setRange({ 0, 32 });
		p.setExternalData(snex::ExternalData(&buffer, 0), 7);
		expect(chunks.callbacks == 2 && chunks.lengths[4] == 32 && chunks.clean);
	}

	/** Setup: A temporary and a resident value alongside segmented and empty persistent entries.
	 *  Scenario: Round-trip a bounded stream, corrupt it, truncate it and attempt stale replays.
	 *  Expected: Only intact persistent entries become visible, and invalidation prevents replay.
	 */
	void testStreams()
	{
		const Layout flat { 4, 4, 0 };
		const Layout segmented { 16, 16, 1 };
		alignas(16) const float samples[] = { 0.125f, 0.25f, 0.5f, 1.0f };
		const int32 offsets[] = { 0, 0, 1 };
		MemoryOutputStream output;
		{
			Buffer source;
			SimpleReadWriteLock::ScopedWriteLock lock(source.getDataLock());
			Buffer::AnalysisScope scope;
			expect(source.beginAnalysis(scope, nullptr));
			expect(source.storeAnalysisData(1, Buffer::Temporary, flat, {}));
			expect(source.storeAnalysisData(2, Buffer::Resident, flat, {}));
			expect(!source.getAnalysisData()->hasPersistentChanges());
			expect(source.storeAnalysisData(3, Buffer::Persistent, segmented, { samples, offsets, 1, 2 }));
			expect(source.storeAnalysisData(4, Buffer::Persistent, flat, {}));
			expect(source.getAnalysisData()->hasPersistentChanges());
			expect(source.getAnalysisData()->writeToStream(output));
		}

		Buffer target;
		SimpleReadWriteLock::ScopedWriteLock lock(target.getDataLock());
		auto restore = [&](const void* data, size_t size)
		{
			MemoryInputStream input(data, size, false);
			return target.restoreAnalysisData(input);
		};
		const auto n = output.getDataSize();
		if (n < 80)
		{
			expect(false, "Missing persistent snapshot");
			return;
		}

		for (size_t size = 0; size < n; ++size)
			expect(!restore(output.getData(), size) && target.getAnalysisData() == nullptr);

		for (auto index : { 0, 4, 8, 16, 20, 24, 28, 32, 36, 44, 48, (int)n - 1 })
		{
			MemoryBlock corrupt(output.getData(), n);
			static_cast<uint8*>(corrupt.getData())[index] ^= 0x7f;
			expect(!restore(corrupt.getData(), n) && target.getAnalysisData() == nullptr);
		}

		expect(restore(output.getData(), n));
		auto cache = target.getAnalysisData();
		if (cache == nullptr)
			return;

		View result;
		expect(!cache->hasPersistentChanges());
		expect(!cache->lookup(1, flat, result) && !cache->lookup(2, flat, result));
		expect(cache->lookup(3, segmented, result));
		expect(result.numSegments == 2 && result.offsets != nullptr && result.offsets[1] == 0);
		expect(result.elements != nullptr && (uintptr_t)result.elements % 16 == 0
		       && memcmp(samples, result.elements, sizeof(samples)) == 0);
		expect(cache->lookup(4, flat, result) && result.numElements == 0);
		target.clearAnalysisData(3);
		expect(cache->hasPersistentChanges());
		expect(!restore(output.getData(), n) && !cache->lookup(3, segmented, result));
		target.clearAllAnalysisData();
		expect(!restore(output.getData(), n) && !cache->lookup(4, flat, result));

		Buffer fresh;
		SimpleReadWriteLock::ScopedWriteLock freshLock(fresh.getDataLock());
		fresh.clearAnalysisData(3);
		MemoryInputStream stale(output.getData(), n, false);
		expect(!fresh.restoreAnalysisData(stale) && fresh.getAnalysisData() == nullptr);
	}

	/** Setup: A host buffer and a borrowed ExternalData descriptor under the audio write lock.
	 *  Scenario: Publish, replace, query and invalidate flat and segmented records.
	 *  Expected: Only complete compatible entries are visible, independent of producer memory.
	 */
	void runTest() override
	{
		beginTest("Persistent stream validation, policy filtering and invalidation");
		testStreams();
		beginTest("Whole file, metadata, chunking, dependencies and silent tail");
		testProcessor();
		Buffer buffer;
		const snex::ExternalData ed(&buffer, 0);
		const Layout flat { 4, 4, 0 };
		const Layout segmented { 16, 16, 1 };
		View result;
		{
			SimpleReadWriteLock::ScopedWriteLock lock(buffer.getDataLock());
			beginTest("Missing reads and clears do not allocate");
			ed.clearAnalysisData(1);
			ed.clearAllAnalysisData();
			expect(!ed.lookupAnalysisData(1, flat, result));
			expect(buffer.getAnalysisData() == nullptr);
			expect(!snex::ExternalData().storeAnalysisData(1, Buffer::Persistent, flat, {}));

			beginTest("Flat, empty and aliased replacement");
			float value = 0.5f;
			expect(ed.storeAnalysisData(1, Buffer::Resident, flat, { &value, nullptr, 1, 0 }));
			value = 1.0f;
			expect(ed.lookupAnalysisData(1, flat, result));
			expect(result.elements != nullptr && *static_cast<const float*>(result.elements) == 0.5f);
			expect(ed.storeAnalysisData(1, Buffer::Resident, flat, result));
			expect(!ed.lookupAnalysisData(1, { 8, 8, 0 }, result));
			expect(result.elements == nullptr && result.numElements == 0);
			expect(!ed.hasAnalysisData(1, { 4, 2, 0 }));
			expect(!ed.hasAnalysisData(1, { 4, 4, 1 }));
			expect(ed.storeAnalysisData(1, Buffer::Persistent, flat, {}));
			expect(ed.lookupAnalysisData(1, flat, result));
			expect(result.elements == nullptr && result.offsets == nullptr && result.numElements == 0);

			beginTest("Aligned records and an empty middle segment");
			alignas(16) float values[20] = {};
			values[19] = 0.75f;
			int32 offsets[] = { 0, 3, 3, 5 };
			const View source { values, offsets, 5, 3 };
			expect(ed.storeAnalysisData(2, Buffer::Persistent, segmented, source));
			values[19] = 0.0f;
			offsets[2] = 2;
			expect(ed.lookupAnalysisData(2, segmented, result));
			expect(result.elements != nullptr && reinterpret_cast<uintptr_t>(result.elements) % 16 == 0);
			expect(result.numSegments == 3 && result.numElements == 5);
			expect(result.offsets != nullptr && result.offsets[1] == 3 && result.offsets[2] == 3);

			beginTest("Malformed replacements preserve the previous entry");
			expect(!ed.storeAnalysisData(2, Buffer::Persistent, segmented, source)); // Decreasing offsets.
			offsets[2] = 3;
			offsets[0] = 1;
			expect(!ed.storeAnalysisData(2, Buffer::Persistent, segmented, source));
			offsets[0] = 0;
			offsets[3] = 4;
			expect(!ed.storeAnalysisData(2, Buffer::Persistent, segmented, source));
			offsets[3] = 5;
			expect(!ed.storeAnalysisData(2, -1, segmented, source));
			expect(!ed.storeAnalysisData(2, Buffer::Resident, { 16, 3, 1 }, source));
			expect(!ed.storeAnalysisData(2, Buffer::Resident, { 12, 8, 1 }, source));
			expect(!ed.storeAnalysisData(2, Buffer::Resident, { 32, 32, 1 }, source));
			expect(!ed.storeAnalysisData(2, Buffer::Resident, flat, source));
			expect(!ed.storeAnalysisData(2, Buffer::Resident, flat, { nullptr, nullptr, 1, 0 }));
			expect(!ed.storeAnalysisData(2, Buffer::Resident, flat, { values, nullptr, -1, 0 }));
			expect(!ed.storeAnalysisData(2, Buffer::Resident, flat, { values, nullptr, INT_MAX, 0 }));
			expect(!ed.storeAnalysisData(2, Buffer::Resident, segmented, { values, offsets, 5, INT_MAX }));
			expect(ed.lookupAnalysisData(2, segmented, result));
			expect(result.elements != nullptr && static_cast<const float*>(result.elements)[19] == 0.75f);

			beginTest("Zero segments, selective and full invalidation");
			expect(ed.storeAnalysisData(3, Buffer::Resident, segmented, { nullptr, offsets, 0, 0 }));
			expect(ed.lookupAnalysisData(3, segmented, result));
			expect(result.numSegments == 0 && result.offsets != nullptr && result.offsets[0] == 0);
			ed.clearAnalysisData(2);
			expect(!ed.hasAnalysisData(2, segmented) && ed.hasAnalysisData(1, flat));
			ed.clearAllAnalysisData();
			expect(!ed.hasAnalysisData(1, flat) && !ed.hasAnalysisData(3, segmented));
			expect(ed.storeAnalysisData(1, Buffer::Resident, flat, {}));
		}

		beginTest("Typed record writer, borrowed segments and discard on overflow");
		{
			SimpleReadWriteLock::ScopedWriteLock lock(buffer.getDataLock());
			Regions regions;
			auto& writer = regions.result;
			scriptnode::sample_analysis::Reader<Regions> reader;
			static_assert(std::is_same_v<Regions::Reader, decltype(reader)>);
			Buffer::AnalysisScope frame;
			expect(buffer.beginAnalysis(frame, nullptr));
			frame.key = Regions::AnalysisIndex;
			frame.layout = Regions::Writer::layout;
			frame.accepting = true;
			writer.setExternalData(ed, 7);
			writer.getData().setSize(2);
			writer.setNumSegments(3);
			writer.getCurrentElement().offset = 10;
			writer.flushElements();
			writer.flushSegment();
			writer.flushSegment();
			writer.getCurrentElement().offset = 11;
			writer.flushElements();
			writer.flushSegment();
			writer.flushAnalysis();
			writer.flushAnalysis();
			expect(frame.requested && !ed.hasAnalysisData(frame.key, frame.layout));
			expect(ed.storeAnalysisData(frame.key, frame.policy, frame.layout, frame.request));
			reader.setExternalData(ed, 7);
			expect(reader.isValid() && reader.getNumSegments() == 3 && reader.getData().size() == 2);
			expect(reader.getSegment(-1).size() == 0 && reader.getSegment(3).size() == 0);
			expect(reader.getSegment(1).size() == 0 && reader.getSegment(2)[0].offset == 11);
			reader.setExternalData({}, 0);
			expect(!reader.isValid() && reader.getData().size() == 0 && reader.getNumSegments() == 0);
			frame.detachWriter();
			frame.accepting = true;
			writer.setExternalData(ed, 7);
			writer.flushElements(2);
			writer.getCurrentElement().offset = 123;
			expect(frame.error == Buffer::AnalysisScope::InvalidOutput && !frame.requested);
			expect(writer.getData()[1].offset == 11);
		}

		beginTest("Nested scopes inherit a unique XYZ sample and propagate fatal failure");
		auto& zones = buffer.getXYZItems();
		zones.add(Buffer::XYZItem());
		for (int i = 0; i < 3; ++i)
		{
			Buffer::XYZItem zone;
			zone.data = new Buffer::SampleReference();
			zone.data->buffer.setSize(1, i == 0 ? 0 : 7 + i);
			zone.data->sampleRate = i == 1 ? 44100.0 : 48000.0;
			zones.add(zone);
			zones.add(zone);
		}

		auto xyz = ed;
		xyz.isXYZAudioData = 1;
		xyz.numSamples = zones.size();
		xyz.data = zones.begin();
		using Sources = scriptnode::sample_analysis::Sources;
		using Scope = Buffer::AnalysisScope;
		{
			Sources outer;
			outer.start(xyz);
			expect(outer.next());
			expect(!outer.file.isXYZ() && outer.file.numSamples == 8 && outer.file.sampleRate == 44100.0);
			outer.frame.key = 40;
			{
				Sources nested;
				nested.start(outer.file);
				expect(nested.next());
				nested.frame.key = 41;
				expect(nested.file.storeAnalysisData(41, Buffer::Temporary, flat, {}));
				expect(nested.file.storeAnalysisData(42, Buffer::Resident, flat, {}));
			}
			expect(buffer.getAnalysisScope() == &outer.frame && outer.frame.key == 40);
			expect(outer.file.hasAnalysisData(41, flat));
			expect(outer.next());
			expect(outer.file.numSamples == 9 && outer.file.sampleRate == 48000.0);
			auto first = zones.getReference(3).data->getAnalysisData();
			expect(first != nullptr && !first->lookup(41, flat, result) && first->lookup(42, flat, result));
			expect(!outer.file.hasAnalysisData(42, flat));
			expect(!outer.next());
		}
		{
			Sources outer;
			outer.start(xyz);
			expect(outer.next());
			{
				Sources nested;
				nested.start(outer.file);
				expect(nested.next());
				nested.frame.fail(Scope::Producer);
			}
			expect(!outer.next() && outer.frame.error == Scope::Producer);
		}
		expect(buffer.getAnalysisScope() == nullptr);

		beginTest("Fatal dependency failure stops XYZ without rolling back completed sources");
		for (auto& zone : zones)
		{
			if (zone.data != nullptr && zone.data->buffer.getNumSamples() > 0)
				std::fill_n(zone.data->buffer.getWritePointer(0), zone.data->buffer.getNumSamples(), 1.0f);
		}
		Buffer::XYZItem finalZone;
		finalZone.data = new Buffer::SampleReference();
		finalZone.data->buffer.setSize(1, 10);
		std::fill_n(finalZone.data->buffer.getWritePointer(0), 10, 1.0f);
		finalZone.data->sampleRate = 96000.0;
		zones.add(finalZone);
		xyz.numSamples = zones.size();
		xyz.data = zones.begin();
		scriptnode::sample_analysis::processor<Consumer, Measure<6, Buffer::Resident>> processor;
		auto& [consumer, sibling] = processor.objects;
		auto& dependency = std::get<0>(consumer.dependencies.objects);
		dependency.failLength = 9;
		processor.setExternalData(xyz, 0);
		expect(processor.lastError == Scope::Producer && dependency.callbacks == 2 && sibling.callbacks == 1);
		expect(zones.getReference(3).data->getAnalysisData()->lookup(5, Consumer::Writer::layout, result));
		expect(!zones.getReference(5).data->getAnalysisData()->lookup(5, Consumer::Writer::layout, result));
		expect(finalZone.data->getAnalysisData() == nullptr);
		dependency.failLength = -1;
		processor.setExternalData(xyz, 0);
		expect(processor.lastError == Scope::None && dependency.callbacks == 4 && sibling.callbacks == 3);
		expect(sibling.rates == Array<double>({ 44100.0, 48000.0, 96000.0 }));

		beginTest("One event selects audio and multiple borrowed readers, including misses and contention");
		for (auto& zone : zones)
		{
			zone.rrGroup = 1;
			zone.keyRange = { 60, 61 };
			zone.veloRange = { 0, 128 };
			zone.root = 60;
		}
		zones.getReference(3).keyRange = { 61, 62 };
		const HiseEvent hit(HiseEvent::Type::NoteOn, 61, 127);
		const HiseEvent miss(HiseEvent::Type::NoteOn, 62, 127);
		snex::StereoSample sample;
		Consumer::Reader length;
		Measure<6, Buffer::Resident>::Reader other;
		{
			scriptnode::DataTryReadLock read(xyz);
			expect((bool)read && xyz.getStereoSample(sample, hit));
			length.referTo(sample);
			other.referTo(sample);
			expect(length.isValid() && other.isValid());
			expect(length.getData().size() == 1 && length.getData()[0] == 8);
			expect(sample.analysisData == zones.getReference(3).data->getAnalysisData());
			expect(!xyz.getStereoSample(sample, miss));
			length.referTo(sample);
			expect(!length.isValid() && sample.isEmpty() && sample.analysisData == nullptr);
		}
		{
			SimpleReadWriteLock::ScopedWriteLock lock(buffer.getDataLock());
			Buffer::AnalysisScope selected;
			expect(buffer.beginAnalysis(selected, zones.getReference(3).data.get()));
			buffer.clearAnalysisData(5);
			selected.close();
			bool blocked = false;
			std::thread contender([&]() { blocked = !xyz.getStereoSample(sample, hit); });
			contender.join();
			expect(blocked && sample.isEmpty() && sample.analysisData == nullptr);
		}
		{
			scriptnode::DataTryReadLock read(xyz);
			expect((bool)read && xyz.getStereoSample(sample, hit));
			length.referTo(sample);
			other.referTo(sample);
			expect(!length.isValid() && other.isValid() && !sample.isEmpty());
		}

		beginTest("Audio replacement invalidates the previous cache");
		AudioSampleBuffer audio(1, 8);
		audio.clear();
		buffer.loadBuffer(audio, 48000.0);
		const snex::ExternalData replacement(&buffer, 0);
		SimpleReadWriteLock::ScopedReadLock lock(buffer.getDataLock());
		expect(!replacement.hasAnalysisData(1, flat));
	}
};

static AnalysisStorageTests analysisStorageTests;
}
