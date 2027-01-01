/*  ===========================================================================
*   This file is part of HISE. Copyright 2026 Christoph Hart
*   HISE is free software: you can redistribute it and/or modify it under the
*   terms of the GNU General Public License as published by the Free Software
*   Foundation, either version 3 of the License, or (at your option) any later version.
*   HISE is distributed without any warranty, including the implied warranty of
*   merchantability or fitness for a particular purpose. See https://www.gnu.org/licenses/.
*   Commercial licences for using HISE in a closed source project are available
*   on request at https://www.hartinstruments.net/hise/.
*   HISE is based on JUCE, which must also be licensed for commercial applications.
*   ===========================================================================
*/
namespace snex
{
namespace jit
{
static void testLibraryBlocks(FilterableUnitTest& test)
{
	/** Setup: Named and implicit libraries beside graph, parameter and inactive library blocks.
	 *  Scenario: Extract active blocks after conditional selection and macro substitution.
	 *  Expected: Types stay distinct, names remain literal and indices refer to the original document.
	 */
	const String code = "#if 0\n#lib <Inactive>\nignored\n#endlib\n#endif\n"
		"#lib <filters> // helper\n#define FACTOR 4\n#if 1\nusing Drive = FACTOR * input;\n#endif\n#endlib\n"
		"#graph\nnode\n#endgraph\n#parameters\nparams\n#endparameters\n"
		"#lib\nimport filters;\n#endlib // entry\nint value = 0;\n";
	Preprocessor pp(code);
	pp.setCurrentFileName("analog.snexlib");
	String processed;
	try
	{
		processed = pp.process();
	}
	catch (ParserHelpers::Error& e)
	{
		test.expect(false, e.errorMessage);
		return;
	}
	test.expect(processed.contains("int value") && !processed.contains("#lib") && !processed.contains("Drive")
	            && !processed.contains("import filters"));
	test.expect(pp.blocksFound.size() == 4);
	if (pp.blocksFound.size() == 4)
	{
		const auto& named = pp.blocksFound[0];
		const auto& graph = pp.blocksFound[1];
		const auto& params = pp.blocksFound[2];
		const auto& entry = pp.blocksFound[3];
		test.expect(named.library && !named.parameters && named.name == "filters");
		test.expect(named.header == code.indexOf("#lib <filters>"));
		test.expect(named.source.trim() == "using Drive = 4 * input;");
		test.expect(named.originalIndices.size() == named.source.length() + 1);
		const auto index = named.source.indexOf("input");
		test.expect(index >= 0 && named.originalIndices[index] == code.indexOf("input"));
		test.expect(named.originalIndices.getLast() == code.indexOf(named.header, "#endlib"));
		test.expect(!graph.library && !graph.parameters && params.parameters && !params.library);
		test.expect(entry.library && !entry.parameters && entry.name.isEmpty() && entry.source.trim() == "import filters;");
		const auto masked = pp.sourceWithoutGraphs();
		test.expect(masked.length() == code.length() && !masked.contains("#graph") && masked.contains("#lib <filters>"));
	}

	/** Setup: Malformed boundaries in active and inactive source.
	 *  Scenario: Mix library, graph, parameter and conditional delimiters.
	 *  Expected: The preprocessor rejects each malformed structure before DSL parsing.
	 */
	for (auto invalid : { "#lib\n", "#endlib\n", "#lib\n#endgraph\n", "#parameters\n#endlib\n",
	                      "#graph\n#endlib\n", "#lib\n#endparameters\n", "#lib <9bad>\n#endlib\n",
	                      "#lib\n#endlib extra\n", "#lib\n#graph\n#endgraph\n#endlib\n",
	                      "#parameters\n#lib\n#endlib\n#endparameters\n", "#lib\n#if 1\n#endlib\n#endif\n",
	                      "#if 0\n#lib\n#lib\n#endlib\n#endlib\n#endif\n" })
	{
		bool rejected = false;
		try
		{
			Preprocessor(invalid).process();
		}
		catch (ParserHelpers::Error&)
		{
			rejected = true;
		}
		test.expect(rejected, invalid);
	}
}

static void testLibraryExpansion(FilterableUnitTest& test)
{
	/** Setup: Two versions share a private template. The caller shadows both the argument and a helper.
	 *  Scenario: Compare a local template with imports and add unused exports, including an invalid property.
	 *  Expected: Equivalent networks, lexical argument binding and no additional template expansions.
	 */
	using Graph = scriptnode::dsl::Compiler;
	scriptnode::metadata::Catalogue catalogue;
	test.expect(scriptnode::metadata::Catalogue::createBuiltin(catalogue).wasOk());
	SourceLibraries::Files files;
	auto compile = [&](const String& code, bool valid = true, bool live = false)
	{
		Graph::Input input;
		input.graphId = "Main";
		input.origin.uri = "Main.snex";
		input.source = code;
		input.enableCableProbes = live;
		SourceLibraries::Provider::Ptr provider = new SourceLibraries::Provider("Project", files);
		auto output = SourceLibraries::processGraph(provider, input, catalogue, false);

		if (valid)
		{
			for (const auto& error : output.errors)
				test.expect(false, error.uri + ": " + error.errorMessage);

			test.expect(output.network.isValid(), code);
		}
		else
			test.expect(!output.errors.isEmpty() && !output.network.isValid(), code);

		return output;
	};

	const String body = "using Helper = core.gain; template Pair<T> = Helper -> T;";
	const String call = "using Target = math.add; export Pair<Target> -> Pair<math.clear>;";
	auto local = compile(body + call);
	files["tone.snexlib"] = "#lib\n" + body + "using Target = math.abs; export Pair;\n#endlib\n";
	const String consumer = "import tone; using Helper = math.clear; " + call;
	auto imported = compile(consumer);
	test.expect(local.network.isEquivalentTo(imported.network));
	test.expect(local.templateExpansions == 2 && imported.templateExpansions == 2);

	/** Setup: Two calls to the same imported template, after the temporary provider has gone away.
	 *  Scenario: Resolve both consumer offsets from the expanded model.
	 *  Expected: Distinct uses point to the same original library declaration.
	 */
	Graph::LibrarySymbol::Ptr pair;
	for (int offset : { consumer.indexOf("Pair<"), consumer.lastIndexOf("Pair<") })
	{
		const auto& uses = imported.model.libraryUses;
		auto found = std::find_if(uses.begin(), uses.end(), [offset](const Graph::Bindings::Use& use)
		{
			return use.range.getStart() == offset && use.spelling == "Pair";
		});
		test.expect(found != uses.end() && found->target != nullptr);
		if (found == uses.end() || !found->target) continue;
		test.expect(found->target->location.uri == "tone.snexlib");
		test.expect(!pair || pair == found->target);
		pair = found->target;
	}
	files["tone.snexlib"] = "#lib\n" + body + "export Pair;\n"
		"template Bad<T> = core.gain[Typo:1] -> T; export Bad; template Loop<T> = Loop<T>; export Loop;\n#endlib\n";
	auto unused = compile(consumer);
	test.expect(unused.templateExpansions == 2 && unused.network.isEquivalentTo(local.network));
	auto bad = compile("import tone; export Bad<math.clear>;", false);
	test.expect(!bad.errors.isEmpty() && bad.errors[0].uri == "tone.snexlib" && bad.errors[0].line == 3);
	compile("import tone; export Loop<math.clear>;", false);
	files["bad.snexlib"] = "#lib\ndefine @one = math.clear;\n#endlib\n";
	compile("import bad; export empty;", false);

	/** Setup: A component has a parameter connected to its local gain node.
	 *  Scenario: Place the component twice and compare the complete XML with the local definition.
	 *  Expected: Distinct node IDs, identical parameter connections and no edits into the library.
	 */
	const String component = "using Voice { Graph:core.gain[@level, Gain:-3]; "
		"Parameters:{ Volume <=> @level.Gain; }; };";
	const String placements = "define @left = Voice; define @right = Voice; export @left -> @right;";
	files["voices.snexlib"] = "#lib\n" + component + " export Voice;\n#endlib\n";
	auto repeated = compile("import voices; " + placements);
	auto inlineVoice = compile(component + placements);
	test.expect(repeated.network.isEquivalentTo(inlineVoice.network));
	test.expect(repeated.sourceMap.bindings.empty());
	test.expect(!inlineVoice.sourceMap.bindings.empty());

	/** Setup: Two named placements of a component with an inline control and a probe.
	 *  Scenario: Compile the consumer for the live editor and again without instrumentation.
	 *  Expected: The same library marker reports two concrete placements, absent in production.
	 */
	files["levels.snexlib"] = "#lib\nusing Level { Graph:math.mul[@m]; "
		"Parameters:{ Mix => { *= 0.5 } => ? => @m; }; }; export Level;\n#endlib\n";
	const String observed = "import levels; export { Graph:levels::Level[@left] -> levels::Level[@right]; "
		"Parameters:{ Left => @left.Mix; Right => @right.Mix; }; };";
	auto live = compile(observed, true, true);
	test.expectEquals((int)live.probes.size(), 2);
	StringArray ids;
	for (const auto& probe : live.probes)
	{
		test.expectEquals(probe.location.uri, String("levels.snexlib"));
		test.expectEquals(probe.location.charIndex, files["levels.snexlib"].indexOfChar('?'));
		ids.add(probe.placementId);
	}
	test.expect(ids.contains("left") && ids.contains("right"), ids.joinIntoString(", "));
	test.expect(compile(observed).probes.empty());

	/** Setup: Two placements of a library template assign Gain to different concrete nodes.
	 *  Scenario: Only Right lacks Gain. Exercise inline IDs, aliases and named instance definitions.
	 *  Expected: The library property is primary and the stack names only the failing invocation.
	 */
	const String level = "#lib\ntemplate Level<T> = T[Gain:-3]; export Level;\n#endlib\n";
	files["levels.snexlib"] = level;
	for (const String code : {
		String("import levels; export Level<core.gain>[@Left] -> Level<math.clear>[@Right];"),
		String("import levels; using Left = Level<core.gain>; using Right = Level<math.clear>; export Left -> Right;"),
		String("import levels; define @Left = Level<core.gain>; define @Right = Level<math.clear>; "
		       "export @Left -> @Right;") })
	{
		auto result = compile(code, false);
		test.expect(result.templateExpansions == 2 && result.errors.size() == 1);
		if (result.errors.isEmpty()) continue;
		const auto& error = result.errors[0];
		test.expect(error.uri == "levels.snexlib" && error.charIndex == level.indexOf("Gain:")
		            && error.errorMessage.contains("Gain"), error.errorMessage);
		bool right = false;
		for (const auto& frame : error.callstack)
		{
			test.expect(frame.first != "Left");
			if (frame.first == "Right" && frame.second.uri == "Main.snex"
			    && frame.second.charIndex == code.lastIndexOf("Level<")) right = true;
		}
		test.expect(right, code);
	}

	/** Setup: Two releases with identical template spellings, one explicit replacement and one forward.
	 *  Scenario: Compile side by side, then overwrite the newer template in place.
	 *  Expected: Distinct bodies, preserved private scope and fresh results for the same pin.
	 */
	files["mylib.1.5.0.snexlib"] = "#lib\ntemplate myNodeT<T> = core.gain -> T; using myNode = myNodeT<math.add>;"
		" using meter = math.abs; export myNode; export meter; template Twin<T> = math.add -> T; export Twin;\n#endlib\n";
	files["mylib.1.5.1.snexlib"] = "#lib\nimport :1.5.0 as previous; using myNode = previous::myNodeT<math.clear>;"
		" export previous::*; export myNode; template Twin<T> = math.clear -> T; export Twin;\n#endlib\n";
	const String pins = "import mylib:1.5.0 as old; import mylib:1.5.1 as current; ";
	auto stages = compile(pins + "export old::myNode -> current::myNode -> current::meter;");
	test.expect(stages.templateExpansions == 2);
	compile(pins + "export old::myNodeT<math.clear>;", false);
	const String twins = pins + "export old::Twin<math.abs> -> current::Twin<math.abs>;";
	auto before = compile(twins);
	auto& text = files["mylib.1.5.1.snexlib"];
	text = text.replace("math.clear -> T", "math.add -> T");
	auto after = compile(twins);
	test.expect(!before.network.isEquivalentTo(after.network));
}

static void testLibraryComposition(FilterableUnitTest& test)
{
	/** Setup: Two versions share private declarations and a private block. A sibling and a
	 *  direct pin reach the same earlier release.
	 *  Scenario: Replace Stage, forward the old namespace and explicitly publish a private template.
	 *  Expected: Repeated paths share objects. Earlier references and private access stay lexical.
	 */
	using Graph = scriptnode::dsl::Compiler;
	scriptnode::metadata::Catalogue catalogue;
	test.expect(scriptnode::metadata::Catalogue::createBuiltin(catalogue).wasOk());
	SourceLibraries::Files files {
		{ "tone.1.0.0.snexlib", "#lib <detail>\nusing Secret = math.clear;\n#endlib\n"
			"#lib\ntemplate Helper<T> = T; using Stage = math.clear; using Chain = Stage;"
			" export Stage; export Chain;\n#endlib\n" },
		{ "tone/tone.1.1.0.snexlib", "#lib <detail>\nimport :1.0.0 as prev; export prev::Secret as Gain;\n#endlib\n"
			"#lib\nimport :1.0.0 as prev; import detail; import sibling; export sibling::*;"
			" export prev::*; export prev as legacy; export prev::Helper as Drive;"
			" using Stage = Gain; export Stage;\n#endlib\n" },
		{ "tone/sibling.snexlib", "#lib\nimport tone:1.0.0 as old; export old::Chain;\n#endlib\n" }
	};
	Graph::Input input;
	input.graphId = "Main";
	input.source = "import tone; import tone:1.0.0 as old; export Stage -> old::Stage -> Chain;";
	SourceLibraries snapshot("P", files);
	auto result = snapshot.bind(input, catalogue);

	for (const auto& error : result.consumer.errors)
		test.expect(false, error.errorMessage);

	if (!result.consumer.publicInterface)
		return;

	test.expect(result.blocks.size() == 5);
	const auto& old = result.blocks.at({ "tone.1.0.0.snexlib", "tone" });
	const auto& latest = result.blocks.at({ "tone/tone.1.1.0.snexlib", "tone" });
	const auto& members = latest.publicInterface->members;
	test.expect(members.at("legacy") == old.publicInterface && !members.count("Helper"));
	test.expect(members.at("Drive") == old.locals.at("Helper") && members.at("Drive")->version == "1.0.0");
	test.expect(members.at("Chain") == old.locals.at("Chain") && members.at("Stage") != old.locals.at("Stage"));
	const auto body = files.at("tone.1.0.0.snexlib").indexOf("Stage; export");
	test.expect(std::any_of(old.uses.begin(), old.uses.end(), [&](const Graph::Bindings::Use& use)
	{
		return use.range.getStart() == body && use.target == old.locals.at("Stage");
	}));
	test.expect(!snapshot.isStale(result.dependencies, SourceLibraries("P", files)));
	files["tone/sibling.snexlib"] << "// replacement\n";
	test.expect(snapshot.isStale(result.dependencies, SourceLibraries("P", files)));

	/** Setup: Modify only the requesting source or one transitive dependency.
	 *  Scenario: Attempt downstream access, remove a matching block and form a genuine version cycle.
	 *  Expected: No friend leakage or fallback. Report the ordered cycle at its closing edge.
	 */
	auto reject = [&](const String& code, const String& reason)
	{
		input.source = code;
		auto bad = SourceLibraries("P", files).bind(input, catalogue);
		const auto& errors = bad.consumer.errors;
		test.expect(!errors.isEmpty() && errors[0].errorMessage.contains(reason),
		            errors.isEmpty() ? code : errors[0].errorMessage);
	};
	reject("import tone; export tone::legacy::Helper;", "No public member");
	reject("import :1.0.0 as old; export empty;", "versioned library");
	files["tone/sibling.snexlib"] = "#lib\nimport tone:1.0.0 as old; export old::Helper;\n#endlib\n";
	reject("import tone; export empty;", "No public member");
	files.erase("tone/sibling.snexlib");
	files["tone.1.0.0.snexlib"] = "#lib\n#endlib\n";
	reject("import tone; export empty;", "Missing #lib block detail");
	files["tone.1.0.0.snexlib"] = "#lib\nimport :1.1.0 as next;\n#endlib\n";
	reject("import tone; export empty;", "tone/tone.1.1.0.snexlib#tone -> tone.1.0.0.snexlib#tone -> tone/");
	files["tone/tone.1.1.0.snexlib"] = "#lib\nusing Secret = math.clear;\n#endlib\n";
	files["tone.1.0.0.snexlib"] = "#lib\nimport tone as latest; export latest::Secret;\n#endlib\n";
	reject("import tone:1.0.0; export empty;", "No public member");
	files["tone.1.0.0.snexlib"] = "#lib\nimport tone:1.1.0::Secret as Gain; export Gain;\n#endlib\n";
	input.source = "import tone:1.0.0; export Gain;";
	auto named = SourceLibraries("P", files).bind(input, catalogue);
	test.expect(named.consumer.publicInterface != nullptr);
	test.expect(named.imports.size() == 2 && named.imports[1].request.range.getStart() == 12);

	files["other.snexlib"] = "#lib\nusing Gain = math.tanh; export Gain;\n#endlib\n";
	files["both.snexlib"] = "#lib\nimport tone:1.0.0; import other; export tone::*; export other::*;\n#endlib\n";
	reject("import both; export empty;", "Ambiguous Gain");
}

static void testLibraryBinding(FilterableUnitTest& test)
{
	/** Setup: Two active blocks in a versioned memory source, including a private declaration and
	 *  an unused recursive template which cannot be instantiated.
	 *  Scenario: Supply the helper's interface to the entry, then bind a consumer against the entry.
	 *  Expected: Original references survive forwarding and shadowing. No expansion or DSP is needed.
	 */
	using Graph = scriptnode::dsl::Compiler;
	using Scope = Graph::LibrarySymbol::Scope;
	const String text = "// header\n#lib <filters>\n#if 0\nignored\n#endif\n"
		"using Secret = math.clear; using Drive = Secret; template Never<T> = Never<T>; export Drive; export Never;\n"
		"#endlib\n#lib\nimport filters as impl; export impl as shaping; export impl::*;\n#endlib\n";
	SourceLibraries::Provider::Ptr provider = new SourceLibraries::Provider("fixture", {
		{ "analog.1.5.0.snexlib", text }, { "dup.snexlib", "#lib\n#endlib\n#lib <dup>\n#endlib\n" },
		{ "bad.snexlib", "#lib <other>\n#endlib\n" }, { "invalid.snexlib", "#lib\n" }
	});
	auto snapshot = provider->getOrCreate();
	SourceLibraries::Dependencies deps;
	auto load = [&](const String& name) { return snapshot->readBlocks(snapshot->select(deps, {}, name)); };

	for (auto id : { "dup", "bad", "invalid" })
	{
		auto bad = load(id);
		test.expect(bad.blocks.empty() && !bad.errors.isEmpty(), id);
	}

	auto doc = load("analog");
	test.expect(doc.errors.isEmpty() && doc.blocks.count("analog") && doc.blocks.count("filters"));

	if (!doc.blocks.count("analog") || !doc.blocks.count("filters"))
		return;

	auto check = [&](const Graph::Bindings& result)
	{
		for (const auto& error : result.errors)
			test.expect(false, error.errorMessage);

		return result.publicInterface != nullptr;
	};

	namespace meta = scriptnode::metadata;
	meta::Catalogue catalogue;
	test.expect(meta::Catalogue::createBuiltin(catalogue).wasOk());
	auto filters = Graph::bind(doc.blocks.at("filters"), {}, catalogue, true);

	if (!check(filters))
		return;

	test.expect(filters.publicInterface->declaration.getStart() == text.indexOf("filters"));
	auto drive = filters.locals.at("Drive");
	test.expect(drive->location.uri == "analog.1.5.0.snexlib" && drive->block == "filters");
	test.expect(drive->declaration == Range<int>(text.indexOf("Drive"), text.indexOf("Drive") + 5));
	test.expect(!filters.uses.empty() && filters.uses.front().target == filters.locals.at("Secret"));
	test.expect(!filters.publicInterface->members.count("Secret"));
	auto entry = Graph::bind(doc.blocks.at("analog"), { { "filters", filters.publicInterface } }, catalogue, true);

	if (!check(entry))
		return;

	test.expect(entry.publicInterface->declaration.getStart() == text.indexOf("#lib\n"));
	test.expect(entry.publicInterface->members.at("Drive") == drive);
	test.expect(entry.publicInterface->members.at("shaping") == filters.publicInterface);
	test.expect(entry.publicInterface->members.count("Never") && !entry.publicInterface->members.count("Secret"));
	Scope scope { { "analog", entry.publicInterface }, { "analog:1.5.0", entry.publicInterface },
	              { "same", filters.publicInterface } };
	auto bind = [&](const String& code, bool library = false, const Graph::Definitions* nodes = nullptr)
	{
		Graph::Input input;
		input.source = code;
		input.graphId = "Main";
		input.origin.uri = "Main.snex";
		input.origin.charIndex = 17;
		input.available = nodes;
		return Graph::bind(input, scope, catalogue, library);
	};

	/** Setup: Empty, builtin and caller-extended catalogues.
	 *  Scenario: Bind the same path before and after registration, and check wrapper eligibility.
	 *  Expected: Wrappers require catalogue records. Local names still take priority without metadata.
	 */
	meta::Catalogue custom;
	Graph::Input factory;
	factory.graphId = "Factories";
	factory.source = "using Stage = test.stage; export Stage;";
	auto absent = Graph::bind(factory, {}, custom, true);
	test.expect(absent.errors.size() == 1 && absent.errors[0].charIndex == factory.source.indexOf("test.stage")
	            && absent.errors[0].errorMessage.contains("test.stage"));
	meta::Node node;
	node.factoryPath = "test.stage";
	test.expect(custom.add(node).wasOk());
	check(Graph::bind(factory, {}, custom, true));
	test.expect(!Graph::bind(factory, {}, catalogue, true).errors.isEmpty());
	factory.source = "export oversample<4>:empty;";
	test.expect(!Graph::bind(factory, {}, custom, false).errors.isEmpty());
	check(Graph::bind(factory, {}, catalogue, false));
	check(bind("export wrap.oversample<4>:math.clear;"));
	test.expect(!bind("export wrap.fix:math.clear;").errors.isEmpty());
	factory.source = "using oversample = empty; export frame<2>:oversample;";
	test.expect(!Graph::bind(factory, {}, meta::Catalogue(), false).errors.isEmpty());
	check(Graph::bind(factory, {}, catalogue, false));
	factory.source = "using oversample = empty; export oversample;";
	check(Graph::bind(factory, {}, meta::Catalogue(), false));
	check(bind("template Ratio<Target> = control.pma => Target.FreqRatio; export Ratio;", true));

	/** Setup: A vendor package collides with core and the host registers an extra factory root.
	 *  Scenario: Mix both namespace separators, alias the package, and try to shadow native roots.
	 *  Expected: Either spelling selects the same object. Only an unreserved alias exposes the package.
	 */
	auto vendor = bind("using gain = math.tanh; export gain;", true);

	if (!check(vendor))
		return;

	scope["core"] = vendor.publicInterface;
	for (auto bad : { "import core; export core::gain -> core.gain;", "import analog as core; export empty;",
	                  "import analog as hise; export empty;", "import core.gain as G; export G;",
	                  "import analog::shaping as math; export empty;", "import analog as fx; export empty;" })
	{
		auto rejected = bind(bad);
		test.expect(!rejected.errors.isEmpty() && rejected.errors[0].errorMessage.contains("Reserved namespace"), bad);
	}

	test.expect(!bind("import analog as a; export a as core;", true).errors.isEmpty());
	factory.source = "import analog as test; export empty;";
	test.expect(!Graph::bind(factory, scope, custom, false).errors.isEmpty());
	check(Graph::bind(factory, scope, meta::Catalogue(), false));
	const String alias = "import core as vendorCore; "
	                     "export vendorCore.gain -> vendorCore::gain -> core.gain -> core::gain;";
	auto recovered = bind(alias);

	if (check(recovered))
	{
		const auto gain = vendor.locals.at("gain");
		test.expect(recovered.uses.size() == 4 && recovered.uses[2].target == gain && recovered.uses[3].target == gain);
	}

	check(bind("import analog.shaping as f; export f.Drive -> f::Drive;"));
	check(bind("import analog; export analog.shaping::Drive -> analog::shaping.Drive;"));
	check(bind("import analog as a; export a.shaping.*; export a.Drive as Sat;", true));
	check(bind("import analog:1.5.0.Drive as D; export D;"));
	test.expect(!bind("export control.pma => @target::Gain;").errors.isEmpty());
	test.expect(!bind("template Bad<T> = control.pma => T::Gain; export Bad;", true).errors.isEmpty());
	factory.source = "export core.gain -> math.tanh;";
	auto dotted = Graph::compile(factory, catalogue);
	factory.source = "export core::gain -> math::tanh;";
	auto qualified = Graph::compile(factory, catalogue);
	test.expect(dotted.errors.isEmpty() && qualified.errors.isEmpty() && dotted.network.isValid()
	            && dotted.network.isEquivalentTo(qualified.network));

	const String code = "import analog; import same; export Drive -> analog :: Drive -> analog.shaping.Drive;";
	auto graph = bind(code);

	if (check(graph))
	{
		int references = 0;

		for (const auto& use : graph.uses)
		{
			if (use.target != drive)
				continue;

			++references;
			const auto spelling = code.substring(use.range.getStart() - 17, use.range.getEnd() - 17);
			test.expect(spelling.removeCharacters(" ") == use.spelling, spelling);
		}

		test.expect(references == 3);
	}

	auto constants = bind("const value Gain = 2; using Invert = { 1.0 - input }; export *;", true);

	if (check(constants))
	{
		scope["values"] = constants.publicInterface;
		auto formula = bind("import values as v; export { Graph: v::Invert -> { input * v.Gain }; };");

		if (check(formula))
		{
			StringArray names;
			for (const auto& use : formula.uses)
				names.add(use.spelling);

			test.expect(names.contains("v.Gain") && formula.uses.back().target == constants.locals.at("Gain"),
			            names.joinIntoString(", "));
		}
	}

	check(bind("import analog:1.5.0 as a; export a::Drive;"));
	check(bind("import analog::shaping as f; export f::Drive;"));
	check(bind("import analog::Drive as D; export D;"));
	check(bind("import analog::Drive; export Drive;"));
	auto local = bind("import analog; using Drive = math.tanh; export Drive -> analog::Drive;");

	if (check(local))
	{
		test.expect(local.uses.size() == 3 && local.uses[1].target == local.locals.at("Drive"));
		test.expect(local.uses.back().target == drive);
	}

	auto forwarded = bind("import analog; import same; using Only = core.gain; export *;", true);

	if (check(forwarded))
		test.expect(forwarded.publicInterface->members.size() == 1 && forwarded.publicInterface->members.count("Only"));

	/** Setup: Separate declarations with the same spelling and a colliding wrapped node.
	 *  Scenario: Reverse the import order, isolate aliases, and override wildcard exports.
	 *  Expected: Only actual ambiguous uses fail; missing imports point to the directive.
	 */
	auto other = bind("using Drive = math.clear; export Drive;", true);

	if (!check(other))
		return;

	scope["other"] = other.publicInterface;
	for (String prefix : { "import analog; import other; ", "import other; import analog; " })
	{
		check(bind(prefix + "export analog::Drive;"));
		auto ambiguous = bind(prefix + "export Drive;");
		test.expect(ambiguous.errors.size() == 1 && ambiguous.errors[0].charIndex == 17 + prefix.length() + 7
		            && ambiguous.errors[0].errorMessage.contains("analog::Drive, other::Drive"));
	}

	auto missing = bind("import absent; export math.clear;");
	test.expect(missing.errors.size() == 1 && missing.errors[0].charIndex == 24);

	for (auto bad : { "import analog as a; export Drive;", "import analog as a; export analog::Drive;",
	                  "import analog::Drive; export analog::Drive;", "import analog; export analog::Secret;",
	                  "import analog::Drive as D; export Drive;", "import analog:1.5; export Drive;",
	                  "import analog; export analog::shaping::Secret;", "import analog; export impl::Drive;" })
		test.expect(!bind(bad).errors.isEmpty(), bad);

	const String both = "import analog as a; import other as b; export a::*; export b::*;";
	test.expect(!bind(both, true).errors.isEmpty());
	auto resolved = bind(both + " export a::Drive; export b::Drive as Clean;", true);

	if (check(resolved))
	{
		test.expect(resolved.publicInterface->members.at("Drive") == drive);
		test.expect(resolved.publicInterface->members.at("Clean") == other.locals.at("Drive"));
	}

	check(bind("import analog as a; import same as s; export a::*; export s::*;", true));
	Graph::Definitions nodes;
	nodes["analog"].factoryPath = "project.analog";
	auto wrapped = bind("import analog; export analog -> math.clear;", false, &nodes);

	if (check(wrapped))
		test.expect(!wrapped.uses.empty() && !wrapped.uses.back().target->isNamespace);
}
}
}
