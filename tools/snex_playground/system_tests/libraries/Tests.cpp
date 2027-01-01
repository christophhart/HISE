namespace libraries
{
using Library = jit::SourceLibraries;

/** Setup: Two separately installed releases with identical private class and member names.
 *  Scenario: Mix an old pin with latest, then exercise several specializations and sibling instances.
 *  Expected: Distinct counters follow their own input history and release-specific multiplier.
 */
template <int Scale> struct Counter
{
	int total = 0;
	int tick(int x) { total += x; return total * Scale; }
};

int versions(int x)
{
	Counter<1> old;
	Counter<2> latest;
	const int first = old.tick(x);
	return first + latest.tick(x + 1) + old.tick(1);
}

int specializations(int x)
{
	Counter<1> a, c;
	Counter<4> b;
	const int first = a.tick(x);
	return first + b.tick(x) + c.tick(2) + a.tick(1);
}

int accumulate(int x)
{
	static Counter<2> counter;
	if (x == 0)
		counter.total = 0;
	return counter.tick(x);
}

/** Setup: An imported and a local graph describing the same two-node signal path.
 *  Scenario: Drive native nodes from the lowered network and compare with handwritten SNEX.
 *  Expected: Both graph trees agree and each output is x / 2 + 0.25.
 */
void graph(SystemTests& suite)
{
	using Graph = scriptnode::dsl::Compiler;
	const String body = "using Mix = math.mul[Value:0.5] -> math.add[Value:0.25];";
	Library::Files files;
	files["levels.snexlib"] = "#lib\n" + body + " export Mix;\n#endlib\n";
	Library::Provider::Ptr provider = new Library::Provider("Project", files);
	scriptnode::metadata::Catalogue catalogue;
	auto status = scriptnode::metadata::Catalogue::createBuiltin(catalogue);
	auto compile = [&](const String& source)
	{
		Graph::Input input;
		input.graphId = "Parity";
		input.origin.uri = "Parity.snex";
		input.source = source;
		return Library::processGraph(provider, input, catalogue, false);
	};
	auto local = compile(body + " export Mix;");
	auto imported = compile("import levels; export Mix;");
	auto nodes = imported.network.getChild(0).getChildWithName("Nodes").getChild(0).getChildWithName("Nodes");
	const String code = R"snex(#include <math>
math::mul<1> gain;
math::add<1> offset;
float test(float x)
{
	span<float, 2> frame = { 0.0f };
	frame[0] = x;
	gain.setParameter<0>(0.5);
	offset.setParameter<0>(0.25);
	gain.processFrame(frame);
	offset.processFrame(frame);
	return frame[0];
}
)snex";
	suite.runCases("libraries/graph_equivalence", {}, 2, {}, [&](const String& replay, auto a, auto b, int count)
	{
		suite.expect(status.wasOk() && local.errors.isEmpty() && imported.errors.isEmpty(), replay);
		suite.expect(local.network.isEquivalentTo(imported.network), replay + " graph mismatch");
		suite.expect(nodes.getNumChildren() == 2 && nodes.getChild(0)["FactoryPath"] == "math.mul"
		             && nodes.getChild(1)["FactoryPath"] == "math.add", replay + " graph order");
		auto value = [&](int i) { return (double)nodes.getChild(i).getChildWithName("Parameters").getChild(0)["Value"]; };
		scriptnode::math::mul<1> gain;
		scriptnode::math::add<1> offset;
		gain.setParameter<0>(value(0));
		offset.setParameter<0>(value(1));
		for (float x : { -1.0f, 0.0f, 0.5f, 2.0f })
		{
			span<float, 2> frame = { x, -x };
			gain.processFrame(frame);
			offset.processFrame(frame);
			suite.expectEquals(frame[0], x * 0.5f + 0.25f, replay);
			suite.expectEquals(a.template call<float>(x), frame[0], replay);
			if (count == 2)
				suite.expectEquals(b.template call<float>(x), frame[0], replay);
		}
	}, code);
}

void run(SystemTests& suite)
{
	Library::Files files;
	files["compat.snexlib"] = "#lib\nimport vendor:1.0.0 as old; import vendor as current; "
	                          "export old::Counter as Legacy; export current::Counter as Latest;\n#endlib\n";
	for (int version : { 1, 2 })
	{
		const auto id = String(version);
		files["vendor." + id + ".0.0.snexlib"] = "#include \"v" + id + ".snex\"\n#lib\nimport Counter; "
		                                           "export Counter;\n#endlib\n";
		files["v" + id + ".snex"] = String("template <int NV> struct Counter { SNEX_NODE(Counter); ")
			+ "int total = 0; void reset() { total = 0; } int tick(int x) { total += x; return total * NV * "
			+ id + "; } };\n";
	}
	SystemTests::Coverage coverage;
	coverage.provider = new Library::Provider("Project", files);
	suite.check("libraries/version_isolation", versions, { 1, 0, -2 }, { 7, 3, -5 }, coverage, 0.0,
		"#include <compat>\ncompat::Legacy<1> a; compat::Latest<1> b;\n"
		"int test(int x) { a.reset(); b.reset(); int first = a.tick(x); return first + b.tick(x+1) + a.tick(1); }\n");
	suite.check("libraries/template_specialization", specializations, { 2, -1, 0 }, { 15, -3, 3 }, coverage, 0.0,
		"#include <compat>\ncompat::Legacy<1> a; compat::Legacy<4> b; compat::Legacy<1> c;\n"
		"int test(int x) { a.reset(); b.reset(); c.reset(); int first = a.tick(x); "
		"return first + b.tick(x) + c.tick(2) + a.tick(1); }\n");
	coverage.instantiateMir = true;
	suite.check("libraries/instance_reuse", accumulate, { 0, 3, -1, 0, 4, 0 }, { 0, 6, 4, 0, 8, 0 }, coverage, 0.0,
		"#include <compat>\ncompat::Latest<1> a;\nint test(int x) { if (x == 0) a.reset(); return a.tick(x); }\n");

	/** Setup: Both nesting orders of event and fixed blocks around a library node.
	 *  Scenario: Replay the native wrapper oracle with simultaneous notes, ignored events and short tails.
	 *  Expected: Slicing, timestamp rebasing and independent event counters match the local node.
	 */
	files.clear();
	files["meter.snexlib"] = "#include \"Trace.snex\"\n#lib\nimport Trace; export Trace;\n#endlib\n";
	files["Trace.snex"] = R"snex(template <int NV> struct Trace
{
	SNEX_NODE(Trace);
	int count = 0;
	int last = 0;
	void prepare(PrepareSpecs ps) { count = 0; last = ps.blockSize; }
	void handleHiseEvent(HiseEvent& e) { count += 1; last = e.getTimeStamp(); }
	void process(ProcessData<2>& data)
	{
		int code = count * 1000 + last * 32 + data.getNumSamples();
		for (auto& ch : data)
			for (auto& s : data.toChannelData(ch)) s += (float)code;
	}
};
)snex";
	wrappers::check(suite, "libraries/wrapped_composition", wrappers::nested_slices::test, 0,
		wrappers::Probe::NestedSlices, R"snex(#include <meter>
wrap::fix_block<8, wrap::event<meter::Trace<1>>> fixedOuter;
wrap::event<wrap::fix_block<8, meter::Trace<1>>> eventOuter;
int test(ProcessData<2>& data, PrepareSpecs& ps)
{
	fixedOuter.prepare(ps);
	eventOuter.prepare(ps);
	fixedOuter.process(data);
	eventOuter.process(data);
	return ps.blockSize;
}
)snex", new Library::Provider("Project", files));
	graph(suite);
}
}
