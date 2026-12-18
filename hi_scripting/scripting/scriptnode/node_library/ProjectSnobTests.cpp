namespace hise
{
struct ProjectSnobTests : public juce::UnitTest
{
	ProjectSnobTests() : UnitTest("Project SNOB factory", "scriptnode") {}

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
double level = 0.0;
void setParameter0(double value) { level = value; }
void prepare(PrepareSpecs ps) {}
void reset() {}
void setExternalData(const ExternalData& data, int index) {}
void process(ProcessData<1>& pd) {}
void processFrame(span<float, 1>& frame) { frame[0] = (float)level; }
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
		expectEquals(first.getNumDataObjects(0, (int)ExternalData::DataType::Table), 2);
		expectEquals(first.getNumDataObjects(0, (int)ExternalData::DataType::SliderPack), 1);
		expect(!first.isThirdPartyNode(0));
		expect(first.getId(1).isEmpty());

		OpaqueNode a, b;
		const bool okA = first.initOpaqueNode(&a, 0, false);
		const bool okB = second.initOpaqueNode(&b, 0, false);
		expect(okA, first.getInitError());
		expect(okB, second.getInitError());
		if (!okA || !okB)
			return;
		expectEquals(a.getNumDataSlots(ExternalData::DataType::Table), 2);
		expectEquals(a.getNumDataSlots(ExternalData::DataType::SliderPack), 1);
		ParameterDataList parameters;
		a.createParameters(parameters);
		expectEquals(parameters.size(), 1);
		if (parameters.size() != 1)
			return;

		parameters[0].callback.call(0.75);
		OpaqueNode::MonoFrame frame = { 0.0f };
		a.processFrame(frame);
		expectWithinAbsoluteError(frame[0], 0.75f, 0.001f);
		first.deinitOpaqueNode(&a);
		expect(!a.ownsSnexNode());
		b.processFrame(frame);
		expectWithinAbsoluteError(frame[0], 0.0f, 0.001f);
		second.deinitOpaqueNode(&b);
	}
};

static ProjectSnobTests projectSnobTests;
}
