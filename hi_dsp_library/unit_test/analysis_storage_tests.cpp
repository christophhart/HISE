namespace hise
{
struct AnalysisStorageTests : public juce::UnitTest
{
	AnalysisStorageTests() : UnitTest("analysis_storage_tests", "node_tests") {}

	using Buffer = MultiChannelAudioBuffer;
	using View = Buffer::AnalysisView;
	using Layout = Buffer::AnalysisLayout;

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
