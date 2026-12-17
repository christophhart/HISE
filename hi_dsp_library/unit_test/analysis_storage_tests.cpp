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

	/** Setup: A host buffer and a borrowed ExternalData descriptor under the audio write lock.
	 *  Scenario: Publish, replace, query and invalidate flat and segmented records.
	 *  Expected: Only complete compatible entries are visible, independent of producer memory.
	 */
	void runTest() override
	{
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
