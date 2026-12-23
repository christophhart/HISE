namespace hise
{
struct ProjectSnobTests : public juce::UnitTest
{
	ProjectSnobTests() : UnitTest("Project SNOB factory", "scriptnode") {}

	struct MixedSlots : public snex::ExternalDataHolder
	{
		using Type = snex::ExternalData::DataType;

		int getNumDataObjects(Type type) const override { return type == Type::Table ? 2 : 1; }
		Table* getTable(int i) override { return &tables[i]; }
		SliderPackData* getSliderPack(int) override { return &pack; }
		MultiChannelAudioBuffer* getAudioFile(int) override { return &audio; }
		FilterDataObject* getFilterData(int) override { return &filter; }
		SimpleRingBuffer* getDisplayBuffer(int) override { return &display; }
		bool removeDataObject(Type, int) override { return false; }

		SampleLookupTable tables[2];
		SliderPackData pack;
		MultiChannelAudioBuffer audio;
		FilterDataObject filter;
		SimpleRingBuffer display;
	};

	void runTest() override
	{
		using namespace scriptnode;
		using namespace scriptnode::dll;

		/** Setup: A mono parameterized node with mixed external data and no project DLL.
		 *  Scenario: Snapshot a file, delete it, then create two nodes from separate factories.
		 *  Expected: Metadata is accessible without instantiation, and DSP state is instance-local.
		 */
		beginTest("Project snapshot and independent SNOB instances");
		const String code = R"snex(
SNEX_NODE(ProjectProbe);
static constexpr int NumTables = 2;
static constexpr int NumSliderPacks = 1;
static constexpr int NumAudioFiles = 1;
static constexpr int NumFilters = 1;
static constexpr int NumDisplayBuffers = 1;
int received = 0;
float lastSlider = 0.0f;
double level = 0.0;
void setParameter0(double value) { level = value; }
void prepare(PrepareSpecs ps) {}
void reset() {}
void setExternalData(const ExternalData& ed, int index)
{
	if (ed.dataType == 0 && index == 0) received += 1;
	if (ed.dataType == 0 && index == 1) received += 2;
	if (ed.dataType == 1 && index == 0 && ed.numSamples > 0)
	{
		block sliders;
		ed.referBlockTo(sliders, 0);
		lastSlider = sliders[ed.numSamples - 1];
	}
	if (ed.dataType == 2 && index == 0) received += 4;
	if (ed.dataType == 3 && index == 0) received += 8;
	if (ed.dataType == 4 && index == 0) received += 16;
}
void process(ProcessData<1>& pd) {}
void processFrame(span<float, 1>& frame) { frame[0] = (float)level + (float)received + lastSlider; }
)snex";
		TemporaryFile temp(".snob");
		const auto file = temp.getFile();
		const auto id = file.getFileNameWithoutExtension();
		using Object = snex::SnexCallableObjectBase;
		auto cd = Object::CreateData().withParameters(StringArray { "Level" });
		cd.url.first = "ProjectProbe";
		cd.url.second.uri = file.getSiblingFile("ProjectProbe.snex").getFullPathName();
		cd.context = Object::CreateData::Context::ScriptnodeCallbacks;
		cd.numChannels = 1;
		auto provider = std::make_unique<snex::SnexSession::RawStringProvider>(code, cd.getUri(),
		                                                                    Identifier("ProjectProbe"));
		snex::cppgen::SnexCppConverter converter(cd, std::move(provider));
		auto [result, bytes] = converter.createSnob();
		expect(result.wasOk(), result.toMessageWithLocation());
		if (!result.wasOk())
			return;

		std::vector<SnobCollection::Entry> entries;
		expect(file.replaceWithText("invalid artifact"));
		expect(addProjectSnob(file, entries).failed());
		expect(entries.empty());
		expect(file.replaceWithData(bytes.getData(), bytes.getSize()));
		auto added = addProjectSnob(file, entries);
		expect(added.wasOk(), added.getErrorMessage());
		if (added.failed())
			return;
		expect(file.deleteFile());

		SnobCollection::Ptr snapshot = new SnobCollection(std::move(entries));
		ProjectNodeFactory first(nullptr, snapshot), second(nullptr, snapshot);
		snapshot = nullptr;
		expectEquals(first.getNumDllNodes(), 0);
		expectEquals(first.getNumNodes(), 1);
		expectEquals(first.getId(0), id);
		expectEquals(first.getHash(0), second.getHash(0));
		MixedSlots slots;
		SliderPackData replacement;
		expect(!first.isThirdPartyNode(0));
		expect(first.getId(1).isEmpty());

		OpaqueNode a, b;
		const bool okA = first.initOpaqueNode(&a, 0, false);
		const bool okB = second.initOpaqueNode(&b, 0, false);
		expect(okA, first.getInitError());
		expect(okB, second.getInitError());
		if (!okA || !okB)
			return;
		ExternalData::forEachType([&](ExternalData::DataType type)
		{
			expectEquals(first.getNumDataObjects(0, (int)type), slots.getNumDataObjects(type));
			expectEquals(a.getNumDataSlots(type), slots.getNumDataObjects(type));
		});
		ParameterDataList parameters;
		a.createParameters(parameters);
		expectEquals(parameters.size(), 1);
		if (parameters.size() != 1)
			return;

		parameters[0].callback.call(0.75);
		OpaqueNode::MonoFrame frame = { 0.0f };
		a.processFrame(frame);
		expectWithinAbsoluteError(frame[0], 0.75f, 0.001f);

		/** Setup: Two tables and one slot of each other type.
		 *  Scenario: Bind all slots, then redirect slider pack zero to a differently sized buffer.
		 *  Expected: Type-local indices reach the callback and only the first instance changes.
		 */
		beginTest("Mixed external data and slider pack redirection");
		slots.pack.setNumSliders(8);
		slots.pack.setValue(7, 0.125f);
		a.initExternalData(&slots);
		a.processFrame(frame);
		expectWithinAbsoluteError(frame[0], 31.875f, 0.001f);

		replacement.setNumSliders(3);
		replacement.setValue(2, 0.5f);
		{
			SimpleReadWriteLock::ScopedWriteLock lock(replacement.getDataLock());
			a.setExternalData(ExternalData(&replacement, 0), 0);
		}
		a.processFrame(frame);
		expectWithinAbsoluteError(frame[0], 32.25f, 0.001f);
		first.deinitOpaqueNode(&a);
		expect(!a.ownsSnexNode());
		b.processFrame(frame);
		expectWithinAbsoluteError(frame[0], 0.0f, 0.001f);
		second.deinitOpaqueNode(&b);

		/** Setup: A local SNOB and a disk snapshot with the same ID plus another disk node.
		 *  Scenario: Construct one factory with the local overlay and another without it.
		 *  Expected: Only the first shadows the duplicate and keeps the local bytes alive.
		 */
		beginTest("Network-local SNOB shadows only the matching disk entry");
		std::vector<SnobCollection::Entry> localEntries;
		auto loaded = BackendDllManager::addProjectSnob(id, cd.getUri(), std::move(bytes), localEntries);
		expect(loaded.wasOk(), loaded.getErrorMessage());
		if (loaded.failed()) return;
		const int localHash = localEntries.front().hash;
		const int diskHash = localHash ^ 1;
		SnobCollection::Ptr disk = new SnobCollection({ { id, {}, diskHash, {} }, { "Other", {}, 0, {} } });
		SnobCollection::Ptr local = new SnobCollection(std::move(localEntries));
		ProjectNodeFactory overlay(nullptr, disk, local), sibling(nullptr, disk);
		local = nullptr;
		expectEquals(overlay.getNumNodes(), 2);
		expectEquals(overlay.getId(0), id);
		expectEquals(overlay.getHash(0), localHash);
		expectEquals(overlay.getId(1), String("Other"));
		expectEquals(sibling.getHash(0), diskHash);
		OpaqueNode embedded;
		if (overlay.initOpaqueNode(&embedded, 0, false)) overlay.deinitOpaqueNode(&embedded);
		else expect(false, overlay.getInitError());
	}
};

static ProjectSnobTests projectSnobTests;
}
