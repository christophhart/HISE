namespace snex::jit
{
#define TEST_CURSOR_KEYWORDS(X) X(graph, "graph")
#define TEST_CURSOR_OPERATORS(X) X(longArrow, "->>")
struct CursorTestTokens : public hise::BaseToken
{
	HISE_TOKEN_VOCABULARY(TEST_CURSOR_KEYWORDS, TEST_CURSOR_OPERATORS)
};
#undef TEST_CURSOR_OPERATORS
#undef TEST_CURSOR_KEYWORDS

struct GraphFoundationTests : public FilterableUnitTest
{
	template <class Index, hise::runtime_target::RuntimeTarget Kind, class Message>
	static constexpr auto targetKind(const hise::runtime_target::indexable_target<Index, Kind, Message>*)
	{
		return Kind;
	}

	struct SparseProbe
	{
		static Identifier getStaticId() { return "sparse_probe"; }
		int lastIndex = -1;
		double lastValue = 0.0;

		template <int P> static void setParameterStatic(void* object, double value)
		{
			auto& probe = *static_cast<SparseProbe*>(object);
			probe.lastIndex = P;
			probe.lastValue = value;
		}

		void createParameters(scriptnode::ParameterDataList& list)
		{
			scriptnode::parameter::data high("High"), low("Low");
			high.setParameterCallbackWithIndex<SparseProbe, 8>(this);
			low.setParameterCallbackWithIndex<SparseProbe, 3>(this);
			list.add(high);
			list.add(low);
		}
	};

	GraphFoundationTests() : FilterableUnitTest("graph_foundation", "snex_integration") {}

	void runTest() override
	{
		if (shouldRunTest("Cable probes"))
		{
			/** Setup: Named sweeps and a source-mapped, disposable cable network.
			 *  Scenario: Compile probes in test and production contexts, then try invalid sweeps.
			 *  Expected: Independent probe records, no production changes and located errors.
			 */
			using Graph = scriptnode::dsl::Compiler;
			scriptnode::metadata::Catalogue catalogue;
			expect(scriptnode::metadata::Catalogue::createBuiltin(catalogue).wasOk());
			Graph::Input input;
			input.graphId = "ProbeGraph";
			input.compileCableTests = true;
			input.source = "const sweep normal {0.0, 0.5, 1.0};\n"
			               "using Inverter = { 1.0 - input };\n"
			               "/** Check gain. */\n"
			               "run normal[sampleRate:44100] => Inverter => ? => {1.0, 0.5, 0.0} ~0.01?;";
			auto result = Graph::compile(input, catalogue);
			for (const auto& issue : result.errors) expect(false, issue.errorMessage);
			expectEquals((int)result.cableTests.size(), 1);
			if (!result.cableTests.empty())
			{
				const auto& test = result.cableTests.front();
				expectEquals(test.sampleRate, 44100.0);
				expectEquals(test.description, String("Check gain."));
				expectEquals((int)test.probes.size(), 2);
				if (test.probes.size() == 2)
				{
					expect(test.probes.front().expected.empty());
					expectEquals((int)test.probes.back().expected.size(), 3);
					expectEquals(test.probes.back().tolerance, 0.01);
					expectEquals(test.probes.back().location.charIndex, input.source.lastIndexOfChar('?'));
				}
				expect(test.network.toXmlString().contains("analyse.cable_probe"));
			}
			input.source = "const sweep normal {0.0, 0.5, 1.0};\n"
			               "const sweep inv {1.0, 0.5, 0.0};\n"
			               "/** Linear crossfade. */\nusing Fade = control.xfader[Mode:Linear];\n"
			               "run normal => Fade => (/** Dry. */ inv? | /** Wet. */ normal?);\n"
			               "run 0.5 => { 1.0 - input } => 0.5? => { $gain -> $db } => -6.02 ~0.01?;\n"
			               "run 500 <=> { 30 .. 18000 $hz -> $ms } => 2?;";
			auto binding = Graph::bind(input, {}, catalogue, true);
			auto library = Graph::expand(input, catalogue, std::move(binding), {}, false);
			for (const auto& issue : library.errors) expect(false, issue.errorMessage);
			expectEquals((int)library.cableTests.size(), 3);
			if (library.cableTests.size() == 3)
			{
				const auto& fade = library.cableTests.front();
				expectEquals(fade.description, String("Linear crossfade."));
				expectEquals((int)fade.probes.size(), 2);
				if (fade.probes.size() == 2)
				{
					expectEquals(fade.probes[0].label, String("Dry."));
					expectEquals(fade.probes[1].label, String("Wet."));
					expectEquals(fade.probes[1].tolerance, 0.001);
				}
				expectEquals((int)library.cableTests[1].probes.size(), 2);
				expect(library.cableTests[1].network.toXmlString().contains("control.converter"));
			}
			for (auto source : { "run {} => ?;", "run {1, 2} => {1}?;", "run 1 => 1 ~-1?;" })
			{
				input.source = source;
				expect(!Graph::compile(input, catalogue).errors.isEmpty());
			}
			input.compileCableTests = false;
			input.source = "export { Graph:math.mul[@m]; Parameters:{ Mix => { *= 0.5 } => ? => @m; }; };";
			auto stripped = Graph::compile(input, catalogue);
			input.enableCableProbes = true;
			auto debug = Graph::compile(input, catalogue);
			for (const auto& issue : debug.errors) expect(false, issue.errorMessage);
			expectEquals((int)debug.probes.size(), 1);
			input.enableCableProbes = false;
			input.source = input.source.replace("? => ", "");
			auto plain = Graph::compile(input, catalogue);
			expect(plain.network.isValid() && plain.network.isEquivalentTo(stripped.network));
		}

		if (shouldRunTest("Library expansion"))
			testLibraryExpansion(*this);

		if (shouldRunTest("Library composition"))
			testLibraryComposition(*this);

		if (shouldRunTest("Library name binding"))
			testLibraryBinding(*this);

		if (shouldRunTest("Library block extraction"))
			testLibraryBlocks(*this);

		if (shouldRunTest("Source library provider"))
		{
			/** Setup: Two diagnostic requests with the same library ID and no project on disk.
			 *  Scenario: Copy a request, then replace the original provider with another project's files.
			 *  Expected: Copies share one snapshot, other projects and standalone requests are isolated.
			 */
			Diagnostics::Source source;
			expect(source.sourceLibraries == nullptr);
			source.sourceLibraries = new SourceLibraries::Provider("P", { { "tone.snexlib", "first" } });
			auto nested = source;
			auto first = source.sourceLibraries->getOrCreate();
			source.sourceLibraries = new SourceLibraries::Provider("Q", { { "tone.snexlib", "second" } });
			auto second = source.sourceLibraries->getOrCreate();
			expect(first != nullptr && second != nullptr && first != second);
			expect(nested.sourceLibraries->getOrCreate() == first);
			nested.sourceLibraries = nullptr;
			source.sourceLibraries = nullptr;

			// The retained snapshots must outlive both provider states.
			if (first && second)
			{
				expectEquals(first->getReferenceCount(), 1);
				expectEquals(second->getReferenceCount(), 1);
				SourceLibraries::Dependencies deps;
				auto target = first->select(deps, {}, "tone");
				expect(first->read(target) && *first->read(target) == "first");
				expect(second->read(target) && *second->read(target) == "second");
				expect(first->isStale(deps, *second));
			}
		}

		if (shouldRunTest("Library F5 result classification"))
		{
			/** Setup: A standalone author entry with no consumer.
			 *  Scenario: Validate, introduce a compilation error, fail assertions, then repair and retry.
			 *  Expected: Only compilation errors request root failure. Assertions carry authored locations.
			 */
			Diagnostics::Source source;
			source.baseLocation.uri = "tone.snexlib";
			auto run = [&](const String& code)
			{
				source.code = code;
				source.sourceLibraries = new SourceLibraries::Provider("Project", { { source.baseLocation.uri, code } });
				return snex::jit::runLibraryTests(source);
			};
			auto valid = run("#lib\nusing Drive = math.tanh; export Drive;\n#endlib\n");
			expect(valid.error.wasOk() && valid.summary.contains("0/0"), valid.error.errorMessage);
			auto broken = run("int n = missing;\n#lib\n#endlib\n");
			expect(broken.error.failed() && !broken.assertionFailed);
			expectEquals(broken.error.uri, source.baseLocation.uri);
			auto observation = run("#lib\nrun 0.0 => { 1.0 - input } => ?;\n#endlib\n");
			expect(observation.error.wasOk() && !observation.assertionFailed && observation.summary.contains("0/0"));
			expect(!observation.issues.isEmpty() && observation.issues.getFirst().errorMessage.contains("probe 1"));
			auto cable = run("#lib\nrun 0.0 => { 1.0 - input } => 0.0?;\n#endlib\n");
			expect(cable.error.failed() && cable.assertionFailed, cable.error.errorMessage);
			expectEquals(cable.error.line, 2);
#if SNEX_INTERPRETER_BACKEND
			const String suite = "#test\nenum unit_tests {\n/** Counter check. */\nfirst };\n"
			                     "void check() { Console.expect(0, unit_tests::first); }\n#endtest\n"
			                     "#lib\n/** Check state. */\nrun check();\nrun 0.0 => { 1.0 - input } => 1.0?;\n#endlib\n";
			auto failed = run(suite);
			expect(failed.assertionFailed && failed.issues.size() == 1, failed.error.errorMessage);
			expect(failed.error.errorMessage.contains("Check state.") && failed.error.errorMessage.contains("Counter check."));
			expectEquals(failed.error.line, 5);
			auto repaired = run(suite.replace("expect(0", "expect(1"));
			expect(repaired.error.wasOk() && repaired.summary.contains("2/2"), repaired.error.errorMessage);
#endif
		}

		if (shouldRunTest("Library test documentation"))
		{
			/** Setup: Method, directive, single transform and bare observation labels in an editor buffer.
			 *  Scenario: Ask for help without compiling tests or constructing a network.
			 *  Expected: Directive wins over method, transform wins over expression, probes are distinct.
			 */
			Diagnostics::Source source;
			source.baseLocation.uri = "tone.snexlib";
			source.code = "#test\n/** Method help. */\nvoid check() {}\nvoid plain() {}\n#endtest\n"
			              "#lib\n/** Transform help. */\nusing Flip = { 1.0 - input };\n"
			              "run check();\n/** Directive help. */\nrun check();\nrun plain();\n"
			              "run 0.0 => Flip => ? => ?;\n#endlib\n";
			source.sourceLibraries = new SourceLibraries::Provider("Project", { { source.baseLocation.uri, source.code } });
			auto report = Diagnostics::createReport(source);
			auto help = [&](int pos) { return report->testHelpAt(pos).second; };
			expectEquals(help(source.code.indexOf("run check")), String("Method help."));
			expectEquals(help(source.code.lastIndexOf("run check") + 5), String("Directive help."));
			expectEquals(help(source.code.indexOf("run plain")), String("plain()"));
			expectEquals(help(source.code.indexOf("run 0")), String("Transform help."));
			expectEquals(help(source.code.indexOfChar('?')), String("Transform help.: ? (probe 1)"));
			expectEquals(help(source.code.lastIndexOfChar('?')), String("Transform help.: ? (probe 2)"));
		}

		if (shouldRunTest("Resolved dependencies survive failed parses"))
		{
			/** Setup: A real project with a graph import, a transitive release and a private include.
			 *  Scenario: Break then repair the deepest dependency without changing the release or graph.
			 *  Expected: Registration precedes parsing, never includes unrelated files and works on retry.
			 */
			TemporaryFile temp;
			const auto root = temp.getFile();
			const auto dir = root.getChildFile("DspNetworks/Libraries");
			expect(dir.createDirectory().wasOk());
			const auto entry = dir.getChildFile("analog.snexlib");
			const auto child = dir.getChildFile("stage.1.0.0.snexlib");
			const auto helper = dir.getChildFile("Helper.snex");
			expect(entry.replaceWithText("#lib\nimport stage; export stage::Drive;\n#endlib\n"));
			expect(child.replaceWithText("#include \"Helper.snex\"\n#lib\nusing Drive = math.tanh; export Drive;\n#endlib\n"));
			expect(dir.getChildFile("unused.snexlib").replaceWithText("#lib\n#endlib\n"));
			scriptnode::metadata::Catalogue catalogue;
			expect(scriptnode::metadata::Catalogue::createBuiltin(catalogue).wasOk());
			for (bool broken : { false, true, false })
			{
				expect(helper.replaceWithText(broken ? "#include \"Missing.snex\"\n" : "struct Helper { int n = 1; };\n"));
				Array<File> watched;
				SourceLibraries::Provider::Ptr provider = new SourceLibraries::Provider(root,
					[&](const File& file) { watched.addIfNotAlreadyThere(file); });
				provider->getOrCreate()->getPublicIds();
				expect(watched.isEmpty());
				scriptnode::dsl::Compiler::Input input;
				input.graphId = "Consumer";
				input.source = "import analog; export analog::Drive;";
				auto result = SourceLibraries::processGraph(provider, input, catalogue, false);
				expect(result.errors.isEmpty() != broken);
				expect(watched.size() == 3 && watched.contains(entry) && watched.contains(child) && watched.contains(helper));
			}
			expect(root.deleteRecursively());
		}

		if (shouldRunTest("Private library editor context"))
		{
			/** Setup: Two releases share a nested implementation. A third has an inactive include.
			 *  Scenario: Open directly, then navigate from a chosen release and edit the private buffer.
			 *  Expected: Direct open has two choices. The selected owner and unsaved code stay request-local.
			 */
			Diagnostics::Source source;
			source.baseLocation.uri = "pkg/private.snex";
			source.code = "int edited = 1;";
			const String entry = "#include \"nested.snex\"\n#lib\n#endlib\n";
			source.sourceLibraries = new SourceLibraries::Provider("Project", {
				{ "pkg/pkg.1.0.0.snexlib", entry }, { "pkg/pkg.2.0.0.snexlib", entry },
				{ "pkg/unused.snexlib", "#if 0\n#include \"private.snex\"\n#endif\n#lib\n#endlib\n" },
				{ "pkg/nested.snex", "#include \"private.snex\"\n" }, { "pkg/private.snex", "int saved = 0;" }
			});
			auto direct = Diagnostics::createReport(source);
			expectEquals(direct->libraryOwners.size(), 2);
			expect(direct->source.libraryOwner.isEmpty());
			source.libraryOwner = "pkg/pkg.1.0.0.snexlib";
			auto selected = Diagnostics::createReport(source);
			expectEquals(selected->source.libraryOwner, source.libraryOwner);
			expect(selected->libraryOwners.isEmpty());
			auto original = source.sourceLibraries->getOrCreate();
			auto current = selected->source.sourceLibraries->getOrCreate();
			auto file = original->libraryRoot(source.baseLocation.uri);
			expect(current->read(file) && *current->read(file) == source.code);
			expect(original->read(file) && *original->read(file) == "int saved = 0;");
			expect(original->resolvePath("../private.snex").isEmpty());
		}

		if (shouldRunTest("Native library declaration origins"))
		{
			/** Setup: The selected release exports a native namespace with a private include.
			 *  Scenario: Look up a namespace and a member after linking the handwritten consumer.
			 *  Expected: The declaration tree still indexes the composed buffer, but both tokens map back.
			 */
			Diagnostics::Source source;
			source.baseLocation.uri = "Consumer.snex";
			source.code = "#include <types>\nutil::Value value;\n";
			source.sourceLibraries = new SourceLibraries::Provider("Project", {
				{ "types.2.0.0.snexlib", "// release\nnamespace util {\n#include \"Value.snex\"\n}\n"
				                            "#lib\nexport namespace util;\n#endlib\n" },
				{ "Value.snex", "struct Value {\n int number = 1;\n};\n" }
			});
			auto result = SourceLibraries::prepareHandwritten(source.sourceLibraries, source.code,
				source.baseLocation, {}, nullptr, false, &source.sourceLines);
			expect(result.wasOk(), result.errorMessage);
			Preprocessor pp(source.code);
			String processed;
			auto report = Diagnostics::prepare(source, pp, processed);
			expect(report->rootScope != nullptr);
			if (!report->rootScope) return;
			int found = 0;
			report->rootScope->forEach([&](const hise::UriLocationTree& item)
			{
				if (item.id == Identifier("util") || item.id == Identifier("number"))
				{
					auto location = item.getTokenLocation();
					UriLocationBuilder::mapSourceLine(location, report->source.sourceLines);
					expectEquals(location.uri, String(item.id == Identifier("util") ? "types.2.0.0.snexlib" : "Value.snex"));
					expectEquals(location.line, 2);
					++found;
				}
				return false;
			});
			expectEquals(found, 2);
		}

		if (shouldRunTest("Source library discovery"))
		{
			/** Setup: Two versions, a private sibling, nested includes and invalid unrelated packages.
			 *  Scenario: Resolve opaque source text and replay lookups against edited snapshots.
			 *  Expected: Exact scope and tuple selection, isolated failures and transitive invalidation.
			 */
			using View = SourceLibraries;
			View::Files files {
				{ "analog/analog.snexlib", "entry" }, { "analog/filters.1.0.0.snexlib", "private" },
				{ "analog/v1/N1.snex", "wrapped" }, { "analog/N2.snex", "helper" },
				{ "mod.1.9.9.snexlib", "old" }, { "mod.1.10.0.snexlib", "new" },
				{ "delay.1.5.snexlib", "bad" }, { "delay.1.0.0.snexlib", "valid" },
				{ "A.snexlib", "" }, { "a.snexlib", "" }, { "mix.snexlib", "" },
				{ "mix.0.0.0.snexlib", "" }, { "dup.1.0.0.snexlib", "" }, { "dup/dup.01.0.0.snexlib", "" }
			};
			View view("P", files);
			View::Dependencies deps, bare, pinned, missing, other;
			auto entry = view.select(deps, {}, "analog");
			expectEquals(entry.path, String("analog/analog.snexlib"));
			expect(entry.version.isEmpty());
			expect(view.select(other, {}, "Analog").error.isNotEmpty());
			expect(view.select(other, {}, "filters").error.isNotEmpty());
			expectEquals(view.select(deps, entry.path, "filters").version, String("1.0.0"));
			auto node = view.include(deps, entry.path, "./v1/N1.snex");
			auto helper = view.include(deps, node.path, "../N2.snex");
			expect(view.read(helper) != nullptr && *view.read(helper) == "helper");
			expect(view.include(other, entry.path, "../../N2.snex").error.isNotEmpty());
			expect(view.include(other, entry.path, "n2.snex").error.isNotEmpty());
			expectEquals(view.select(bare, {}, "mod").version, String("1.10.0"));
			expectEquals(view.select(pinned, {}, "mod", "1.9.9").version, String("1.9.9"));
			expect(view.select(other, {}, "mod", "1.9").error.contains("1.5.0"));
			expect(view.select(other, {}, "mod", "1.9.9.").error.isNotEmpty());
			expect(view.select(missing, {}, "mod", "2.0.0").error.isNotEmpty());
			expect(view.select(other, {}, "delay").error.contains("filename"));
			expect(view.select(other, {}, "mix", "0.0.0").error.contains("Mixed"));
			expect(view.select(other, {}, "dup").error.contains("Duplicate"));
			expect(view.select(other, {}, "a").error.contains("Case collision"));
			expect(view.select(other, {}, "A").error.contains("Case collision"));
			expect(!view.isStale(deps, View("P", files)));
			expect(view.isStale(deps, View("Q", files)));
			files["mod.2.0.0.snexlib"] = "added";
			View added("P", files);
			expect(view.isStale(bare, added) && view.isStale(missing, added));
			expect(!view.isStale(pinned, added) && !view.isStale(deps, added));
			files["analog/N2.snex"] = "edited";
			files["mod.1.9.9.snexlib"] = "NEW";
			View edited("P", files);
			expect(view.isStale(deps, edited) && view.isStale(pinned, edited));
			files["filters.2.0.0.snexlib"] = "public";
			View shadow("P", files);
			expect(shadow.select(other, entry.path, "filters", "2.0.0").error.isNotEmpty());

			/** Setup: A temporary project with a single-file entry and a private implementation.
			 *  Scenario: Relocate it, switch to directory layout and replace source in place.
			 *  Expected: Stable import identity, no linked entries and fresh source text.
			 */
			TemporaryFile temp;
			const auto root = temp.getFile();
			const auto lib = root.getChildFile("P/DspNetworks/Libraries");
			const auto moved = root.getChildFile("Q");
			expect(lib.createDirectory().wasOk());
			auto file = lib.getChildFile("analog.snexlib");
			expect(file.replaceWithText("entry"));
			View::Provider::Ptr provider = new View::Provider(moved);
			auto inherited = provider;
			expect(root.getChildFile("P").copyDirectoryTo(moved));
			const auto& disk = *inherited->getOrCreate();
			expect(provider->getOrCreate() == &disk);
			View::Dependencies saved;
			auto single = disk.select(saved, {}, "analog");
			expectEquals(single.id, entry.id);
			expectEquals(single.path, String("analog.snexlib"));
			expect(disk.read(single) != nullptr && *disk.read(single) == "entry");
			expect(moved.getChildFile("DspNetworks/Libraries/analog.snexlib").replaceWithText("other"));
			expect(disk.isStale(saved, View(moved)));
			expect(lib.getChildFile("analog").createDirectory().wasOk());
			expect(file.moveFileTo(lib.getChildFile(entry.path)));
#if JUCE_MAC || JUCE_LINUX
			expect(lib.createSymbolicLink(lib.getChildFile("loop"), false));
			auto link = lib.getChildFile("analog.1.0.0.snexlib");
			expect(lib.getChildFile(entry.path).createSymbolicLink(link, false));
#endif
			View folder(root.getChildFile("P"));
			expectEquals(folder.select(other, {}, "analog").path, entry.path);
#if JUCE_MAC || JUCE_LINUX
			expect(folder.getIssues().joinIntoString(" ").contains("Skipped symbolic link"));
			expect(lib.getChildFile("loop").deleteFile());
			expect(link.deleteFile());
#endif
			expect(root.deleteRecursively());
		}

#if !HISE_NO_GUI_TOOLS
		if (shouldRunTest("Embedded graph completion"))
		{
			/** Setup: A real SNEX collection with cached and contextual noise before its graph provider.
			 *  Scenario: Query partial expressions, including a member edited while diagnostics are deferred.
			 *  Expected: Exact graph lists and replacement spans, then ordinary SNEX providers outside the block.
			 */
			using Collection = mcl::TokenCollection;
			struct Noise : Collection::Provider
			{
				void addTokens(Collection::List& list) override { list.add(new Collection::Token("cachedNoise")); }
				ContextResult addTokensWithContext(Collection::List& list, const UriLocation&, const String&) override
				{
					list.add(new Collection::Token("contextNoise"));
					return ContextResult::Continue;
				}
			};
			GlobalScope scope;
			CodeDocument doc;
			snex::debug::SnexLanguageManager manager(doc, scope);
			manager.baseLocation.uri = "Completion.snex";
			Collection tokens(mcl::LanguageIds::SNEX);
			tokens.addTokenProvider(new Noise());
			manager.addTokenProviders(&tokens);
			tokens.rebuild();
			auto query = [&](String code, String replacement, bool exclusive = true, bool analyse = false)
			{
				const int index = code.indexOfChar('|');
				code = code.removeCharacters("|");
				doc.replaceAllContent(code);
				if (analyse)
				{
					manager.setReport(Diagnostics::createReport({ code, manager.baseLocation, 2 }));
					if (exclusive) expect(!manager.diagnosticReport->graphs.empty(), "Missing graph model");
				}
				mcl::TextDocument text(doc);
				CodeDocument::Position pos(doc, index);
				auto data = text.createAutocompleteData({ pos.getLineNumber(), pos.getIndexInLine() }, &manager);
				expectEquals(text.getSelectionContent(data.autocompleteSelection), replacement, code);
				if (exclusive && replacement.isEmpty()) expect(data.triggerCompletion, code);
				auto result = tokens.query(manager.createUriLocation(pos), data.tokenBefore);
				expect(result.exclusive == exclusive, code);
				StringArray names;
				for (auto* t : result.tokens) names.add(t->getCodeToInsert(data.input));
				expect(names.contains("contextNoise") != exclusive, code);
				expect(names.contains("cachedNoise") != exclusive, code);
				return names;
			};
			expect(query("#gra|", "#gra").contains("#graph"));
			expect(query("#graph\nexport core.|", {}).contains("gain"));
			expect(query("#graph\nexport core.ga|inTypo;", "gainTypo").contains("gain"));
			expect(query("#graph\nexport core.gain[|]", {}).contains("Smoothing"));
			expect(query("#graph\nexport unknown.|", {}).isEmpty());
			expectEquals(query("#graph\ncontrol.xfader[Mode:|]", {}).joinIntoString(","),
			             String("Switch,Linear,Overlap,Squared,RMS,Cosine,CosineHalf,Harmonics,Threshold"));
			expect(query("#parameters <Test>\nexport { Rate[$h|z]; };", "$hz").contains("$hz"));
			const String before = "#graph\nexport { Graph:core.fix_delay[@d]; Parameters:{ X => @d.";
			const String after = "|; }; };\n#endgraph";
			expect(query(before + after, {}, true, true).contains("DelayTime"));
			expect(query(before + "Del" + after, "Del").contains("DelayTime"));
			expect(query("// shifted\n" + before + "Del" + after, "Del").isEmpty());
			const String helper = "\ntemplate <int NV> struct Filter { SNEX_NODE(Filter);\n"
			                      "template <int P> void setParameter(double value) {} };\n"
			                      "#parameters <Filter>\nexport { Cutoff[20 .. 20000 $hz]; };\n#endparameters";
			expect(query("#graph\nimport Fi|; export empty;\n#endgraph" + helper, "Fi", true, true).contains("Filter"));
			expect(query("#graph\nimport Filter; export Filter[Cu|];\n#endgraph" + helper,
			             "Cu", true, true).contains("Cutoff"));
			auto conversions = query("#graph\n{ $hz ->| }\n#endgraph", {});
			expect(conversions.contains("$ms") && !conversions.contains("$db"));
			query("int ordinary|;", "ordinary", false, true);
		}
		if (shouldRunTest("Graph declaration completion and colours"))
		{
			/** Setup: Named graph declarations and a template in the embedded editor.
			 *  Scenario: Query at partial identifiers, including @ and . replacements.
			 *  Expected: Visible names only, with the same scheme indices as the tokeniser.
			 */
			using T = snex::debug::SnexTokeniser;
			GlobalScope scope;
			CodeDocument doc;
			snex::debug::SnexLanguageManager manager(doc, scope);
			manager.baseLocation.uri = "Names.snex";
			mcl::TokenCollection tokens(mcl::LanguageIds::SNEX);
			manager.addTokenProviders(&tokens);
			const String declarations = "#graph\n.level { NodeColour:0xff112233; };\nusing Drive = core.gain;\n"
			                            "define @funky = Drive;\nconst convert hz2ms { $hz -> $ms };\n";
			auto check = [&](String fragment, String expected, int colour, String replacement)
			{
				auto code = declarations + fragment + "\n#endgraph";
				const int index = code.indexOfChar('|');
				code = code.removeCharacters("|");
				doc.replaceAllContent(code);
				manager.setReport(Diagnostics::createReport({ code, manager.baseLocation, 2 }));
				mcl::TextDocument text(doc);
				CodeDocument::Position pos(doc, index);
				auto data = text.createAutocompleteData({ pos.getLineNumber(), pos.getIndexInLine() }, &manager);
				expectEquals(text.getSelectionContent(data.autocompleteSelection), replacement, fragment);
				if (replacement.isEmpty()) expect(data.triggerCompletion, fragment);
				auto result = tokens.query(manager.createUriLocation(pos), data.tokenBefore);
				expect(result.exclusive, fragment);
				for (auto* token : result.tokens)
					if (token->getCodeToInsert(data.input) == expected)
					{
						expectEquals(token->syntaxColourId, colour, fragment);
						return;
					}
				expect(colour == -1, "Missing " + expected + " in " + fragment);
			};
			check("export @fu|nkTypo;", "@funky", T::graphId, "@funkTypo");
			check("export core.gain[.le|];", ".level", T::graphClass, ".le");
			check("export Dr|;", "Drive", T::tokenType_identifier, "Dr");
			check("template Mix<Signal> = Si|; export @funky;", "Signal", T::tokenType_identifier, "Si");
			check("template Mix<Signal> = Signal; export Si|;", "Signal", -1, "Si");
			check("export control.pma => hz2|;", "hz2ms", T::tokenType_identifier, "hz2");
			check("const |", "operator", T::secondaryKeyword, "");
			check("export { Par| };", "Parameters", T::secondaryKeyword, "Par");
			check("export core.ga|;", "gain", T::secondaryKeyword, "ga");
			check("export core.gain[Sm|];", "Smoothing", T::secondaryKeyword, "Sm");
			check("export { Parameters:{ Rate[$h|]; }; };", "$hz", T::graphUnit, "$h");
		}
		if (shouldRunTest("Embedded DSL folding"))
		{
			/** Setup: Named graph and parameter blocks, a nested brace and ordinary SNEX.
			 *  Scenario: Collapse and reopen the graph while its child is folded.
			 *  Expected: Both directives belong to each fold and adjacent SNEX stays visible.
			 */
			GlobalScope scope;
			CodeDocument doc;
			doc.replaceAllContent("// #graph\n#graph <Test>\nexport {\n Graph:core.gain;\n};\n#endgraph\n"
			                      "int x;\n#parameters <Gain>\nexport { Level[$gain]; };\n#endparameters\n"
			                      "int f() {\n return x;\n}\n");
			snex::debug::SnexLanguageManager manager(doc, scope);
			mcl::FoldableLineRange::Holder holder(doc);
			holder.setRanges(manager.createLineRange(doc));
			expect(holder.getRangeWithStartAtLine(0) == nullptr);
			expect(holder.getRangeWithStartAtLine(10) != nullptr);
			holder.toggleFoldState(2);
			holder.toggleFoldState(1);
			expect(holder.isFolded(2) && holder.isFolded(5) && !holder.isFolded(6));
			holder.toggleFoldState(1);
			expect(!holder.isFolded(2) && holder.isFolded(3) && !holder.isFolded(5));
			holder.toggleFoldState(7);
			expect(holder.isFolded(8) && holder.isFolded(9) && !holder.isFolded(10));
		}
		if (shouldRunTest("Navigate folded graph at EOF"))
		{
			/** Setup: Two folded blocks, the last ending without a trailing newline.
			 *  Scenario: Move down across the first fold, down again at EOF, then back up.
			 *  Expected: The caret visits only visible headers and stays put at EOF.
			 */
			using Document = mcl::TextDocument;
			GlobalScope scope;
			CodeDocument doc;
			doc.replaceAllContent("#parameters <Gain>\nexport {};\n#endparameters\n#graph\nexport empty;\n#endgraph");
			snex::debug::SnexLanguageManager manager(doc, scope);
			Document text(doc);
			auto& folds = text.getFoldableLineRangeHolder();
			folds.setRanges(manager.createLineRange(doc));
			folds.toggleFoldState(0);
			folds.toggleFoldState(3);
			expect(folds.isFolded(doc.getNumLines() - 1));
			Point<int> caret(0, 2);
			text.navigate(caret, Document::Target::character, Document::Direction::forwardRow);
			expect(caret == Point<int>(3, 2));
			text.navigate(caret, Document::Target::character, Document::Direction::forwardRow);
			expect(caret == Point<int>(3, 2));
			text.navigate(caret, Document::Target::character, Document::Direction::backwardRow);
			expect(caret == Point<int>(0, 2));
		}
		if (shouldRunTest("SNEX operator ligatures"))
		{
			/** Setup: A syntax-coloured MCL row and the SNEX language manager.
			 *  Scenario: Paint operators, clip an arrow and split it across styles and baselines.
			 *  Expected: Paths replace complete operators without changing the editable glyphs.
			 */
			using T = snex::debug::SnexTokeniser;
			using Rows = mcl::GlyphArrangementArray;
			GlobalScope scope;
			CodeDocument doc;
			snex::debug::SnexLanguageManager manager(doc, scope);
			expect(manager.getLigatures(T::tokenType_comment) == nullptr);
			expect(manager.getLigatures(T::tokenType_string) == nullptr);
			for (auto text : { "->", "=>", "|=>", "<=>", "!=", "==", "<=", ">=" })
			{
				const int token = String(text).endsWithChar('>') ? (int)T::graphConnection : (int)T::tokenType_operator;
				auto* shapes = manager.getLigatures(token);
				expect(shapes != nullptr);
				if (shapes == nullptr) continue;
				Rows rows;
				rows.set(0, text);
				auto entry = rows.lines[0];
				entry->ensureReadyToPaint(Font(18.0f));
				for (auto& style : entry->tokens) style = token;
				Rows::LigatureRun run { *shapes, {} };
				expectEquals(rows.getGlyphs(0, 20, token, {}, false, &run).getNumGlyphs(), 0, text);
				expect(!run.path.isEmpty(), text);
				if (String(text) == "==" || String(text) == "->")
				{
					const float width = entry->glyphs.getGlyph(1).getRight() - entry->glyphs.getGlyph(0).getLeft();
					const float scale = String(text) == "==" ? 0.9f : 1.0f;
					expectWithinAbsoluteError(run.path.getBounds().getWidth() / width, scale * 17.35f / 20, 0.01f);
				}
				expectEquals(rows.getGlyphs(0, 20, token, {}).getNumGlyphs(), String(text).length(), text);
				if (String(text) != "<=>") continue;
				auto bounds = run.path.getBounds();
				Rows::LigatureRun clipped { *shapes, {} };
				rows.getGlyphs(0, 20, token, { bounds.getRight() - 1, bounds.getRight() }, false, &clipped);
				expect(clipped.path.getBounds() == bounds);
				entry->tokens.set(1, T::tokenType_comment);
				expectEquals(run.append(entry->glyphs, entry->tokens, 0, 20, {}), 0);
				entry->tokens.set(1, token);
				entry->glyphs.getGlyph(1).moveBy(0, 18);
				expectEquals(run.append(entry->glyphs, entry->tokens, 0, 20, {}), 0);
			}
		}
		if (shouldRunTest("Embedded graph highlighting"))
		{
			/** Setup: Mixed SNEX, graph and parameter blocks in a live document.
			 *  Scenario: Start painting inside blocks, jump backwards and edit a directive.
			 *  Expected: DSL colours cover entire tokens, including expressions, only in DSL bodies.
			 */
			using T = snex::debug::SnexTokeniser;
			CodeDocument doc;
			doc.replaceAllContent("/*\n#graph\n*/\nint x;\n  #graph <Effect>\n"
			                      "import Filter;\n@left.Level |=> { int } -> math.add\n#endgraph\nfloat y;\n"
			                      "#parameters <Filter>\nexport { Level[-60..1 $gain]; };\n#endparameters\n");
			T tokeniser(doc);
			auto scheme = tokeniser.getDefaultColourScheme();
			expectEquals(scheme.types[T::graphId].name, String("Graph ID"));
			expectEquals(scheme.types[T::graphUnit].name, String("Graph Unit"));
			expectEquals(scheme.types[T::graphConnection].name, String("Graph Connection"));
			expectEquals(scheme.types[T::secondaryKeyword].name, String("Secondary Keyword"));
			expectEquals(scheme.types[T::graphClass].name, String("Graph Class"));
			auto check = [&](int line, String token, int expected)
			{
				CodeDocument::Iterator it(CodeDocument::Position(doc, line, doc.getLine(line).indexOf(token)));
				auto start = it.getPosition();
				expectEquals(tokeniser.readNextToken(it), expected, token);
				expectEquals(it.getPosition() - start, token.length(), token);
			};
			check(10, "$gain", T::graphUnit);
			check(10, "-60", T::tokenType_integer);
			check(10, "..", T::tokenType_operator);
			check(8, "float", T::tokenType_keyword);
			check(6, "@left", T::graphId);
			check(6, "|=>", T::graphConnection);
			check(6, "->", T::graphConnection);
			check(6, "int", T::tokenType_identifier);
			check(5, "import", T::tokenType_keyword);
			check(3, "int", T::tokenType_keyword);
			doc.deleteSection(CodeDocument::Position(doc, 4, 2).getPosition(),
			                  CodeDocument::Position(doc, 4, 8).getPosition());
			check(6, "int", T::tokenType_keyword);
			doc.insertText(CodeDocument::Position(doc, 4, 2).getPosition(), "#graph");
			check(6, "int", T::tokenType_identifier);
			doc.replaceAllContent("#graph\n| ? => <=> +=\n#endgraph\nptr->value;");
			for (auto op : { "|", "?", "=>", "<=>" }) check(1, op, T::graphConnection);
			check(1, "+=", T::tokenType_operator);
			check(3, "-", T::tokenType_operator); // JUCE reads the two characters separately.
			doc.replaceAllContent("#graph\n@unfinished");
			check(1, "@unfinished", T::graphId);
			doc.replaceAllContent("int NumDisplayTables; int NumDisplayBuffers; int Graph;\n#graph\n"
			                      ".level { NodeColour:0xff112233; };\nconst value LEVEL = 1;\n"
			                      "const operator Add { += LEVEL };\nconst expr Clip { Math.abs(input) };\n"
			                      "export { Graph: core.gain[@left, /* style */ .level] -> other.unknown;\n"
			                      "Parameters:{ Pitch <=> @somenode.FreqRatio; }; };\n#endgraph");
			check(7, "FreqRatio", T::secondaryKeyword);
			check(7, "@somenode", T::graphId);
			check(7, ".", T::tokenType_punctuation);
			check(7, "Parameters", T::secondaryKeyword);
			check(6, "Graph", T::secondaryKeyword);
			check(6, "core.gain", T::secondaryKeyword);
			check(6, "other", T::tokenType_identifier);
			check(6, "unknown", T::tokenType_identifier);
			check(6, ".level", T::graphClass);
			check(5, "expr", T::secondaryKeyword);
			check(4, "operator", T::secondaryKeyword);
			check(3, "value", T::secondaryKeyword);
			check(2, "NodeColour", T::secondaryKeyword);
			check(2, ".level", T::graphClass);
			check(0, "Graph", T::tokenType_identifier);
			check(0, "NumDisplayTables", T::secondaryKeyword);
			check(0, "NumDisplayBuffers", T::secondaryKeyword);
			doc.replaceAllContent("#graph\nexport core.gain[Folded:true, Bypassed:false];\n#endgraph");
			check(1, "true", T::tokenType_keyword);
			check(1, "false", T::tokenType_keyword);
			doc.replaceAllContent("SNEX_NODE(MyNode);\nExternalData data; PrepareSpecs specs; ProcessData<2> block;\n"
			                      "span<float, 2> samples; ExternalDataWrapper custom;");
			check(0, "SNEX_NODE", T::secondaryKeyword);
			check(0, "MyNode", T::tokenType_identifier);
			check(1, "ExternalData", T::secondaryKeyword);
			check(1, "PrepareSpecs", T::secondaryKeyword);
			check(1, "ProcessData", T::secondaryKeyword);
			check(2, "span", T::secondaryKeyword);
			check(2, "float", T::tokenType_keyword);
			check(2, "ExternalDataWrapper", T::tokenType_identifier);
		}
#endif
		if (shouldRunTest("Shared token vocabulary"))
		{
			/** Setup: A second vocabulary extends a common operator.
			 *  Scenario: Copy and seek a cursor across similar prefixes, a comment and literals.
			 *  Expected: Canonical tokens, longest match and lazy character locations.
			 */
			using T = CursorTestTokens;
			hise::TokenIterator<T> p("graph graphical /* skip */ : :: - -> ->> 42 1.5");
			hise::UriLocation origin;
			origin.uri = "cursor.snex";
			origin.processorId = "test";
			auto pos = p.location.createUriLocation(origin);
			expect(pos.charIndex == 0 && pos.line == -1 && pos.col == -1 && pos.sameUriAndProcessorId(origin));
			expect(p.matchIf(T::graph));
			auto lookahead = p;
			expect(lookahead.parseIdentifier().toString() == "graphical");
			p.seek(lookahead);
			expect(p.matchIf(T::colon) && p.matchIf(JitTokens::double_colon));
			expect(p.matchIf(T::minus) && p.matchIf(JitTokens::pointer_) && p.matchIf(T::longArrow));
			expect((int)p.currentValue == 42 && p.matchIf(T::literal));
			expect((double)p.currentValue == 1.5 && p.matchIf(T::literal) && p.isEOF());
			try
			{
				hise::TokenIterator<T> invalid("@");
				expect(false);
			}
			catch (const hise::TokenLocation::Error& e) { expect(e.charIndex == 0); }
		}

		if (shouldRunTest("Nested cursor boundaries"))
		{
			/** Setup: Nested arguments with quoted punctuation, adjacent closers and angle brackets.
			 *  Scenario: Extract arguments and delimited text, then resume at an operator.
			 *  Expected: Only outer separators count. Angles are contextual and closers consumed once.
			 */
			using T = CursorTestTokens;
			using Cursor = hise::TokenIterator<T>;
			Cursor args("f(a, \"),\"), [x,y], {a,b}, x < y, z)");
			expect(args.skipToParameterBoundary() == "f(a, \"),\")");
			expect(args.skipToParameterBoundary() == "[x,y]");
			expect(args.skipToParameterBoundary() == "{a,b}");
			expect(args.skipToParameterBoundary() == "x < y");
			expect(args.skipToParameterBoundary() == "z" && args.matchesWithoutSkip(T::closeParen));

			Cursor types("A<B<C,D>,E>, rest");
			expect(types.skipToParameterBoundary(Cursor::AnglePolicy::Templates) == "A<B<C,D>,E>");
			expect(types.parseIdentifier().toString() == "rest");
			Cursor nested("(((x))) -> y");
			nested.match(T::openParen);
			expect(nested.skipToCloseChar(T::openParen, T::closeParen) == "((x))");
			expect(nested.matchIf(T::arrow));
			Cursor term("bad(a -> b) + c");
			term.skipToBoundary({ T::arrow, T::plus });
			expect(term.matchesWithoutSkip(T::plus));
		}

		if (shouldRunTest("Statement recovery and offsets"))
		{
			/** Setup: A bad token, nested delimiters, a scope boundary and a trailing broken comment.
			 *  Scenario: Recover repeatedly using the same cursor and measure source offsets.
			 *  Expected: No stalls or stale tokens, scope ownership respected, valid statements retained.
			 */
			using T = CursorTestTokens;
			using Cursor = hise::TokenIterator<T>;
			String source = "bad @ @ f({x;y;}); } graph valid; broken /*";
			Cursor p(source);
			try { p.skip(); expect(false); }
			catch (const hise::TokenLocation::Error& e) { expect(e.charIndex == 4); }
			int end = -1;
			p.skipToStatementBoundary(&end);
			expect(end == source.indexOf("; }"));
			p.skipToStatementBoundary(nullptr, Cursor::BracePolicy::Keep);
			expect(p.matchesWithoutSkip(T::closeBrace));
			p.skipToStatementBoundary();
			expect(p.getOffset() == source.indexOf("graph") && p.matchIf(T::graph));
			p.skipToStatementBoundary();
			expect(p.getOffset() == source.indexOf("broken"));
			p.skipToStatementBoundary();
			expect(p.isEOF() && p.getOffset() == source.length());

			Cursor unicode(String::fromUTF8("x /*\xc3\xa9*/ y"));
			expect(unicode.getOffset() == 0);
			unicode.skip();
			expect(unicode.getOffset() == 8 && unicode.getOffset() == 8);
			ParserHelpers::TokenIterator snexCursor("bad @ @; int x;");
			snexCursor.skipToStatementBoundary<ParserHelpers::Error>();
			expect(snexCursor.matchesWithoutSkip(JitTokens::int_));
		}

#if HISE_INCLUDE_SNEX_PREPROCESSOR
		if (shouldRunTest("Resolved graph blocks"))
		{
			/** Setup: Two active blocks and one inactive block with invalid DSL.
			 *  Scenario: Substitute a shorter macro and collect both bodies without parsing them.
			 *  Expected: Only active blocks are collected and original positions are retained.
			 */
			const String source = "#include <math>\n#if 0\n#graph\ninvalid\n#endgraph\n#endif\n"
				"#graph\n#define FACTOR 4\n#if 0\nwrong\n#elif 1\nfirst FACTOR after\n#endif\n#endgraph\n"
				"#graph <Other>\nsecond\n#endgraph\n";
			Preprocessor pp(source);
			pp.setCurrentFileName("test.snex");
			pp.preserveDirectives = true;
			pp.setIncludableLibraryNamespaces(SnexObjectDatabase::getAvailableLibraryList());
			const auto out = pp.process();
			expect(pp.authoringSource.contains("#include <math>") && !out.contains("#graph") && !out.contains("#include"));
			expect(pp.blocksFound.size() == 2);
			if (pp.blocksFound.size() == 2)
			{
				const auto& first = pp.blocksFound.front();
				expect(first.name.isEmpty() && first.source.trim() == "first 4 after");
				expect(first.originalIndices[first.source.indexOf("after")] == source.indexOf("after"));
				expect(pp.blocksFound.back().name == "Other");
			}
		}
#endif

		if (shouldRunTest("Parameter blocks"))
		{
			/** Setup: A file-scoped interface before its wrapped node.
			 *  Scenario: Extract the block and resolve its diagnostic declaration and namespace constants.
			 *  Expected: Stable indices, snapped midpoint, correct converter and no XML input.
			 */
			const String code = "#parameters\nconst range Db { -100 .. -6 .. 0 $db };\n"
				"export { Level[Db]; AttackTime[0 .. 10 $ms, ID:\"Attack Time\", DefaultValue:2]; };\n"
				"#endparameters\ntemplate <int NV> struct Filter { SNEX_NODE(Filter);\n"
				"template <int P> void setParameter(double v) {} };";
			Preprocessor pp(code);
			UriLocation base;
			base.uri = "Filter.snex";
			String processed;
			auto report = Diagnostics::prepare({ code, base }, pp, processed);
			expect(!processed.contains("enum Parameters") && !processed.contains("struct Parameters"));
			for (const auto& issue : report->blockIssues) expect(issue.errorType != UriError::Error, issue.errorMessage);
			expect(report->blockIssues.size() == 1);
			expect(report->parameterEnums["Filter"].joinIntoString(",") == "Level,AttackTime");
			const auto& params = report->interfaces["Filter"].parameters;
			expect(params.size() == 2 && params[0].unit == scriptnode::metadata::Unit::Db
			       && std::abs(params[0].info.defaultValue + 6.0f) < 0.001f
			       && params[1].info.getId() == "Attack Time");
			auto note = hise::ValueToTextConverter::createForMode("NormalizedMidiNote");
			expect(note.getTextForValue(60.0 / 127.0) == "C3" && note.getValueForText("C3") == 60.0 / 127.0);
		}

		if (shouldRunTest("Graph discovery order"))
		{
			/** Setup: The graph precedes a wrapped node and an inactive invalid declaration.
			 *  Scenario: Inspect two instances, an unused import and a conditional parameter row.
			 *  Expected: One instantiated descriptor, exact static metadata and no synthetic source.
			 */
			Diagnostics::Source source;
			source.baseLocation.uri = "Example.snex";
			source.code = "#graph\nimport Filter; import Idle; export Filter -> Filter;\n#endgraph\n"
				"#if 0\nSNEX_NODE(Filter);\n#parameters <Bad>\ninvalid\n#endparameters\n#endif\n"
				"template <int NV> struct Idle { SNEX_NODE(Idle); };\n"
				"template <int NV> struct Filter { SNEX_NODE(Filter); static constexpr int NumTables = 2;\n"
				"static constexpr bool isModNode() { return true; }\n"
				"template <int P> void setParameter(double v) {} };\n"
				"#parameters <Filter>\n#define MAXIMUM 4\nexport { Gain[0 .. MAXIMUM $gain, DefaultValue:1]; };\n"
				"#endparameters\n";
			auto report = Diagnostics::createReport(source);
			for (const auto& issue : report->blockIssues) expect(issue.errorType != UriError::Error, issue.errorMessage);
			expect(report->blockIssues.size() == 1 && report->blockIssues[0].errorMessage == "unused import Idle");
			auto& node = report->embeddedNodes["Filter"];
			expect(node.externalSlots["Tables"] == 2 && node.modulationOutput);
			expect(node.parameters.size() == 1 && node.parameters[0].info.max == 4);
			expect(!report->graphs.empty() && report->graphs.back().graphId == "Example" &&
			       report->graphs.back().instantiated.joinIntoString(",") == "Filter");
		}

#if HISE_INCLUDE_SNOB && !HISE_HEADLESS_SNEX_COMPILER && HISE_INCLUDE_SNEX_PREPROCESSOR
		if (shouldRunTest("Network-local graph imports"))
		{
			/** Setup: Two instances of a wrapped node in a mono graph with an inactive second graph.
			 *  Scenario: Mask the graph regions and compile the selected type directly to SNOB bytes.
			 *  Expected: Original offsets, one imported type and its channel count, parameter and enum survive.
			 */
			using Graph = scriptnode::dsl::Compiler;
			Diagnostics::Source source;
			source.numChannels = 1;
			source.baseLocation.uri = "LocalGraph.snex";
			source.code = R"snex(#graph
#if 1
import Trimmer;
#endif
export Trimmer[Level:0.25] -> Trimmer[Level:0.75];
#endgraph
#if 0
#graph <Hidden>
invalid
#endgraph
#endif
struct Helper { float level = 1.0f; };
template <int NV> struct Trimmer
{
	SNEX_NODE(Trimmer);
	Helper gain;
	template <int P> void setParameter(double v) { if (P == Parameters::Level) gain.level = (float)v; }
	void prepare(PrepareSpecs ps) {}
	void reset() {}
	void handleHiseEvent(HiseEvent& e) {}
	void setExternalData(const ExternalData& data, int index) {}
	template <typename T> void processFrame(T& data) { for (auto& sample: data) sample *= gain.level; }
	template <typename T> void process(T& data)
	{
		float multiplier = gain.level;
		for (auto ch: data) data.toChannelData(ch) *= multiplier;
	}
};
#parameters <Trimmer>
export { Level[0 .. 2 $gain, DefaultValue:1]; };
#endparameters
)snex";
			Preprocessor pp(source.code);
			String processed;
			auto analysis = Diagnostics::prepare(source, pp, processed);
			for (const auto& issue : analysis->blockIssues) expect(false, issue.errorMessage);
			if (pp.blocksFound.empty()) return;
			const auto masked = pp.sourceWithoutGraphs();
			expect(!masked.contains("#graph") && !masked.contains("#endgraph"));
			expect(masked.startsWith("#if 0 \n#if 1\nimport Trimmer;\n#endif"));
			expect(masked.contains("\ninvalid\n#endif   \n#endif"));
			expect(!masked.contains("<Hidden>"));
			expectEquals(masked.indexOf("invalid"), source.code.indexOf("invalid"));
			expectEquals(masked.indexOf("export Trimmer"), source.code.indexOf("export Trimmer"));
			expectEquals(masked.length(), source.code.length());
			expectEquals(masked.indexOf("struct Helper"), source.code.indexOf("struct Helper"));
			Preprocessor snapshot(masked);
			const auto inactive = snapshot.getDeactivatedLines();
			const auto lines = StringArray::fromLines(masked);
			expect(inactive.contains(lines.indexOf("import Trimmer;")));
			expect(inactive.contains(lines.indexOf("invalid")));
			expect(!inactive.contains(lines.indexOf("template <int NV> struct Trimmer")));
			expectEquals(masked.indexOf("#parameters"), source.code.indexOf("#parameters"));
			scriptnode::metadata::Catalogue catalogue;
			expect(scriptnode::metadata::Catalogue::createBuiltin(catalogue).wasOk());
			Graph::Input input;
			input.source = pp.blocksFound.front().source;
			input.graphId = "LocalGraph";
			input.available = &analysis->embeddedNodes;
			auto output = Graph::compile(input, catalogue);
			for (const auto& issue : output.errors) expect(false, issue.errorMessage);
			expectEquals(output.model.instantiated.joinIntoString(","), String("Trimmer"));
			if (!output.network.isValid() || output.model.instantiated.isEmpty()) return;
			auto nodes = output.network.getChild(0).getChildWithName("Nodes");
			expectEquals(nodes.getNumChildren(), 2);
			for (auto node : nodes) expectEquals(node["FactoryPath"].toString(), String("project.Trimmer"));
			SnexCallableObjectBase::CreateData cd;
			cd.url = { "Trimmer", source.baseLocation };
			cd.numChannels = source.numChannels;
			const auto& descriptor = output.model.imports.at("Trimmer");
			auto [result, bytes] = cppgen::SnexCppConverter::createGraphSnob(cd, masked, descriptor);
			expect(result.wasOk(), result.toMessageWithLocation());
			if (!result.wasOk()) return;
			snob::Artifact::Metadata metadata;
			MemoryBlock payload;
			expect(snob::Artifact::read(bytes, metadata, payload).wasOk());
			expectEquals((int)metadata.numChannels, 1);
			expect(metadata.parameters.size() == 1 && metadata.parameters.front().getId() == "Level");
			expectEquals(metadata.parameterUnits.joinIntoString(","), String("gain"));
			expectEquals(metadata.parameterEnums["Trimmer"].joinIntoString(","), String("Level"));

			/** Setup: A pinned node using its release's native namespace and an implicit parameter block.
			 *  Scenario: Compile one graph-local factory and load it twice with different parameter values.
			 *  Expected: Repeated placements share code but not parameter state or DSP objects.
			 */
			const auto impl = source.code.substring(source.code.indexOf("struct Helper"))
				.replace("#parameters <Trimmer>", "#parameters");
			SourceLibraries::Files files {
				{ "trim.1.0.0.snexlib", "namespace controls { struct Gain { float level = 1.0f; }; }\n"
				  "#include \"src/entry.snex\"\n#lib\nexport namespace controls; "
				  "import Trimmer; export Trimmer as Level;\n#endlib\n" },
				{ "trim.2.0.0.snexlib", "namespace controls { struct Changed {}; }\n"
				  "#lib\nexport namespace controls;\n#endlib\n" },
				{ "src/entry.snex", "#if 0\n#include \"absent.snex\"\n#endif\n#include \"Trimmer.snex\"\n" },
				{ "src/Trimmer.snex", impl.replace("Helper gain;", "controls::Gain gain;") }
			};
			SourceLibraries::Provider::Ptr libraries = new SourceLibraries::Provider("Project", files);
			Graph::Input imported;
			imported.graphId = "Consumer";
			imported.source = "import trim:1.0.0; export trim::Level[Level:0.25] -> trim::Level[Level:0.75];";
			auto snapshotView = libraries->getOrCreate();
			auto composition = snapshotView->bind(imported, catalogue);
			expect(composition.dependencies.edges.size() == 3);
			files["src/Trimmer.snex"] << "// replacement\n";
			expect(snapshotView->isStale(composition.dependencies, SourceLibraries("Project", files)));
			auto linked = SourceLibraries::processGraph(libraries, imported, catalogue, false);

			for (const auto& issue : linked.errors)
				expect(false, issue.errorMessage);

			expect(linked.network.isValid() && linked.model.wrappedSources.size() == 1);
			int references = 0;
			for (const auto& use : linked.model.libraryUses)
			{
				if (!use.target || use.target->wrappedId.isEmpty()) continue;
				++references;
				expectEquals(use.target->location.uri, String("src/Trimmer.snex"));
				expectEquals(impl.substring(use.target->declaration.getStart(), use.target->declaration.getEnd()),
				             String("Trimmer"));
			}
			expectEquals(references, 2);

			for (const auto& item : linked.model.wrappedSources)
			{
				auto data = cd.withInstanceId(item.first);
				const auto& node = linked.model.imports.at(item.first);
				auto origins = linked.model.wrappedSourceLines.find(item.first);
				expect(origins != linked.model.wrappedSourceLines.end());
				if (origins == linked.model.wrappedSourceLines.end()) return;
				data.sourceLines = origins->second;

				/** Setup: A renamed implementation from a nested include after a pinned namespace.
				 *  Scenario: Introduce an unresolved name inside the process callback.
				 *  Expected: The converter reports the original private file and line.
				 */
				const String statement = "float multiplier = gain.level;";
				auto broken = item.second.replace(statement, "float multiplier = missing;");
				auto failure = cppgen::SnexCppConverter::createGraphSnob(data, broken, node).first;
				expect(failure.failed() && failure.uri == "src/Trimmer.snex", failure.toMessageWithLocation());
				expectEquals(failure.line, impl.upToFirstOccurrenceOf(statement, false, false)
				                               .retainCharacters("\n").length() + 1);
				auto artifact = cppgen::SnexCppConverter::createGraphSnob(data, item.second, node);
				expect(artifact.first.wasOk(), artifact.first.toMessageWithLocation());

				if (!artifact.first.wasOk())
					return;

				data.context = SnexCallableObjectBase::CreateData::Context::ScriptnodeCallbacks;
				SnexCallableObjectBase::Ptr instances[2];
				scriptnode::SnexCallableObjectNode wrappers[2];

				for (int i = 0; i < 2; ++i)
				{
					instances[i] = new snob::CallableObject(data, artifact.second);
					instances[i]->finaliseRuntimeCallables();
					wrappers[i].setObject(instances[i].get());
					scriptnode::ParameterDataList list;
					wrappers[i].createParameters(list);
					expect(list.size() == 1);

					if (list.size() != 1)
						return;

					list[0].callback.call(i == 0 ? 0.25 : 0.75);
				}

				for (int i = 0; i < 2; ++i)
				{
					span<float, 1> frame = { 1.0f };
					wrappers[i].processFrame(frame);
					expectWithinAbsoluteError(frame[0], i == 0 ? 0.25f : 0.75f, 0.0001f);
				}
			}
			cd.context = SnexCallableObjectBase::CreateData::Context::ScriptnodeCallbacks;
			SnexCallableObjectBase::Ptr object = new snob::CallableObject(cd, bytes);
			object->finaliseRuntimeCallables();
			const auto loaded = object->getLastCompileResult();
			expect(loaded.wasOk(), loaded.getErrorMessage());
#if SNEX_INTERPRETER_BACKEND
			/** Setup: The same masked source compiled as a debuggable instance.
			 *  Scenario: Rebuild the node's parameter callback synchronously after each backend switch.
			 *  Expected: The existing binding drives the selected backend in both directions.
			 */
			cd.url.second.processorId = "ScriptFX/LocalGraph";
			cd.url.second.uri = "LocalGraph.snex/debug.snex";
			cppgen::SnexCppConverter::prepareGraphNode(cd, descriptor);
			auto provider = std::make_unique<SnexSession::RawStringProvider>(masked, cd.getUri(), Identifier("Trimmer"));
			SnexSession::Ptr session = new SnexSession(cd, std::move(provider));
			session->getGlobalScope().getPolyHandler()->setEnabled(false);
			session->setUseInterpreter(true);
			auto compiled = session->compile(masked);
			expect(compiled.wasOk(), compiled.getErrorMessage());
			if (compiled.failed()) return;
			struct Listener : public SnexSession::BackendSelectionListener
			{
				void onBackendSelection(bool) override
				{
					scriptnode::ParameterDataList list;
					wrapper.createParameters(list);
					if (list.size() == 1) binding.referTo(list[0].callback.getObjectPtr(), list[0].callback.getFunction());
				}
				scriptnode::SnexCallableObjectNode wrapper;
				scriptnode::parameter::dynamic binding;
			} listener;
			listener.wrapper.setObject(session.get());
			session->addBackendSelectionListener(&listener);
			listener.onBackendSelection(true);
			for (bool interpret : { true, false, true })
			{
				session->setUseInterpreter(interpret);
				expect(listener.binding.getFunction() != nullptr);
				if (!listener.binding.getFunction()) break;
				listener.binding.call(interpret ? 0.25 : 0.75);
				span<float, 1> frame = { 1.0f };
				listener.wrapper.processFrame(frame);
				expectWithinAbsoluteError(frame[0], interpret ? 0.25f : 0.75f, 0.0001f);
			}
			session->removeBackendSelectionListener(&listener);

			/** Setup: A single breakpoint on a generic process callback.
			 *  Scenario: Invoke the mono, stereo and dynamic specializations in turn.
			 *  Expected: Each enters the same source statement exactly once.
			 */
			struct Runner : UriBreakpoint::ThreadRunner
			{
				void pauseAtBreakpoint(UriBreakpoint::Owner* owner, const UriError& event) override
				{
					++hits;
					lastHit = event;
					auto gain = owner->getExecutor()->evaluateOnBreakpoint({ "gain", event });
					levels.add((float)gain["level"]);
					owner->getExecutor()->setNextBreakpointAction(UriBreakpoint::NextBreakpointAction::Resume);
				}
				void resumeBreakpoint(UriBreakpoint::Owner*, UriBreakpoint::NextBreakpointAction) override {}
				void enqueueBreakpointEvaluation(UriBreakpoint::Owner*, const UriLocation::WithExpression&,
				                                const UriBreakpoint::BreakpointEvaluator&) override {}
				void toggleBackend(UriBreakpoint::Owner*, const String&) override {}
				int hits = 0;
				UriLocation lastHit;
				Array<float> levels;
			} runner;
			session->setThreadRunner(&runner);
			UriBreakpoint bp;
			bp.fillLocation(session->getBaseLocation());
			bp.charIndex = masked.indexOf("float multiplier");
			auto attached = session->addUriBreakpoint(bp, sendNotificationSync);
			expect(attached.first == UriBreakpoint::Owner::AttachState::OK);
			float samples[2][4] = {};
			float* channels[] = { samples[0], samples[1] };
			Types::ProcessData<1> mono(channels, 4);
			Types::ProcessData<2> stereo(channels, 4);
			Types::ProcessDataDyn dynamic(channels, 4, 2);
			listener.wrapper.process(mono);
			expectEquals(runner.hits, 1);
			listener.wrapper.process(stereo);
			expectEquals(runner.hits, 2);
			listener.wrapper.process(dynamic);
			expectEquals(runner.hits, 3);
			for (auto level : runner.levels) expectWithinAbsoluteError(level, 0.25f, 0.0001f);
			session->removeUriBreakpoint(bp, sendNotificationSync);
			listener.wrapper.process(stereo);
			expectEquals(runner.hits, 3);
			session->setThreadRunner(nullptr);

			/** Setup: The same callback linked from a library into a generated debug document.
			 *  Scenario: Set an original-file breakpoint, then invoke a specialization.
			 *  Expected: The virtual URI and generated character offset do not leak into the stop.
			 */
			CodeDocument generated;
			generated.replaceAllContent(masked);
			const int row = CodeDocument::Position(generated, bp.charIndex).getLineNumber();
			cd.sourceLines.resize((size_t)generated.getNumLines());
			auto& original = cd.sourceLines[(size_t)row];
			original.uri = "Libraries/Trimmer.snex";
			original.line = 42;
			original.charIndex = 900;
			auto linkedCode = std::make_unique<SnexSession::RawStringProvider>(masked, cd.getUri(),
			                                                                  Identifier("Trimmer"));
			SnexSession::Ptr placed = new SnexSession(cd, std::move(linkedCode));
			placed->getGlobalScope().getPolyHandler()->setEnabled(false);
			placed->setUseInterpreter(true);
			const auto linkedResult = placed->compile(masked);
			expect(linkedResult.wasOk(), linkedResult.getErrorMessage());
			if (linkedResult.failed()) return;
			placed->setThreadRunner(&runner);
			bp.uri = original.uri;
			bp.line = original.line;
			bp.charIndex = original.charIndex;
			auto mapped = placed->addUriBreakpoint(bp, sendNotificationSync);
			expect(mapped.first == UriBreakpoint::Owner::AttachState::OK);
			scriptnode::SnexCallableObjectNode placedNode;
			placedNode.setObject(placed.get());
			placedNode.process(stereo);
			expectEquals(runner.hits, 4);
			expectEquals(runner.lastHit.uri, original.uri);
			expectEquals(runner.lastHit.line, original.line);
			placed->setThreadRunner(nullptr);
#endif
		}
#endif

		if (shouldRunTest("Explicit graph instance placement"))
		{
			/** Setup: Named instances, an alias and a template with an audio argument.
			 *  Scenario: Place instances in nested expressions, exports and template arguments.
			 *  Expected: Only @id places an instance. A bare prototype still creates a fresh node.
			 */
			using Graph = scriptnode::dsl::Compiler;
			scriptnode::metadata::Catalogue catalogue;
			expect(scriptnode::metadata::Catalogue::createBuiltin(catalogue).wasOk());
			Graph::Input input;
			input.graphId = "Explicit";
			auto check = [&](String source, String error = {})
			{
				input.source = source;
				auto result = Graph::compile(input, catalogue);
				expect(result.network.isValid() == error.isEmpty(), source);
				const auto message = result.errors.isEmpty() ? String() : result.errors[0].errorMessage;
				expect(error.isEmpty() ? result.errors.isEmpty() : message.contains(error), source + ": " + message);
			};
			const String def = "define @funky = core.gain; ";
			check(def + "define @something = @funky -> math.clear; export @something;");
			check(def + "export @funky -> math.clear;");
			check(def + "export { Graph:@funky; Parameters:{ Level <=> @funky.Gain; }; };");
			check("define @something = @funky -> math.clear; " + def + "export @something;");
			check(def + "template Pass<T> = T; export Pass<@funky>;");
			check(def + "template Pass<T> = T; export Pass<@funky -> math.clear>;");
			check(def + "using Gain = core.gain; export Gain -> @funky -> Gain;");
			check(def + "export funky;", "Use @funky");
			check(def + "define @something = funky -> math.clear; export @something;", "Use @funky");
			check(def + "export { Graph:funky; };", "Use @funky");
			check(def + "export @funky -> @funky;", "Duplicate placement of @funky");
			check("using Gain = core.gain; export @Gain;", "Expected a defined instance: @Gain");
			check("export math.clear -> @missing;", "Expected a defined instance: @missing");
		}

		if (shouldRunTest("Interpreted graph output"))
		{
			/** Setup: A builtin gain graph with a matched volume control.
			 *  Scenario: Analyse and compile the same input, then compile an invalid graph.
			 *  Expected: Only successful compilation returns a tree; analysis stops before serialization.
			 */
			using Graph = scriptnode::dsl::Compiler;
			scriptnode::metadata::Catalogue catalogue;
			expect(scriptnode::metadata::Catalogue::createBuiltin(catalogue).wasOk());
			Graph::Input input;
			input.graphId = "MyEffect";
			input.source = "export { Graph:core.gain[@gain]; Parameters:{ Volume <=> @gain.Gain; }; };";
			auto analysis = Graph::analyse(input, catalogue);
			expect(analysis.errors.isEmpty() && !analysis.network.isValid());
			auto result = Graph::compile(input, catalogue);
			expect(result.errors.isEmpty());
			expect(result.network.hasType("Network") && result.network["ID"].toString() == input.graphId);
			auto params = result.network.getChild(0).getChildWithName("Parameters");
			expect(params.getChild(0)["ID"].toString() == "Volume");
			input.source = "export chain[UnknownFlag:true]:(core.gain -> math.add);";
			auto unsupported = Graph::analyse(input, catalogue);
			expect(!unsupported.errors.isEmpty() && unsupported.errors[0].charIndex == input.source.indexOf("UnknownFlag")
			       && unsupported.errors[0].errorMessage.contains("Unsupported property UnknownFlag on container.chain"));
			input.source = "export chain[Locked:true]:({ += 0.2 } -> { *= 2 }[Name:\"Trim\", Folded:false]);";
			expect(Graph::analyse(input, catalogue).errors.isEmpty());
			auto locked = Graph::compile(input, catalogue);
			expect(locked.errors.isEmpty());
			auto chain = locked.network.getChild(0).getChildWithName("Nodes").getChild(0);
			expect((bool)chain["Locked"]);
			auto nodes = chain.getChildWithName("Nodes");
			expect((bool)nodes.getChild(0)["Folded"] && nodes.getChild(0)["Name"].toString() == "+0.2");
			expect(!(bool)nodes.getChild(1)["Folded"] && nodes.getChild(1)["Name"].toString() == "Trim");
			input.source = "export MissingNode;";
			auto invalid = Graph::compile(input, catalogue);
			expect(!invalid.errors.isEmpty() && !invalid.network.isValid());
			for (const auto& error : invalid.errors)
				expect(error.sourceType == hise::UriError::SourceType::None);
		}

#if !HISE_NO_GUI_TOOLS && HISE_INCLUDE_SNEX_PREPROCESSOR
		if (shouldRunTest("Graph annotations and expressions"))
		{
			/** Setup: Two invocations of a prototype, one bare node and a formula in a chain.
			 *  Scenario: Insert local overrides, change an expression and undo a missing property.
			 *  Expected: One attribute list per call, no changes to the shared prototype or braces.
			 */
			using Graph = scriptnode::dsl::Compiler;
			scriptnode::metadata::Catalogue catalogue;
			expect(scriptnode::metadata::Catalogue::createBuiltin(catalogue).wasOk());
			Graph::Input input;
			input.graphId = "WriteBack";
			input.source = "using X = math.mul;\nexport X -> X[@b] -> core.gain -> { Math.abs(input) };";
			auto result = Graph::compile(input, catalogue);
			expect(result.errors.isEmpty());
			if (!result.network.isValid()) return;
			auto& map = result.sourceMap;
			map.initialise(input.source);
			CodeDocument doc;
			doc.replaceAllContent(input.source);
			auto nodes = result.network.getChild(0).getChildWithName("Nodes");
			auto change = [&](ValueTree tree, Identifier key, var value)
			{
				tree.setProperty(key, value, nullptr);
				expect(map.record(tree, key), "Missing annotation for " + key.toString());
			};
			auto a = nodes.getChild(0);
			auto b = nodes.getChild(1);
			auto gain = nodes.getChild(2).getChildWithName("Parameters").getChildWithProperty("ID", "Gain");
			auto formula = nodes.getChild(3).getChildWithName("Properties").getChildWithProperty("ID", "Code");
			change(a, "Folded", true);
			change(a, "NodeColour", (int64)0xff112233);
			change(b.getChildWithName("Parameters").getChildWithProperty("ID", "Value"), "Value", 0.125);
			change(gain, "Value", -12.5);
			change(formula, "Value", "Math.sin(input / 2)");
			expect(map.apply(doc).wasOk());
			const String expected = "using X = math.mul;\nexport X[Folded:true, NodeColour:0xFF112233] -> "
			                        "X[@b, Value:0.125] -> core.gain[Gain:-12.5] -> { Math.sin(input / 2) };";
			expectEquals(doc.getAllContent(), expected);
			input.source = doc.getAllContent();
			expect(Graph::compile(input, catalogue).errors.isEmpty());
			a.removeProperty("Folded", nullptr);
			expect(map.record(a, "Folded"));
			expect(map.apply(doc).wasOk());
			const auto originalOrder = expected.replace("Folded:true, ", "");
			expectEquals(doc.getAllContent(), originalOrder);
			nodes.moveChild(3, 0, nullptr);
			expect(map.recordOrder(nodes));
			expect(map.apply(doc).wasOk());
			input.source = doc.getAllContent();
			expectEquals(input.source, String("using X = math.mul;\nexport ({ Math.sin(input / 2) }) -> "
			                                  "X[NodeColour:0xFF112233] -> X[@b, Value:0.125] -> core.gain[Gain:-12.5];"));
			expect(Graph::compile(input, catalogue).errors.isEmpty());
			auto moved = nodes.getChild(0);
			nodes.removeChild(moved, nullptr);
			expect(!map.recordOrder(nodes));
			nodes.addChild(moved, -1, nullptr);
			expect(map.recordOrder(nodes));
			expect(map.apply(doc).wasOk());
			expectEquals(doc.getAllContent(), originalOrder);
		}

		if (shouldRunTest("Graph configuration sites"))
		{
			/** Setup: Single, nested and shared aliases with independent DSP and presentation fields.
			 *  Scenario: Tune the first node, undo, move the invocation and restore the original values.
			 *  Expected: Only unique sites change, with shared literals overridden at the edited call.
			 */
			using Graph = scriptnode::dsl::Compiler;
			scriptnode::metadata::Catalogue catalogue;
			expect(scriptnode::metadata::Catalogue::createBuiltin(catalogue).wasOk());
			Graph::Input input;
			input.graphId = "Sites";
			const String drive = "using Drive = core.gain[Gain:6];\n";
			const String tuned = "using Drive = core.gain[Gain:6, Smoothing:23];\n";
			auto check = [&](String source, String expected, bool colour = false, bool gain = false)
			{
				input.source = source;
				auto result = Graph::compile(input, catalogue);
				for (const auto& issue : result.errors) expect(false, issue.errorMessage + ": " + source);
				if (!result.network.isValid()) return;
				auto& map = result.sourceMap;
				map.initialise(source);
				CodeDocument doc;
				doc.replaceAllContent(source);
				auto nodes = result.network.getChild(0).getChildWithName("Nodes");
				auto node = nodes.getChild(0);
				auto params = node.getChildWithName("Parameters");
				auto smoothing = params.getChildWithProperty("ID", "Smoothing");
				auto level = params.getChildWithProperty("ID", "Gain");
				const auto initial = smoothing["Value"];
				const auto initialGain = level["Value"];
				auto set = [&](ValueTree tree, Identifier key, var value)
				{
					tree.setProperty(key, value, nullptr);
					expect(map.record(tree, key), source);
				};
				set(smoothing, "Value", 23.0);
				if (colour) set(node, "NodeColour", (int64)0xff112233);
				if (gain) set(level, "Value", -3.0);
				expect(map.apply(doc).wasOk());
				expectEquals(doc.getAllContent(), expected);
				input.source = doc.getAllContent();
				expect(Graph::compile(input, catalogue).errors.isEmpty(), input.source);
				doc.undo();
				expectEquals(doc.getAllContent(), source);
				doc.redo();
				nodes.moveChild(0, 1, nullptr);
				expect(map.recordOrder(nodes) && map.apply(doc).wasOk());
				auto prefix = expected.upToFirstOccurrenceOf("export ", true, false);
				auto terms = expected.substring(prefix.length()).dropLastCharacters(1);
				expectEquals(doc.getAllContent(), prefix + terms.fromFirstOccurrenceOf(" -> ", false, false)
				             + " -> " + terms.upToFirstOccurrenceOf(" -> ", false, false) + ";");
				nodes.moveChild(1, 0, nullptr);
				expect(map.recordOrder(nodes));
				set(smoothing, "Value", initial);
				if (gain) set(level, "Value", initialGain);
				if (colour)
				{
					node.removeProperty("NodeColour", nullptr);
					expect(map.record(node, "NodeColour"));
				}
				expect(map.apply(doc).wasOk());
				expectEquals(doc.getAllContent(), source);
			};
			for (String call : { "Drive", "Drive[@input]" })
			{
				const auto graph = "export " + call + " -> math.mul;";
				check(drive + graph, tuned + graph);
			}
			check(drive + "export Drive[Folded:true] -> math.mul;",
			      tuned + "export Drive[Folded:true, NodeColour:0xFF112233] -> math.mul;", true);
			check(drive + "export Drive[Gain:12] -> math.mul;",
			      drive + "export Drive[Gain:12, Smoothing:23] -> math.mul;");
			check(drive + "export Drive -> Drive;",
			      drive + "export Drive[Gain:-3, Smoothing:23] -> Drive;", false, true);
			check(drive + "export Drive -> Drive[Gain:12];",
			      drive + "export Drive[Smoothing:23] -> Drive[Gain:12];");
			check(drive + "using Hot = Drive[Bypassed:true];\nexport Hot -> math.mul;",
			      drive + "using Hot = Drive[Bypassed:true, Smoothing:23];\nexport Hot -> math.mul;");
			check(".level { Gain:6; };\nusing Drive = core.gain[.level];\nexport Drive -> math.mul;",
			      ".level { Gain:-3; };\nusing Drive = core.gain[.level, Smoothing:23];\nexport Drive -> math.mul;",
			      false, true);
			check("using Drive = core.gain[Folded:true];\nexport Drive -> math.mul;",
			      "using Drive = core.gain[Folded:true, NodeColour:0xFF112233];\nexport Drive[Smoothing:23] -> math.mul;",
			      true);
			check(".level { Gain:6; };\nexport core.gain[.level] -> core.gain[.level];",
			      ".level { Gain:6; };\nexport core.gain[.level, Gain:-3, Smoothing:23] -> core.gain[.level];",
			      false, true);
		}

		if (shouldRunTest("Nested graph source moves"))
		{
			/** Setup: A nested serial chain, a template call and an independent cable expression.
			 *  Scenario: Move both chains while editing a scalar; separately update the control formula.
			 *  Expected: Invocation spelling, arrow layout, updated values and cable braces survive.
			 */
			using Graph = scriptnode::dsl::Compiler;
			scriptnode::metadata::Catalogue catalogue;
			expect(scriptnode::metadata::Catalogue::createBuiltin(catalogue).wasOk());
			Graph::Input input;
			input.graphId = "Nested";
			const String preamble = "template Wrap<T> = T;\nexport { Graph:\n    ";
			input.source = preamble + "chain[@c]:(core.gain[Gain:-6] -> math.add) ->\n    Wrap<math.mul>; };";
			auto result = Graph::compile(input, catalogue);
			expect(result.errors.isEmpty());
			if (!result.network.isValid()) return;
			CodeDocument doc;
			doc.replaceAllContent(input.source);
			auto& map = result.sourceMap;
			map.initialise(input.source);
			auto outer = result.network.getChild(0).getChildWithName("Nodes");
			auto inner = outer.getChild(0).getChildWithName("Nodes");
			auto gain = inner.getChild(0).getChildWithName("Parameters").getChildWithProperty("ID", "Gain");
			outer.moveChild(0, 1, nullptr);
			inner.moveChild(0, 1, nullptr);
			expect(map.recordOrder(outer) && map.recordOrder(inner));
			expect(map.apply(doc).wasOk());
			gain.setProperty("Value", -12.25, nullptr);
			expect(map.record(gain, "Value") && map.apply(doc).wasOk());
			expectEquals(doc.getAllContent(), preamble + "Wrap<math.mul> ->\n    chain[@c]:(math.add -> core.gain[Gain:-12.25]); };");
			input.source = doc.getAllContent();
			expect(Graph::compile(input, catalogue).errors.isEmpty());

			input.source = "export { Graph:math.mul[@m] -> core.gain; Parameters:{ X => { Math.abs(input) } => @m; }; };";
			auto cable = Graph::compile(input, catalogue);
			expect(cable.errors.isEmpty());
			doc.replaceAllContent(input.source);
			cable.sourceMap.initialise(input.source);
			auto children = cable.network.getChild(0).getChildWithName("Nodes");
			auto group = children.getChild(0);
			auto expression = group.getChildWithName("Nodes").getChild(0);
			auto code = expression.getChildWithName("Properties").getChildWithProperty("ID", "Code");
			expect(code.isValid());
			if (!code.isValid()) return;
			code.setProperty("Value", "input * input", nullptr);
			expect(cable.sourceMap.record(code, "Value") && cable.sourceMap.apply(doc).wasOk());
			const auto updated = input.source.replace("Math.abs(input)", "input * input");
			expectEquals(doc.getAllContent(), updated);
			children.moveChild(2, 1, nullptr);
			expect(cable.sourceMap.recordOrder(children) && cable.sourceMap.apply(doc).wasOk());
			expectEquals(doc.getAllContent(), updated.replace("math.mul[@m] -> core.gain", "core.gain -> math.mul[@m]"));
			children.moveChild(0, 1, nullptr);
			expect(!cable.sourceMap.recordOrder(children));
			code.setProperty("Value", "input; }", nullptr);
			expect(!cable.sourceMap.record(code, "Value"));
		}

		if (shouldRunTest("Half integer conversion parity"))
		{
			/** Setup: B6.5 graph with an integer template divisor feeding math.mul.
			 *  Scenario: Compile the emitted cable expression on each backend at O0 and O3.
			 *  Expected: Exact agreement with native C++ for the control and resulting stereo samples.
			 */
			using Graph = scriptnode::dsl::Compiler;
			Graph::Input input;
			input.graphId = "HalfParity";
			input.source = "const convert Half<N> { $hz -> input / N -> $norm };\n"
			               "export { Graph:math.mul[@mix]; Parameters:{ Level[$hz] => Half<20000> => @mix; }; };";
			scriptnode::metadata::Catalogue catalogue;
			expect(scriptnode::metadata::Catalogue::createBuiltin(catalogue).wasOk());
			auto result = Graph::compile(input, catalogue);
			for (const auto& issue : result.errors) expect(false, issue.errorMessage);
			auto nodes = result.network.getChild(0).getChildWithName("Nodes");
			auto offline = nodes.getChildWithProperty("FactoryPath", "container.offline").getChildWithName("Nodes");
			auto cable = offline.getChildWithProperty("FactoryPath", "control.cable_expr");
			auto code = cable.getChildWithName("Properties").getChildWithProperty("ID", "Code")["Value"].toString();
			expectEquals(code.removeCharacters(" ()"), String("input/20000"));
			if (code.isEmpty()) return;

			for (bool interpret : { true, false })
			{
				for (bool optimized : { false, true })
				{
					GlobalScope scope;
					if (optimized)
						for (auto pass : OptimizationIds::Helpers::getAllIds())
							scope.addOptimization(pass);
					Compiler compiler(scope);
					compiler.setUseInterpreter(interpret);
					auto object = compiler.compileJitObject("double calc(double input) { return " + code + "; }");
					auto status = compiler.getCompileResult();
					expect(status.wasOk(), status.getErrorMessage());
					if (status.failed()) continue;
					for (double frequency : { 0.0, 10000.0, 20000.0 })
					{
						const auto expected = frequency / 20000;
						const auto actual = object["calc"].call<double>(frequency);
						expectEquals(actual, expected);
						span<float, 2> frame = { 0.75f, -0.5f };
						scriptnode::math::Operations::mul::opSingle(frame, float(actual));
						expectEquals(frame[0], float(0.75 * expected));
						expectEquals(frame[1], float(-0.5 * expected));
					}
				}
			}
		}

		if (shouldRunTest("Live graph source edits"))
		{
			/** Setup: A macro, two shared nodes and directly editable literals in an external document.
			 *  Scenario: Edit the tree and the document independently, undo, then conflict on a line.
			 *  Expected: Only unique literals change, original formatting returns on undo, and conflicts are safe.
			 */
			using Graph = scriptnode::dsl::Compiler;
			const String code = "// source\n#graph\n#define FACTOR 4\nusing Quiet = core.gain[Gain:-20];\n"
				"export {\n    Graph:Quiet -> Quiet -> math.mul[Value:FACTOR] ->\n"
				"        core.gain[@g, Gain:-6.00 /* dB */, Folded:false, NodeColour:0xFF112233] ->\n"
				"        math.mul[Value:0.5];\n};\n#endgraph\n";
			Preprocessor pp(code);
			pp.process();
			expect(pp.blocksFound.size() == 1);
			if (pp.blocksFound.empty()) return;
			Graph::Input input;
			input.source = pp.blocksFound.front().source;
			input.originalIndices = pp.blocksFound.front().originalIndices;
			input.graphId = "Live";
			scriptnode::metadata::Catalogue catalogue;
			expect(scriptnode::metadata::Catalogue::createBuiltin(catalogue).wasOk());
			auto result = Graph::compile(input, catalogue);
			for (const auto& issue : result.errors) expect(false, issue.errorMessage);
			if (!result.network.isValid()) return;
			auto& map = result.sourceMap;
			map.initialise(code);
			expectEquals((int)map.bindings.size(), 4);
			for (const auto& b : map.bindings)
				expect(!b.definitionStack.empty() && b.definitionStack.back().second.charIndex == b.range.getStart());

			CodeDocument document;
			document.replaceAllContent(code);
			auto nodes = result.network.getChild(0).getChildWithName("Nodes");
			auto gain = nodes.getChildWithProperty("ID", "g");
			auto param = gain.getChildWithName("Parameters").getChildWithProperty("ID", "Gain");
			const auto initialColour = gain["NodeColour"];
			auto change = [&](ValueTree tree, Identifier key, var value)
			{
				tree.setProperty(key, value, nullptr);
				expect(map.record(tree, key), "Missing binding for " + key.toString());
			};
			change(param, "Value", -12.5);
			change(gain, "Folded", true);
			change(gain, "NodeColour", (int64)0xff050505);
			auto first = code.replace("-6.00", "-12.5").replace("false", "true").replace("FF112233", "FF050505");
			expect(map.apply(document).wasOk());
			expectEquals(document.getAllContent(), first);
			LineDiff::HashedDiff highlights(StringArray::fromLines(code), StringArray::fromLines(document.getAllContent()));
			auto lines = LineDiff::Change::createChangeMap(highlights.createHunks());
			expect(lines.size() == 1 && lines[7] == LineDiff::ChangeType::Modified);
			document.undo();
			expectEquals(document.getAllContent(), code);
			document.redo();
			document.insertText(0, "// manual\n");
			change(param, "Value", -3.25);
			expect(map.apply(document).wasOk());
			expectEquals(document.getAllContent(), "// manual\n" + first.replace("-12.5", "-3.25"));
			change(param, "Value", -6.0);
			change(gain, "Folded", false);
			change(gain, "NodeColour", initialColour);
			expect(map.apply(document).wasOk());
			expectEquals(document.getAllContent(), "// manual\n" + code);
			const auto manual = code.replace("-6.00", "-1.0");
			document.replaceAllContent(manual);
			change(param, "Value", -9.0);
			expect(map.apply(document).failed());
			expectEquals(document.getAllContent(), manual);

			// A failed merge must not advance the baseline. Reverting the conflict allows a retry.
			document.replaceAllContent(code);
			expect(map.apply(document).wasOk());
			expect(document.getAllContent().contains("Gain:-9"));
			input.source = "export {\r\n Graph:core.gain[Gain[Value:-4, DefaultValue:-6]];\r\n};\r\n";
			input.originalIndices.clear();
			auto fields = Graph::compile(input, catalogue);
			expect(fields.errors.isEmpty());
			auto& nested = fields.sourceMap;
			nested.initialise(input.source);
			expectEquals((int)nested.bindings.size(), 2);
			if (nested.bindings.size() != 2) return;
			auto target = nested.bindings.front().target;
			target.setProperty("Value", -3.5, nullptr);
			expect(nested.record(target, "Value"));
			document.replaceAllContent("// note\r\n" + input.source);
			expect(nested.apply(document).wasOk());
			expectEquals(document.getAllContent(), "// note\r\n" + input.source.replace("Value:-4", "Value:-3.5"));
		}
#endif

		if (shouldRunTest("Graph wrapper discovery and factories"))
		{
			/** Setup: Builtin structural records without loading documentation.
			 *  Scenario: Discover short forms, then compile wrappers around a single leaf.
			 *  Expected: Only graph forms are offered and each emits the physical factory, not a target ID.
			 */
			namespace d = scriptnode::metadata;
			using Graph = scriptnode::dsl::Compiler;
			d::Catalogue catalogue;
			auto result = d::Catalogue::createBuiltin(catalogue);
			expect(result.wasOk(), result.getErrorMessage());
			if (result.failed()) return;
			const auto names = catalogue.getGraphWrappers();
			expect(names.contains("chain") && !names.contains("empty"));
			for (const auto& name : names)
				expect(!name.containsChar('.') && catalogue.findGraphWrapper(name) != nullptr, name);
			for (String name : { "init", "data", "mod", "no_data", "no_process", "skip", "node", "illegal_poly" })
			{
				expect(!names.contains(name) && !catalogue.findGraphWrapper(name), name);
				expect(!catalogue.findGraphWrapper("wrap." + name), name);
			}
			auto checkFamily = [&](String name, String key, String values)
			{
				auto* record = catalogue.findGraphWrapper(name);
				expect(names.contains(name) && record && record == catalogue.find("wrap." + name), name);
				if (!record) return;
				expectEquals(catalogue.getGraphArgumentName(*record), key);
				expectEquals(catalogue.getGraphArgumentValues(*record, key).joinIntoString(","), values);
			};
			checkFamily("frame", "Channels", "1,2");
			checkFamily("fix_block", "BlockSize", "8,16,32,64,128,256");
			checkFamily("oversample", "Factor", "2,4,8,16");
			Graph::Input input;
			input.graphId = "Wrappers";
			for (String name : { "midi", "no_midi", "sidechain", "repitch", "dynamic_blocksize" })
			{
				auto* record = catalogue.findGraphWrapper(name);
				expect(names.contains(name) && record && catalogue.getGraphArgumentName(*record).isEmpty(), name);
				input.source = "export { Graph:" + name + ":math.tanh; };";
				auto output = Graph::compile(input, catalogue);
				expect(output.errors.isEmpty(), output.errors.isEmpty() ? name : output.errors[0].errorMessage);
				auto wrapper = output.network.getChild(0).getChildWithName("Nodes").getChild(0);
				const String factory = name == "midi" ? "container.midichain" : "container." + name;
				expect(record && record == catalogue.find(factory), name);
				expectEquals(wrapper["FactoryPath"].toString(), factory);
				auto leaf = wrapper.getChildWithName("Nodes").getChild(0);
				expectEquals(leaf["FactoryPath"].toString(), String("math.tanh"));
			}
			for (String invalid : { "midi<2>", "unknown_wrapper", "wrap.init", "frame<3>", "fix_block<7>",
			                        "fix_blockx[BlockSize:9]", "oversample<3>" })
			{
				input.source = "export { Graph:" + invalid + ":math.tanh; };";
				expect(!Graph::analyse(input, catalogue).errors.isEmpty(), invalid);
			}
		}

		if (shouldRunTest("Graph MIDI wrapper diagnostics"))
		{
			/** Setup: A leaf requiring MIDI, independent of compilation settings.
			 *  Scenario: Analyse mono routing and nested MIDI inside suppression in both voice modes.
			 *  Expected: Only missing routing is repairable; an inner midi cannot undo no_midi.
			 */
			namespace d = scriptnode::metadata;
			using Graph = scriptnode::dsl::Compiler;
			using F = Graph::Finding;
			d::Catalogue catalogue;
			expect(d::Catalogue::createBuiltin(catalogue).wasOk());
			d::Node leaf;
			leaf.factoryPath = "test.midi";
			leaf.needsMidiParent = true;
			expect(catalogue.add(leaf).wasOk());
			auto findings = [&](String prefix, bool poly)
			{
				Graph::Input input;
				input.graphId = "Routing";
				input.source = String("export { AllowPolyphonic:") + (poly ? "true" : "false")
				             + "; Graph:" + prefix + "test.midi; };";
				auto output = Graph::analyse(input, catalogue);
				expect(output.errors.isEmpty(), output.errors.isEmpty() ? input.source : output.errors[0].errorMessage);
				return output.findings;
			};
			auto mono = findings("", false);
			expect(mono.size() == 1 && mono.front().code == F::MissingMidiParent && mono.front().action == F::WrapMidiChain);
			expect(findings("midi:", false).empty());
			expect(findings("", true).empty());
			for (bool poly : { false, true })
			{
				auto blocked = findings("no_midi:midi:", poly);
				expect(blocked.size() == 1 && blocked.front().code == F::MissingMidiParent
				       && blocked.front().action == F::NoAction && blocked.front().suggestion.isEmpty());
			}
		}

		if (shouldRunTest("Cable findings"))
		{
			/** Setup: A catalogue with an additional MIDI-only, non-compilable node.
			 *  Scenario: Analyse incompatible contexts and typed fan-out without emitting a network.
			 *  Expected: Structured proposals survive grouping and never turn into hard errors.
			 */
			namespace d = scriptnode::metadata;
			using Graph = scriptnode::dsl::Compiler;
			using F = Graph::Finding;
			d::Catalogue catalogue;
			expect(d::Catalogue::createBuiltin(catalogue).wasOk());
			d::Node midi;
			midi.factoryPath = "test.midi";
			midi.needsMidiParent = true;
			midi.compilation = d::Node::Support::No;
			expect(catalogue.add(midi).wasOk());
			auto analyse = [&](String text)
			{
				Graph::Input input;
				input.graphId = "N";
				input.source = text;
				auto output = Graph::analyse(input, catalogue);
				expect(output.errors.isEmpty(), output.errors.isEmpty() ? String() : output.errors[0].errorMessage);
				return output;
			};
			auto model = analyse("export { Graph:core.fix_delay[@d]; Parameters:{ Rate[$hz] => @d.DelayTime; }; };");
			expect(model.model.cables.size() == 1 && model.model.cables[0].input == d::Unit::Hz
			       && model.model.cables[0].expected == d::Unit::Ms && model.model.cables[0].warning.isNotEmpty());
			Graph::Input editing;
			editing.graphId = "N";
			editing.source = "export { Graph:core.fix_delay[@d]; Parameters:{ Rate[$hz] => @d.DelayTime;"
			                 " Broken => { $hz -> } => @d.FadeTime; }; };";
			auto partial = Graph::analyse(editing, catalogue);
			expect(!partial.errors.isEmpty() && partial.model.cables.size() == 1);
			auto* symbol = partial.model.symbolAt(editing.source.indexOf("@d.DelayTime") + 1);
			expect(symbol && symbol->declaration.getStart() == editing.source.indexOf("@d]") + 1);
			auto context = analyse("export { AllowCompilation:true; AllowPolyphonic:false; Graph:test.midi; };");
			expect(context.findings.size() == 2 && context.findings[0].action == F::WrapMidiChain
			       && context.findings[1].code == F::CompilationForbidden);
			expect(analyse("export { Graph:test.midi; };").warnings.isEmpty());
			auto live = analyse("export { Graph:math.expr[Code:\"input * 2\"]; };");
			expect(live.findings.size() == 1 && live.findings[0].code == F::CompilationRequired);
			auto groups = analyse("using Bad { Graph:core.fix_delay[@d]; Parameters:{ Rate[$hz] => @d.DelayTime; }; };"
			                      "export { Graph:Bad[@a] -> Bad[@b]; };");
			expect(groups.findings.size() == 2 && groups.findings[0].argument == "Freq2Ms"
			       && groups.warnings.size() == 2 && groups.warnings[0].callstack.size() == 1);
			for (const auto& warning : groups.warnings)
				expect(warning.sourceType == hise::UriError::SourceType::None);
			auto nested = analyse("template Ratio<T> = control.pma => T.FreqRatio; template Outer<X> = Ratio<X>;"
			                      "export { Graph:Outer<@player> -> core.file_player[@player]; };");
			expect(nested.errors.isEmpty());
			Graph::Input bad;
			bad.graphId = "N";
			bad.source = "template Ratio<T> = control.pma => T.FreqRatio; template Outer<X> = Ratio<X>;"
			             "export { Graph:Outer<@d> -> core.fix_delay[@d]; };";
			auto issue = Graph::analyse(bad, catalogue).errors;
			expect(issue.size() == 1 && issue[0].charIndex == bad.source.indexOf("@d")
			       && issue[0].callstack.size() == 2 && issue[0].callstack.back().first == "Ratio");
			auto pma = analyse("export { Graph:control.pma_unscaled[@p] => @d.DelayTime -> core.fix_delay[@d];"
			                   "Parameters:{ Offset[$hz] => @p.Add; Value => @p; }; };");
			expect(pma.findings.size() == 1 && pma.findings.front().target == "d");
			auto match = analyse("export { Graph:core.fix_delay[@d] -> math.add[@a, Unit:hz];"
			                     "Parameters:{ Fade <=> @d.FadeTime; }; };");
			expect(match.findings.empty());
		}

#if !HISE_NO_GUI_TOOLS
		if (shouldRunTest("Native constructor property parity"))
		{
			/** Setup: Keep the legacy shared resource alive while safe pilot constructors register.
			 *  Scenario: Compare unambiguous properties against independently extracted qualified records.
			 *  Expected: Exact mode names, placement, raw inputs and output scaling agree independently.
			 */
			namespace d = scriptnode::metadata;
			namespace ids = scriptnode::PropertyIds;
			using Legacy = snex::cppgen::CustomNodeProperties;
			Legacy lifetime;
			d::Catalogue catalogue;
			auto r = d::Catalogue::createBuiltin(catalogue);
			expect(r.wasOk(), r.getErrorMessage());
			if (r.failed()) return;
			for (String path : { "control.input_toggle", "control.pma_unscaled", "control.minmax",
			                     "control.minmax2norm", "control.converter", "control.xfader", "control.unscaler" })
			{
				const auto* n = catalogue.find(path);
				if (!n) { expect(false, path); continue; }
				ValueTree tree(ids::Node), params(ids::Parameters);
				tree.setProperty(ids::FactoryPath, path, nullptr);
				tree.addChild(params, -1, nullptr);
				auto check = [&](const Identifier& id, bool expected)
				{
					expect(Legacy::nodeHasProperty(tree, id) == expected, path + ": " + id.toString());
				};
				check(ids::IsControlNode, n->controlNode == d::Node::Support::Yes);
				check(ids::OutsideSignalPath, n->outsideSignalPath == d::Node::Support::Yes);
				check(ids::UseUnnormalisedModulation, n->normalizedOutput == d::Node::Support::No);
				check(ids::HasModeTemplateArgument, n->native.modeNamespace.isNotEmpty());
				expect(Legacy::getModeNamespace(tree) == n->native.modeNamespace, path);
				for (const auto& p : n->parameters)
				{
					ValueTree input(ids::Parameter);
					input.setProperty(ids::ID, p.info.getId(), nullptr);
					params.addChild(input, -1, nullptr);
					expect(Legacy::isUnscaledParameter(input) == p.unscaled, path + "." + p.info.getId());
				}
			}
			auto envelope = catalogue.find("envelope.ahdsr");
			expect(envelope && Legacy::getModOutputs(Identifier("ahdsr")) == envelope->outputNames);
			expect(envelope && Legacy::nodeHasProperty(String("ahdsr"), ids::IsProcessingHiseEvent)
			       && envelope->processesEvents == d::Node::Support::Yes);
			expect(envelope && Legacy::nodeHasProperty(String("ahdsr"), ids::IsPolyphonic)
			       && envelope->polyphonic == d::Node::Support::Yes);
			auto ramp = catalogue.find("core.ramp");
			expect(ramp && Legacy::nodeHasProperty(String("ramp"), ids::UseRingBuffer) && ramp->native.ringBuffer);
		}
#endif

		if (shouldRunTest("Native target and mode declarations"))
		{
			/** Setup: Factory declarations without constructing host nodes or consulting the legacy registry.
			 *  Scenario: Reload fixed targets and mode metadata, then try inconsistent declarations.
			 *  Expected: Exact factory identity, target kind, config injection and mode namespace survive.
			 */
			namespace d = scriptnode::metadata;
			using Target = d::Node::Native::Target;
			struct Case { const char* path; Target target; bool config; };
			namespace s = scriptnode;
			using Global = s::NativeNodeFunctionMap::GlobalMod<1>;
			using Index = hise::runtime_target::indexers::fix_hash<1>;
			using Cable = s::routing::global_cable<Index, s::parameter::empty>;
			const Case cases[] = {
				{ "core.global_mod", targetKind(static_cast<Global*>(nullptr)), true },
				{ "core.matrix_mod", targetKind(static_cast<s::core::matrix_mod<1>*>(nullptr)), false },
				{ "core.pitch_mod", targetKind(static_cast<s::core::pitch_mod<1>*>(nullptr)), false },
				{ "core.extra_mod", targetKind(static_cast<s::core::extra_mod<1>*>(nullptr)), true },
				{ "envelope.global_mod_gate", targetKind(static_cast<s::envelope::global_mod_gate<1>*>(nullptr)), false },
				{ "envelope.extra_mod_gate", targetKind(static_cast<s::envelope::extra_mod_gate<1>*>(nullptr)), false },
				{ "math.neural", Target::NeuralNetwork, false },
				{ "routing.global_cable", targetKind(static_cast<Cable*>(nullptr)), false },
				{ "test.global_cable", Target::Undefined, false }
			};
			d::Catalogue catalogue, copy;
			for (const auto& c : cases)
				expect(catalogue.add(d::Factory::declaration(c.path)).wasOk(), c.path);
			expect(catalogue.addControl().wasOk());
			auto r = copy.load(JSON::parse(JSON::toString(catalogue.toJSON())));
			expect(r.wasOk(), r.getErrorMessage());
			if (r.failed()) return;
			for (const auto& c : cases)
			{
				auto n = copy.find(c.path);
				expect(n && n->native.fixedTarget == c.target && n->native.needsModConfig == c.config, c.path);
			}
			auto broken = catalogue.toJSON();
			for (auto& item : *broken["nodes"].getArray())
				if (item["factoryPath"].toString() == "core.global_mod")
					item["native"].getDynamicObject()->setProperty("fixedTarget", (int)Target::numRuntimeTargets);
			expect(copy.load(broken).failed());
			auto cable = copy.find("routing.global_cable");
			expect(cable && cable->controlNode == d::Node::Support::Yes && !cable->canAutoPlace());
			for (auto path : { "control.clone_cable", "control.clone_pack", "control.clone_forward" })
				expect(d::Factory::declaration(path).cloneCable == d::Node::Support::Yes, path);
			expect(d::Factory::declaration("container.clone").cloneCable == d::Node::Support::Unknown);
			expect(d::Factory::declaration("container.clone").native.fixedParameters);
			expect(d::Factory::declaration("routing.public_mod").native.publicMod);
			expect(d::Factory::declaration("routing.global_send").compilation == d::Node::Support::No);
			auto timer = d::Factory::declaration("control.timer");
			expect(timer.native.modeNamespace == "timer_logic" && timer.native.optionalSnex
			       && timer.native.voiceTemplateArgument);
			auto fader = copy.find("control.xfader");
			expect(fader && fader->native.modeNamespace == "faders" && !fader->native.voiceTemplateArgument);
			if (!fader) return;
			auto bad = *fader;
			bad.native.modeNamespace = "smoothers";
			expect(d::Catalogue().add(bad).failed());
			bad = *fader;
			bad.native.needsModConfig = true;
			expect(d::Catalogue().add(bad).failed());
		}

		if (shouldRunTest("Sparse modulation dispatch"))
		{
			/** Setup: Two active slots, declared indices 8 and 3, opposite to dense order.
			 *  Scenario: Apply native modulation swaps and call the matching original callbacks.
			 *  Expected: Each slot reaches its declared setter; missing or crossed remaps fail.
			 */
			namespace d = scriptnode::metadata;
			namespace m = scriptnode::modulation;
			auto node = d::Factory{ "test" }.node<SparseProbe>();
			m::ParameterProperties declared, dense;
			m::ConnectionInfo::List slots{ { 8, m::ParameterMode::ScaleOnly }, { 3, m::ParameterMode::AddOnly } };
			slots[0].connectionMode = m::ConnectionMode::Parameter;
			declared.fromConnectionList(slots);
			dense.fromConnectionList(slots);
			expect(declared.getNumUsed(2) == 2);
			expect(node.validateModulationRemap(declared, dense).failed());
			dense.swapParameterIndexes(8, 1);
			dense.swapParameterIndexes(3, 0);
			expect(node.validateModulationRemap(declared, dense).wasOk());
			SparseProbe probe;
			scriptnode::ParameterDataList original;
			probe.createParameters(original);
			for (int8 slot = 0; slot < 2; ++slot)
			{
				const auto position = dense.getParameterIndex(slot);
				if (!isPositiveAndBelow((int)position, (int)node.parameters.size())) { expect(false); return; }
				const auto& p = node.parameters[(size_t)position];
				for (const auto& entry : original)
					if (entry.info.getId() == p.info.getId()) entry.callback(0.25 + slot);
				expect(probe.lastIndex == declared.getParameterIndex(slot) && probe.lastValue == 0.25 + slot);
			}
			dense.swapParameterIndexes(0, 1);
			expect(node.validateModulationRemap(declared, dense).failed());
		}

		if (shouldRunTest("Published native family bindings"))
		{
			/** Setup: Cold builtin catalogue and mapped native functions.
			 *  Scenario: Compare handwritten type spellings, channels and parameter dispatch.
			 *  Expected: Both voice forms resolve independently of host fallback. Graph-only types stay unbound.
			 */
			namespace d = scriptnode::metadata;
			using Map = scriptnode::NativeNodeFunctionMap;
			d::Catalogue catalogue;
			auto result = d::Catalogue::createBuiltin(catalogue);
			expect(result.wasOk(), result.getErrorMessage());
			int records = 0, imports = 0;
			for (const auto& entry : catalogue.entries())
			{
				const auto& n = entry.second;
				if (n.kind != d::Node::Wrapper)
				{
					++records;
					expect(n.voicePolicy != d::Node::VoicePolicy::Unknown, entry.first);
				}
				if (n.kind != d::Node::Leaf || n.snexInclude.isEmpty()) continue;
				++imports;
				const auto type = n.configuration.snex.type;
				expect(type == entry.first.replace(".", "::"), entry.first);
				// Mono math aliases still require an explicit SNEX voice argument.
				const bool plain = n.snexInclude == "math"
					? type == "math::map" || type == "math::table" || type == "math::pack"
					: n.voicePolicy != d::Node::VoicePolicy::Separate;
				for (int voices : { 1, NUM_POLYPHONIC_VOICES })
				{
					const auto key = plain ? type : type + "<" + String(voices) + ">";
					auto info = Map::getNodeInfo(key);
					expect(info != nullptr, key);
					if (!info) continue;
					auto setters = n.validateNativeSetters(*info);
					expect(setters.wasOk(), key + ": " + setters.getErrorMessage());
					for (int channels : { 1, 2 })
					{
						const bool supported = (n.snexChannels & channels) != 0;
						const auto suffix = String(channels) + "_";
						expect((info->findFunction("process_vp_ProcessData_" + suffix) != nullptr) == supported, key);
						expect((info->findFunction("processFrame_vp_span_float_" + suffix) != nullptr) == supported, key);
					}
					if (plain) break;
				}
			}
			expectEquals(records, 181); // 153 leaves and 28 containers in this catalogue snapshot.
			for (auto path : { "core.snex_osc", "core.snex_node", "core.snex_shaper", "core.faust", "math.neural" })
			{
				auto* host = catalogue.find(path);
				expect(host && host->snexExclusion != d::Node::SnexExclusion::None
				       && host->compilation != d::Node::Support::No && host->snexInclude.isEmpty(), path);
			}
			auto* clone = catalogue.find("container.clone");
			expect(clone && clone->kind == d::Node::Container && clone->snexExclusion == d::Node::SnexExclusion::None
			       && clone->findParameter("NumClones") && clone->findParameter("SplitSignal"));
			expectEquals(imports, 70);
			for (auto id : { "control.ppq", "core.clock_ramp" })
			{
				auto source = catalogue.find(id);
				auto tempo = source ? source->findParameter("Tempo") : nullptr;
				expect(tempo && tempo->names[(int)tempo->info.defaultValue] == "1/4", id);
			}
			auto pitch = catalogue.find("fx.pitch_shift");
			expect(pitch && pitch->snexInclude.isEmpty() && !pitch->hasCallback(d::Callback::ProcessFrame));
			expect(!Map::getNodeInfo("fx::pitch_shift<1>"));
		}

		if (shouldRunTest("Qualified native registration traits"))
		{
			/** Setup: Two pairs of native registrations share bare IDs.
			 *  Scenario: Extract and reload them in both orders, with fixed and mono-only registrations.
			 *  Expected: Qualified facts survive independently, without a legacy property query.
			 */
			namespace d = scriptnode::metadata;
			namespace s = scriptnode;
			using V = d::Node::VoicePolicy;
			using S = d::Node::Support;
			using I = d::Callback::Implementation;
			using Empty = s::parameter::empty;
			using Control = s::control::intensity<1, Empty>;
			using PolyControl = s::control::intensity<NUM_POLYPHONIC_VOICES, Empty>;

			String baseline;
			for (bool reverse : { false, true })
			{
				d::Catalogue catalogue;
				auto addMath = [&]()
				{
					d::Factory maths{ "math" };
					using Poly = s::math::intensity<NUM_POLYPHONIC_VOICES>;
					expect(catalogue.add(maths.registeredNode<s::math::intensity<1>, Poly>()).wasOk());
					using Table = s::wrap::data<s::math::table, s::data::external::table<7>>;
					expect(catalogue.add(maths.registeredNode<Table>()).wasOk());
				};
				if (reverse) addMath();
				expect(catalogue.add(d::Factory{ "control" }.registeredNode<Control, PolyControl>()).wasOk());
				auto table = d::Factory{ "core" }.registeredNode<s::core::table>();
				table.modulationOutput = table.needsModulationWrapper = true;
				expect(catalogue.add(table).wasOk());
				if (!reverse) addMath();
				expect(catalogue.add(d::Factory{ "math" }.registeredNode<s::math::abs<1>>()).wasOk());
				expect(catalogue.addFx().wasOk());
				auto text = JSON::toString(catalogue.toJSON());
				if (reverse) expect(text == baseline);
				else baseline = text;
				d::Catalogue loaded;
				auto r = loaded.load(JSON::parse(text));
				expect(r.wasOk(), r.getErrorMessage());
				if (r.failed()) return;
				auto control = loaded.find("control.intensity");
				auto math = loaded.find("math.intensity");
				expect(control && control->controlNode == S::Yes && control->outsideSignalPath == S::Yes);
				expect(math && math->controlNode == S::Unknown && math->outsideSignalPath == S::Unknown);
				auto coreTable = loaded.find("core.table");
				auto mathTable = loaded.find("math.table");
				expect(coreTable && coreTable->needsModulationWrapper && mathTable && !mathTable->needsModulationWrapper);
				expect(mathTable && mathTable->externalSlots.count("Tables") && mathTable->externalSlots.at("Tables") == 1);
				auto haas = loaded.find("fx.haas");
				expect(haas && haas->fixedChannels == 2 && haas->voicePolicy == V::Separate
				       && haas->snexChannels == d::Node::Stereo);
				auto absolute = loaded.find("math.abs");
				expect(absolute && absolute->voicePolicy == V::MonoFallback && !absolute->illegalPoly);
				auto reverb = loaded.find("fx.reverb");
				expect(reverb && reverb->voicePolicy == V::Illegal && reverb->illegalPoly);
				if (!reverb) return;
				auto invalid = *reverb;
				invalid.processesEvents = S::Yes;
				expect(d::Catalogue().add(invalid).failed());
				invalid = *reverb;
				invalid.voicePolicy = V::Shared;
				expect(d::Catalogue().add(invalid).failed());
			}

			/** Setup: An inherited empty prepare, an override and sparse native indices.
			 *  Scenario: Compare the effective declaring classes and reload a sparse declaration.
			 *  Expected: Never classify the override as inherited or renumber the declared indices.
			 */
			using XY = s::control::xy<s::parameter::list<Empty, Empty>>;
			d::Factory controls{ "control" };
			auto xy = controls.node<XY>();
			auto toggle = controls.node<s::control::input_toggle<1, Empty>>();
			expect(xy.callbacks.size() == 1 && xy.callbacks.front().implementation == I::Empty);
			expect(toggle.callbacks.size() == 1 && toggle.callbacks.front().implementation == I::Active);
			expect(xy.outputNames == StringArray{ "X", "Y" });
			// sliderbank's virtual initialise expects the host list hook even for zero slots.
			struct List : s::parameter::empty_list
			{
				void initialise(s::ObjectWithValueTree*) { jassertfalse; }
				void callWithRuntimeIndex(int, double) { jassertfalse; }
			};
			auto branch = controls.node<s::control::branch_cable<1, List>>();
			auto bank = controls.node<s::control::sliderbank<List>>();
			for (const auto* n : { &branch, &bank })
			{
				auto count = n->findProperty("NumParameters");
				expect(n->hasSwitchOutputs() && count && count->minimum == 0 && (int)count->defaultValue == 0);
				expect(d::Catalogue().add(*n).wasOk());
			}
			expect(xy.parameters.size() == 2);
			if (xy.parameters.size() != 2) return;
			xy.factoryPath = "test.sparse";
			xy.parameters[0].info.index = 3;
			xy.parameters[1].info.index = 8;
			d::Catalogue sparse, copy;
			expect(sparse.add(xy).wasOk());
			expect(copy.load(JSON::parse(JSON::toString(sparse.toJSON()))).wasOk());
			auto saved = copy.find("test.sparse");
			expect(saved && saved->parameters.size() == 2 && saved->parameters[0].info.index == 3
			       && saved->parameters[1].info.index == 8);
			xy.parameters[1].info.index = 3;
			expect(d::Catalogue().add(xy).failed());

			/** Setup: The native map carries named setters and their declared indices.
			 *  Scenario: Reorder bindings, then mismatch the index, pointer or sanitized label.
			 *  Expected: Order is irrelevant; unverifiable dispatch fails without touching the map.
			 */
			auto native = s::NativeNodeFunctionMap::getNodeInfo("fx::reverb");
			auto node = d::Factory{ "fx" }.node<s::fx::reverb>();
			expect(native && native->parameters.size() >= 2);
			if (!native || native->parameters.size() < 2) return;
			auto bindings = *native;
			std::reverse(bindings.parameters.begin(), bindings.parameters.end());
			expect(node.validateNativeSetters(bindings).wasOk());
			bindings.parameters.front().index = -1;
			expect(node.validateNativeSetters(bindings).failed());
			bindings = *native;
			bindings.parameters.front().function = nullptr;
			expect(node.validateNativeSetters(bindings).failed());
			node.parameters[0].info = {};
			node.parameters[1].info = {};
			node.parameters[0].info.setId("A B");
			node.parameters[1].info.setId("AB");
			expect(node.validateNativeSetters(*native).getErrorMessage().contains("ambiguous native setter"));
			auto follower = d::Factory{ "dynamics" }.node<s::dynamics::envelope_follower<1>>();
			expect(follower.processesEvents == S::No && follower.hasCallback(d::Callback::HandleHiseEvent));
			follower.processesEvents = S::Yes;
			expect(d::Catalogue().add(follower).failed());
			auto compressor = d::Factory{ "dynamics" }.node<s::dynamics::updown_comp>();
			expect(compressor.hasTail == S::No && compressor.suspendedOnSilence == S::Unknown);
		}

		if (shouldRunTest("Ordinary container composition"))
		{
			/** Setup: Reload physical container declarations without a graph or runtime factory.
			 *  Scenario: Resolve each specialization and reverse it with and without factory provenance.
			 *  Expected: Exact imports, canonical fixed factories, no clone, guessing or ambiguous results.
			 */
			namespace d = scriptnode::metadata;
			d::Catalogue catalogue, loaded;
			auto result = d::Catalogue::createBuiltin(catalogue);
			expect(result.wasOk(), result.getErrorMessage());
			if (result.failed()) return;
			result = loaded.load(JSON::parse(JSON::toString(catalogue.toJSON())));
			expect(result.wasOk(), result.getErrorMessage());
			if (result.failed()) return;
			NamedValueSet properties, context;
			properties.set("BlockSize", 64);
			properties.set("SmoothingTime", 20);
			context.set("NumChannels", 2);
			d::ContainerSpecialization s;
			String factory;
			int count = 0;
			for (const auto& entry : loaded.entries())
			{
				if (entry.second.composition.base == d::ContainerComposition::None) continue;
				++count;
				expect(loaded.resolveContainer(entry.first, properties, context, s).wasOk(), entry.first);
				expect(loaded.resolveContainerFactory(s, factory).wasOk() && factory == entry.first, entry.first);
			}
			expectEquals(count, 27);
			for (auto pair : { std::pair{ "midichain", "wrap.midi" }, { "no_midi", "wrap.no_midi" },
			                   { "modchain", "wrap.control_rate" }, { "soft_bypass", "bypass.smoothed" } })
				expect(loaded.resolveContainer(String("container.") + pair.first, properties, context, s).wasOk()
				       && s.wrapper == pair.second);
			expect(loaded.resolveContainer("container.soft_bypass", {}, {}, s).wasOk());
			expect((int)s.arguments["SmoothingTime"] == 20);
			s.factoryPath.clear();
			expect(loaded.resolveContainerFactory(s, factory).wasOk() && factory == "container.soft_bypass");
			expect(loaded.resolveContainer("container.clone", {}, {}, s).failed());
			expect(loaded.resolveContainer("container.framex_block", {}, {}, s).failed());
			expect(loaded.resolveContainer("container.framex_block", {}, context, s).wasOk());
			s.factoryPath.clear();
			expect(loaded.resolveContainerFactory(s, factory).wasOk() && factory == "container.frame2_block");
			expect(loaded.resolveContainer("container.fix_blockx", properties, {}, s).wasOk());
			s.factoryPath.clear();
			expect(loaded.resolveContainerFactory(s, factory).wasOk() && factory == "container.fix64_block");
			s.arguments.set("BlockSize", 512);
			expect(loaded.resolveContainerFactory(s, factory).failed());
			properties.set("BlockSize", 1024);
			expect(loaded.resolveContainer("container.fix_blockx", properties, {}, s).failed());
			expect(loaded.resolveContainer("container.oversample", {}, {}, s).wasOk());
			expect(s.arguments.contains("Factor") && (int)s.arguments["Factor"] == 0);
			s.factoryPath.clear();
			s.arguments.set("Factor", 1);
			expect(loaded.resolveContainerFactory(s, factory).failed());
			s.arguments.set("Factor", 4);
			expect(loaded.resolveContainerFactory(s, factory).wasOk() && factory == "container.oversample4x");
			auto duplicate = *loaded.find("container.oversample4x");
			duplicate.factoryPath = "container.duplicate";
			expect(loaded.add(duplicate).wasOk());
			expect(loaded.resolveContainerFactory(s, factory).failed());
		}

		if (shouldRunTest("Wrapper catalogue signatures"))
		{
			/** Setup: Builtin structural catalogue, without consulting help or runtime registrations.
			 *  Scenario: Reload JSON and inspect template order, access and target defaults.
			 *  Expected: All 22 wrappers survive; only the eight direct bindings advertise SNEX.
			 */
			namespace d = scriptnode::metadata;
			d::Catalogue catalogue, loaded;
			auto result = d::Catalogue::createBuiltin(catalogue);
			expect(result.wasOk(), result.getErrorMessage());
			if (result.failed()) return;
			result = loaded.load(JSON::parse(JSON::toString(catalogue.toJSON())));
			expect(result.wasOk(), result.getErrorMessage());
			if (result.failed()) return;
			StringArray direct{ "wrap.init", "wrap.data", "wrap.midi", "wrap.fix", "wrap.fix_block", "wrap.frame",
				"wrap.mod", "wrap.node" };
			int count = 0;
			for (const auto& entry : loaded.entries())
			{
				const auto& node = entry.second;
				if (node.kind != d::Node::Wrapper) continue;
				++count;
				const auto* descriptor = node.wrapperDescriptor();
				const auto& c = node.configuration;
				expect(descriptor && descriptor->childIndex() == c.cpp.childIndex, node.factoryPath);
				expect(c.snex.type.isNotEmpty() == direct.contains(node.factoryPath), node.factoryPath);
			}
			expectEquals(count, 22);
			auto mod = loaded.find("wrap.mod");
			auto midi = loaded.find("wrap.midi");
			expect(loaded.find("wrap.event") == nullptr);
			auto data = loaded.find("wrap.data");
			auto bypass = loaded.find("bypass.smoothed");
			expect(mod && mod->configuration.snex.childIndex == 1 && mod->configuration.arguments.size() == 1
				&& mod->configuration.arguments.front().id == Identifier("ParameterClass"));
			using Descriptor = d::WrapperDescriptor;
			expect(mod && mod->wrapperDescriptor()
				&& mod->wrapperDescriptor()->slots[0].constraint == Descriptor::Constraint::ParameterClass);
			auto frame = loaded.find("wrap.frame");
			expect(frame && frame->wrapperDescriptor() && frame->wrapperDescriptor()->nativeAlias != nullptr);
			expect(midi && midi->configuration.arguments.empty() && midi->configuration.snex.childIndex == 0
				&& midi->configuration.cpp.type == "wrap::midi" && midi->configuration.snex.type == "wrap::midi");
			expect(bypass && bypass->configuration.cpp.access == d::TargetBinding::GetSelf);
			d::BoundConfiguration bound;
			NamedValueSet values;
			expect(data && data->configuration.resolve(JSON::parse("[]"), values).wasOk());
			expect(data && data->configuration.cpp.bind(values, "T", bound).wasOk());
			expect(data && data->configuration.snex.bind(values, "T", bound).failed());
			values.set("DataHandler", "Handler");
			expect(data && data->configuration.snex.bind(values, "T", bound).wasOk());
			expect(bound.templateArguments.size() == 2 && bound.templateArguments[0].toString() == "T"
				&& bound.templateArguments[1].toString() == "Handler");
		}

		if (shouldRunTest("Structural catalogue pilot"))
		{
			/** Setup: Builtins plus a fixture with mixed template and setter configuration.
			 *  Scenario: Reload JSON, resolve aliases, inspect a modulation target and reject bad records.
			 *  Expected: No shared instance state, order and indices survive, invalid loads are atomic.
			 */
			namespace d = scriptnode::metadata;
			d::Catalogue catalogue;
			auto created = d::Catalogue::createBuiltin(catalogue);
			expect(created.wasOk(), created.getErrorMessage());
			if (created.failed()) return;
			d::Node colour;
			colour.factoryPath = "test.colour";
			colour.kind = d::Node::Wrapper;
			using A = d::ConfigurationArgument;
			using L = d::ConfigurationLayer;
			auto& c = colour.configuration;
			c.arguments = { { "amount", A::Number, {}, true }, { "mode", A::Enum, { "Soft" } }, { "quality" } };
			c.cpp.type = "test::colour";
			c.cpp.childIndex = 1;
			c.cpp.arguments = { { "quality", L::TemplateParameter, 0 }, { "mode", L::BeforePrepare, -1, "setMode" },
				{ "amount", L::BeforePrepare, -1, "setAmount" } };
			c.cpp.arguments[1].translations.set("Soft", "Mode::Soft");
			expect(catalogue.add(colour).wasOk());
			expect(catalogue.add(colour).failed());
			colour.factoryPath = "test.invalid";
			c.cpp.childIndex = 0;
			expect(catalogue.add(colour).failed());
			auto text = JSON::toString(catalogue.toJSON());
			d::Catalogue loaded;
			auto result = loaded.load(JSON::parse(text));
			expect(result.wasOk(), result.getErrorMessage());
			if (result.failed()) return;
			expect(JSON::toString(loaded.toJSON()) == text);
			auto record = loaded.find("test.colour");
			if (record == nullptr) { expect(false); return; }
			const auto& target = record->configuration.cpp;
			expect(target.childIndex == 1 && target.arguments[1].translations["Soft"].toString() == "Mode::Soft");
			expect(target.arguments[2].setter == "setAmount" && target.arguments[2].layer == L::BeforePrepare);
			NamedValueSet named, positional;
			expect(record->configuration.resolve(JSON::parse(R"({"quality":2,"mode":"Soft","amount":0.25})"), named).wasOk());
			expect(record->configuration.resolve(JSON::parse("[0.25,\"Soft\",2]"), positional).wasOk());
			expect(named == positional && named.size() == 3);
			d::BoundConfiguration bound;
			expect(target.bind(named, "core::gain<NV>", bound).wasOk());
			expect(bound.templateArguments.size() == 2 && (int)bound.templateArguments[0] == 2
				&& bound.templateArguments[1].toString() == "core::gain<NV>");
			expect(bound.setters.size() == 2 && bound.setters[0].method == "setMode"
				&& bound.setters[0].value.toString() == "Mode::Soft" && bound.setters[1].method == "setAmount");
			expect(record->configuration.snex.bind(named, "core::gain<NV>", bound).failed());
			expect(record->configuration.resolve(JSON::parse("[0.25,\"Bad\",2]"), positional).failed());
			auto delay = loaded.find("control.delay_cable");
			expect(delay && !delay->canAutoPlace() && delay->hasCallback(d::Callback::Process)
			       && delay->hasCallback(d::Callback::ProcessFrame));
			auto xfader = loaded.find("control.xfader");
			expect(xfader && xfader->findParameter("Value") && xfader->propertyValues("Mode").contains("RMS"));
			if (xfader)
			{
				expect(xfader->hasSwitchOutputs() && xfader->outputCountProperty == "NumParameters");
				expect(xfader->controlNode == d::Node::Support::Yes && xfader->polyphonic == d::Node::Support::No);
				auto mode = xfader->findProperty("Mode");
				expect(mode && mode->defaultValue.toString() == "Linear");
				if (mode)
				{
					StringArray expected{ "switcher", "linear", "overlap", "squared", "rms", "cosine",
					                      "cosine_half", "harmonics", "threshold" };
					expect(mode->choices.size() == expected.size());
					for (int i = 0; i < expected.size(); ++i)
					{
						auto type = "faders::" + expected[i];
						expect(mode->cppTypeFor(mode->choices[i]) == type);
						expect(mode->nameForCppType(type) == mode->choices[i]);
					}
					var choice = "CosineHalf";
					expect(mode->resolve(choice).wasOk() && choice.toString() == "Cosine Half");
					choice = "NotAMode";
					expect(mode->resolve(choice).failed());
				}
				auto count = xfader->findProperty(xfader->outputCountProperty);
				expect(count && count->minimum == 2 && count->maximum == 8 && (int)count->defaultValue == 2);
				auto invalid = *xfader;
				invalid.outputCountProperty = "Mode";
				expect(d::Catalogue().add(invalid).failed());
				invalid = *xfader;
				invalid.properties.back().cppTypes.set(0, "faders::linear");
				expect(d::Catalogue().add(invalid).failed());
				expect(d::Choices::index({ "A B", "AB " }, "AB") == -1);
				expect(d::Choices::index({ "A B", "AB" }, "AB") == 1);
				expect(xfader->documentation.summary.isNotEmpty() == (HISE_INCLUDE_SCRIPTNODE_DOCS != 0));
				expect(scriptnode::docs::markdown(*xfader).isNotEmpty() == (HISE_INCLUDE_SCRIPTNODE_DOCS != 0));
			}
			auto envelope = loaded.find("envelope.ahdsr");
			expect(envelope && envelope->findParameter("Gate") && envelope->outputNames.size() == 2
				&& envelope->outputNames[0] == "CV" && envelope->outputNames[1] == "Gate");
			if (envelope && xfader)
			{
				using Support = d::Node::Support;
				expect(envelope->controlNode == Support::Yes && envelope->polyphonic == Support::Yes);
				expect(envelope->processesAudio == Support::Yes && envelope->processesEvents == Support::Yes);
				expect(envelope->outsideSignalPath == Support::No && !envelope->canAutoPlace());
				for (auto id : { d::Callback::Prepare, d::Callback::Reset, d::Callback::Process,
				                 d::Callback::ProcessFrame, d::Callback::HandleHiseEvent })
					expect(envelope->hasCallback(id));
				expect(xfader->canAutoPlace());
				auto unknown = *xfader;
				unknown.processesEvents = Support::Unknown;
				expect(!unknown.canAutoPlace());
				auto invalid = *envelope;
				invalid.callbacks.clear();
				expect(d::Catalogue().add(invalid).failed());
				invalid = *envelope;
				invalid.documentation.members.push_back({ d::Documentation::OutputHelp, "Attack", "Bad output" });
				expect(d::Catalogue().add(invalid).failed());
				auto other = *envelope;
				other.factoryPath = "test.ahdsr";
				other.documentation = {};
				other.outputNames = StringArray{ "Left", "Right" };
				d::Catalogue isolated;
				expect(isolated.add(*envelope).wasOk() && isolated.add(other).wasOk());
				expect(isolated.find("envelope.ahdsr")->outputNames[1] == "Gate");
				expect(isolated.find("test.ahdsr")->outputNames[1] == "Right");
			}
			auto crossover = loaded.find("jdsp.jlinkwitzriley");
			expect(crossover && crossover->findParameter("Frequency") && crossover->findParameter("Type"));
			auto peak = loaded.find("core.peak");
			auto mul = loaded.find("math.mul");
			expect(peak && peak->modulationOutput && peak->needsModulationWrapper);
			expect(mul && mul->findParameter("Value") && mul->findParameter("Value")->info.index == 0);
			expect(mul && mul->configuration.resolve(JSON::parse("[]"), positional).wasOk());
			auto wrapper = loaded.find("wrap.oversample");
			expect(wrapper && wrapper->configuration.resolve(JSON::parse("[4]"), positional).wasOk());
			if (wrapper)
			{
				const auto& os = wrapper->oversampling;
				expect(os.dynamicFactory == "container.oversample" && os.xmlParameter == "Oversampling");
				expect(os.exponent(4) == 2 && os.exponent(3) == -1 && os.fixedFactories[1] == "container.oversample4x");
				auto factor = wrapper->findParameter("Factor");
				expect(factor && factor->names == StringArray{ "None", "2x", "4x", "8x", "16x" });
				auto invalid = *wrapper;
				invalid.oversampling.fixedFactories.remove(0);
				expect(d::Catalogue().add(invalid).failed());
			}
			expect(wrapper && wrapper->configuration.resolve(JSON::parse(R"({"Factor":4})"), named).wasOk());
			expect(named == positional);
			expect(wrapper && wrapper->configuration.cpp.bind(named, "math::mul<NV>", bound).wasOk());
			expect(bound.setters.empty() && (int)bound.templateArguments[0] == 4);
			auto ramp = loaded.find("core.ramp");
			auto send = loaded.find("routing.send");
			auto branch = loaded.find("container.branch");
			auto converter = loaded.find("control.converter");
			expect(ramp && ramp->native.ringBuffer && send && send->native.routing);
			expect(branch && branch->native.fixedParameters);
			expect(converter && converter->native.modeNamespace == "conversion_logic");
			auto manager = loaded.find("envelope.voice_manager");
			expect(manager && manager->hasCallback(d::Callback::HandleModulation) && !manager->modulationOutput
			       && manager->normalizedOutput == d::Node::Support::Unknown);
			if (manager)
			{
				auto invalid = *manager;
				invalid.needsModulationWrapper = true;
				expect(d::Catalogue().add(invalid).failed());
			}
			expect(manager && manager->findParameter("Kill Voice")
			       && manager->findParameter("Kill Voice")->info.index == -1);
			auto toggle = loaded.find("control.input_toggle");
			expect(toggle && toggle->callbacks.size() == 1
			       && toggle->callbacks[0].implementation == d::Callback::Implementation::Active);
			expect(toggle && toggle->parameters.size() == 3 && toggle->parameters[1].unscaled
				&& toggle->parameters[2].unscaled && !toggle->parameters[0].unscaled);
			if (mul)
			{
				auto duplicate = *mul;
				duplicate.factoryPath = "test.duplicate";
				duplicate.parameters.push_back(duplicate.parameters.front());
				expect(loaded.add(duplicate).failed());
			}
			using Help = d::Documentation;
			auto reverb = loaded.find("fx.reverb");
			expect(reverb && reverb->illegalPoly && reverb->findParameter("Width") && reverb->findParameter("Damping"));
			if (reverb)
			{
				expect(reverb->snexInclude == "fx" && reverb->configuration.snex.type == "fx::reverb");
				expect(reverb->documentation.get(Help::ParameterHelp, "Width").isEmpty());
				expect(reverb->documentation.get(Help::ParameterHelp, "Damping").isNotEmpty()
				       == (HISE_INCLUDE_SCRIPTNODE_DOCS != 0));
				expect(reverb->documentation.get(Help::CallbackHelp, "process").isNotEmpty()
				       == (HISE_INCLUDE_SCRIPTNODE_DOCS != 0));
				expect(reverb->documentation.empty() == (HISE_INCLUDE_SCRIPTNODE_DOCS == 0));
				auto copy = *reverb;
				copy.documentation.members = { { Help::ParameterHelp, "Dampening", "Invalid" } };
				expect(d::Catalogue().add(copy).failed());
				copy.documentation.members = { { Help::CallbackHelp, "process", "A" },
				                               { Help::CallbackHelp, "process", "B" } };
				expect(d::Catalogue().add(copy).failed());
			}
			// Check optional help round trips even in the structural-only playground.
			d::Node sample;
			sample.factoryPath = "test.documented";
			sample.callbacks.push_back({ d::Callback::Reset });
			sample.documentation.summary = "Test";
			sample.documentation.members.push_back({ Help::CallbackHelp, "reset", "Test callback" });
			d::Catalogue documented, restored;
			expect(documented.add(sample).wasOk());
			auto json = JSON::toString(documented.toJSON());
			expect(restored.load(JSON::parse(json)).wasOk());
			expect(JSON::toString(restored.toJSON()) == json);
			// Setup: raw input, automatable bounds. Scenario: cross and collapse the bounds.
			// Expected: clamped output, reversed direction and an invertible threshold.
			scriptnode::control::multilogic::minmax2norm rangeNode;
			rangeNode.setParameter<2>(12);
			rangeNode.setParameter<0>(6);
			expectEquals(rangeNode.getValue(), 0.5);
			rangeNode.setParameter<0>(15);
			expectEquals(rangeNode.getValue(), 1.0);
			rangeNode.setParameter<1>(16);
			expectEquals(rangeNode.getValue(), 0.25);
			rangeNode.setParameter<1>(12);
			rangeNode.setParameter<0>(12);
			expectEquals(rangeNode.getValue(), 1.0);
			rangeNode.setParameter<5>(1);
			expectEquals(rangeNode.getValue(), 0.0);
			auto retired = loaded.toJSON();
			expect((int)retired["schemaVersion"] == 4);
			expect(loaded.find("core.fix_delay")->findParameter("FadeTime")->unit == d::Unit::Samples);
			expect(loaded.find("filters.svf")->findParameter("Frequency")->unit == d::Unit::Hz);
			expect(loaded.find("control.pma_unscaled")->unitGroup.joinIntoString(",") == "Value,Add");
			expect(converter->conversions.size() == 14 && converter->conversion(d::Unit::MidiNorm, d::Unit::Hz));
			for (int version : { 2, 3 })
			{
				retired.getDynamicObject()->setProperty("schemaVersion", version);
				expect(loaded.load(retired).failed() && loaded.find("fx.reverb") == reverb);
			}
			auto bad = loaded.toJSON();
			bad.getDynamicObject()->setProperty("unexpected", 1);
			expect(loaded.load(bad).failed() && loaded.find("fx.reverb") != nullptr);
		}
	}
};
}
