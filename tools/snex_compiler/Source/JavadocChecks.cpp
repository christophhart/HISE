// Included by the Debug CLI only. Never replace the process-wide builtin resources.
namespace snex::cli
{
/** Setup: Hizywizard-generated fixture and production metadata builders.
 *  Scenario: Finalize declarations with a local resource in both consumer contexts.
 *  Expected: Exact prose, preserved facts and diagnostics without partial registrations.
 */
static int testJavadoc(const juce::File& fixture)
{
	using namespace docs;
	using namespace juce;
	using Helpers = docs::Helpers;
	using juce::String;
	MemoryBlock bytes;
	if (!fixture.loadFileAsData(bytes))
	{
		std::cerr << "Generate the fixture with hizywizard tools/snex_compiler/tests/javadoc/Hizyfile first\n";
		return 1;
	}
	const hise::javadoc::Resource source(bytes);
	int count = 0, failures = 0;
	auto check = [&](const char* name, bool pass)
	{
		++count;
		if (!pass) ++failures;
		std::cout << (pass ? "PASS " : "FAIL ") << name << std::endl;
	};
	auto add = [](const String& type)
	{
		return Method("add").withArgument(type, "a", "").withArgument(type, "b", "Explicit.", 0)
			.withReturnType(type, "").withHint("Last.");
	};
	auto owner = Class("TestMath").withIntTemplateParameter("N", "", 2).withMember("float", "value", "")
		.withMethod(add("float")).withMethod(add("double"));
	Item::Ptr item;
	auto result = owner.bindMetadata(item, source);
	if (result.failed()) std::cerr << result.getErrorMessage() << std::endl;
	if (!item) return 1;
	auto text = [](const Item& parent, const char* id)
	{
		if (auto* field = Helpers::find(parent, id)) return field->description;
		return String();
	};
	auto* group = Helpers::find(*item, "$templateParameters");
	check("snex/class_attachment", item->description == "Arithmetic." && text(*item, "value") == "Exact field."
	      && group && text(*group, "N") == "Count.");
	const auto* exact = Helpers::find(*item, "add");
	if (!exact) return 1;
	check("snex/exact_overload", exact->description.startsWith("Float addition.") && text(*exact, "a") == "Float operand."
	      && text(*exact, "$returnType") == "The sum.");
	check("snex/fluent_precedence", text(*exact, "b") == "Explicit."
	      && Helpers::methodSignature(*exact) == "float add(float a, float b = 0)");
	check("snex/collection_merge", exact->admonitions.size() == 3 && exact->admonitions[0]->description == "Shared hint."
	      && exact->admonitions[1]->description == "Float warning." && exact->admonitions[2]->description == "Last.");
	auto other = item->children.getLast();
	check("snex/shared_method", other->description.startsWith("Shared addition.")
	      && text(*other, "a") == "First operand.");
	check("visibility/exact", !item->isInternal() && exact->isInternal() && !other->isInternal()
	      && Helpers::find(*item, "value") && Helpers::find(*item, "value")->isInternal());
	auto api = Helpers::createApiMetadata();
	auto* init = Helpers::find(*api, "wrap::init");
	check("visibility/pilot", init && init->isInternal() && Helpers::find(*init, "initialiser")
	      && Helpers::find(*init, "initialiser")->isInternal() && init->description.isNotEmpty());
	auto hidden = Class("Hidden").withVisibility(ApiVisibility::Internal)
		.withConstant("int", "Size", "", 4).withMethod(Method("Hidden")).toMetadata();
	auto* constants = Helpers::find(*hidden, "$constants");
	check("visibility/inherited", constants && Helpers::find(*constants, "Size")
	      && Helpers::find(*constants, "Size")->isInternal() && hidden->children.getLast()->isInternal());
	/** Setup: A public method returning an internal type and a partially hidden overload set.
	 *  Scenario: Project a fresh reference tree and serialize it through the production adapter.
	 *  Expected: Exact symbolic spelling survives, with no hidden records or dangling links.
	 */
	auto reference = hise::ValidatedJSON::create({ { Item::Key::id, "Test" }, { Item::Key::type, "JSON" } });
	reference->children.add(hidden);
	reference->children.add(item);
	reference->children.add(Class("Factory").withMethod(Method("get").withReturnType("const Hidden&", "Value."))
		.withConstant("int", "Secret", "", 42, ApiVisibility::Internal).toMetadata());
	Helpers::retainPublicApi(*reference);
	check("visibility/reference", !Helpers::find(*reference, "Hidden") && !Helpers::find(*item, "value")
	      && Helpers::find(*item, "add") == other.get());
	auto document = docs::OpenAPI().createDocument(hise::ValidatedJSON(reference), "Test", "1");
	auto response = document["paths"]["/Factory/get"]["post"]["responses"]["200"];
	auto schema = response["content"]["application/json"]["schema"];
	auto serialized = JSON::toString(document);
	check("visibility/opaque", schema["x-snex-type"].toString() == "const Hidden&" && schema["type"].isVoid()
	      && !serialized.contains("$ref") && !serialized.contains("Secret")
	      && document["components"]["schemas"]["Hidden"].isVoid() && !document["paths"]["/TestMath/add"].isVoid());
	auto ordered = Method("add").withArgument("float", "a", "Earlier.")
		.withJavadoc("/** @param a: Inline.\n * @param b: Inline.\n */")
		.withArgument("float", "b", "Later.").withReturnType("float", "");
	result = Class("TestMath").withMember("float", "value", "").withIntTemplateParameter("N", "")
		.withMethod(ordered).bindMetadata(item, source, DocumentationContext::Autocomplete);
	auto* bound = item ? Helpers::find(*item, "add") : nullptr;
	check("snex/explicit_javadoc_order", result.wasOk() && bound && text(*bound, "a") == "Inline."
	      && text(*bound, "b") == "Later.");
	auto examples = Class("ExampleTest").withExample("first();")
		.withJavadoc("/** @example `second();` */").withExample("third();");
	check("snex/example_order", examples.bindMetadata(item, source).wasOk()
	      && item->example == "first();\n\nsecond();\n\nthird();");
	auto standalone = Method("standalone").withArgument("int", "a", "Earlier.")
		.withJavadoc("/** @param a: Inline. */").toMetadata();
	check("snex/standalone_inline", text(*standalone, "a") == "Inline.");
	check("snex/namespace", Class("NamespaceTest").bindMetadata(item, source).wasOk()
	      && item->description == "Namespace help.");
	check("snex/unknown_member", Class("Broken").bindMetadata(item, source).getErrorMessage().contains("typo"));
	check("snex/ambiguity", Class("Ambiguous").withMethod(Method("call").withArgument("float", "x", ""))
	      .bindMetadata(item, source).getErrorMessage().containsIgnoreCase("ambiguous"));
	check("snex/unresolved_link", Class("BadLink").bindMetadata(item, source)
	      .getErrorMessage().contains("Missing.symbol"));

	namespace md = scriptnode::metadata;
	md::Node node;
	node.factoryPath = "test.gain";
	node.fallbackSummary = "Third-party description.";
	node.modulationOutput = true;
	node.outputNames.add("Gain");
	node.callbacks.push_back({ md::Callback::Prepare });
	node.callbacks.push_back({ md::Callback::Process });
	node.snexChannels = md::Node::Mono | md::Node::Stereo;
	node.configuration.snex.type = "test::gain";
	auto& p = node.parameters.emplace_back();
	p.info.setId("Gain");
	p.info.setRange({ -60.0, 6.0 });
	p.info.defaultValue = -3.0;
	p.unit = md::Unit::Db;
	md::Catalogue catalogue;
	result = catalogue.add(node, source);
	if (result.failed()) std::cerr << result.getErrorMessage() << std::endl;
	auto* gain = catalogue.find("test.gain");
	if (!gain) return 1;
	const auto& help = gain->documentation;
	using Help = md::Documentation;
	check("scriptnode/parameter_attachment", help.summary == "Applies gain."
	      && help.get(Help::ParameterHelp, "Gain") == "Gain in decibels."
	      && help.get(Help::OutputHelp, "Gain") == "Output signal.");
	auto* param = gain->findParameter("Gain");
	check("scriptnode/structural_preservation", param && param->unit == md::Unit::Db && param->info.defaultValue == -3.0
	      && param->info.toRange().rng.start == -60.0 && param->info.toRange().rng.end == 6.0);
	check("scriptnode/callback", help.get(Help::CallbackHelp, "prepare") == "Initialise gain.");
	auto native = docs::nodes::project(*gain, scriptnode::NativeNodeInfo{}).toMetadata();
	check("scriptnode/callback_merge", text(*native, "prepare")
	      == "Configures the node before processing.\n\nInitialise gain.");
	StringArray processes;
	for (auto field : native->children)
		if (field->id.toString() == "process") processes.add(Helpers::methodSignature(*field));
	check("scriptnode/real_overloads", processes.joinIntoString(";")
	      == "void process(ProcessData<1>& data);void process(ProcessData<2>& data)");
	md::Catalogue restored;
	const auto wire = JSON::toString(catalogue.toJSON());
	check("scriptnode/reload", restored.load(JSON::parse(wire)).wasOk() && restored.find("test.gain")
	      && JSON::toString(restored.toJSON()) == wire);
	auto copy = restored.find("test.gain");
	if (!copy) return 1;
	const auto& rich = copy->documentation;
	check("scriptnode/structured_records", rich.details == "Operates in place." && rich.notes.size() == 2
	      && rich.notes[0].kind == "warning" && rich.notes[0].body == "Avoid clipping."
	      && rich.notes[1].kind == "hint" && rich.notes[1].title == "Level"
	      && rich.examples.size() == 1 && rich.examples[0].code == "test.gain[Gain:0]"
	      && rich.tags.joinIntoString(",") == "gain,level");
	auto malformed = JSON::parse(wire);
	auto note = malformed["nodes"][0]["documentation"]["admonitions"][0];
	if (!note.isObject()) return 1;
	note.getDynamicObject()->setProperty("kind", "unknown");
	check("scriptnode/invalid_admonition", restored.load(malformed).failed() && restored.find("test.gain") == copy);
	const auto rendered = scriptnode::docs::markdown(*copy);
	check("scriptnode/rich_help", rendered.contains("Operates in place.") && rendered.contains("Avoid clipping.")
	      && rendered.contains("Level: Start at unity.") && rendered.contains("test.gain[Gain:0]")
	      && rendered.contains("gain, level") && !rendered.contains(" | Operates in place."));
	node.documentation.members.push_back({ Help::ParameterHelp, "Gain", "Explicit." });
	md::Catalogue explicitHelp;
	check("scriptnode/override", explicitHelp.add(node, source).wasOk()
	      && explicitHelp.find("test.gain")->documentation.get(Help::ParameterHelp, "Gain") == "Explicit.");
	node.factoryPath = "test.invalid";
	check("scriptnode/unknown_member", catalogue.add(node, source).getErrorMessage().contains("Missing")
	      && !catalogue.find(node.factoryPath));
	node.factoryPath = "test.forward";
	check("scriptnode/forward_reference", catalogue.add(node, source).wasOk());
	check("scriptnode/unresolved_link", catalogue.validateJavadocLinks(source)
	      .getErrorMessage().contains("test.undocumented"));
	node.factoryPath = "test.undocumented";
	check("scriptnode/missing_help", catalogue.add(node, source).wasOk());
	auto missing = catalogue.find(node.factoryPath);
	check("scriptnode/legacy_fallback", missing && missing->documentation.summary == node.fallbackSummary);
	check("scriptnode/resolved_link", catalogue.validateJavadocLinks(source).wasOk());
	/** Setup: The three production scriptnode documentation pilots.
	 *  Scenario: Round-trip through JSON text, then try retired catalogue versions.
	 *  Expected: Keep authored help, generated choices and overloads, and reject v2 and v3 atomically.
	 */
	md::Catalogue pilots, loaded;
	if (auto r = md::Catalogue::createBuiltin(pilots); r.failed())
	{
		std::cerr << r.getErrorMessage() << std::endl;
		return 1;
	}
#if HISE_INCLUDE_GRAPH_PREPROCESSOR
	/** Setup: Graph-local declarations with a discontinuity in the original document map.
	 *  Scenario: Inspect aliases, a template use, inline nodes and a malformed documentation tag.
	 *  Expected: Exact original spans, independent prose and non-blocking findings.
	 */
	using Graph = scriptnode::dsl::Compiler;
	Graph::Input graph;
	graph.graphId = "Docs";
	graph.source = "// @param literal\r\nconst value Level = 1;\r\n"
		"/** Alias. */ using Copy = Level;\n"
		"/** Pair.\n * @param T: Element.\n * @unknown text\n */ template Pair</** Type. */ T> = T -> T;\n"
		"export /** Stage. */ core.gain[@stage] -> math.clear[@other];";
	const auto original = [&](int i) { return 73 + i + (i >= graph.source.indexOf("@param T") ? 18 : 0); };
	for (int i = 0; i <= graph.source.length(); ++i) graph.originalIndices.add(original(i));
	const auto analysis = Graph::analyse(graph, pilots);
	auto symbol = [&](const String& token) { return analysis.model.symbolAt(original(graph.source.indexOf(token))); };
	auto level = symbol("Level");
	auto alias = symbol("Copy");
	check("graph/plain_alias", level && level->description.isEmpty() && level->comment.isEmpty() && !level->documentation
	      && alias && alias->description == "Alias." && alias != level
	      && analysis.model.symbolAt(original(graph.source.lastIndexOf("Level"))) == level);
	auto pair = symbol("Pair<");
	auto formal = symbol("T ->");
	check("graph/template", formal && formal->description == "Type." && formal->formalScope.contains(
	      original(graph.source.indexOf("T ->"))) && pair && pair->description == "Pair.");
	auto report = pair ? pair->documentation : nullptr;
	check("graph/mapped_report", analysis.errors.isEmpty() && report && !report->annotations.isEmpty()
	      && report->annotations[0].nameSpan.start.charIndex == original(graph.source.indexOf("T: Element"))
	      && report->findings.size() == 1
	      && report->findings[0].span.start.charIndex == original(graph.source.indexOf("@unknown"))
	      && pair->comment.getStart() == original(graph.source.indexOf("/** Pair"))
	      && pair->comment.getEnd() == original(graph.source.indexOf(" template Pair")));
	check("graph/inline", symbol("stage]") && symbol("stage]")->description == "Stage."
	      && symbol("other]") && symbol("other]")->comment.isEmpty());

	/** Setup: Separate blocks with repeated names, a broken declaration and a parameter interface.
	 *  Scenario: Recover, then compile a node with an explicit Comment override.
	 *  Expected: No stale prose, no cross-block binding and unchanged network comments.
	 */
	graph.originalIndices.clear();
	graph.source = "export { /** Level. */ Level; /* @unknown */ Next; };";
	const auto parameters = Graph::parameters(graph);
	auto first = parameters.model.symbolAt(graph.source.indexOf("Level;"));
	auto next = parameters.model.symbolAt(graph.source.indexOf("Next;"));
	check("graph/interface", parameters.errors.isEmpty() && first && first->description == "Level."
	      && next && next->description.isEmpty() && next->comment.isEmpty() && !next->documentation);
	graph.source = "template Bad<T> = /** Lost. */ ; using Pair = core.gain; export Pair;";
	const auto recovered = Graph::analyse(graph, pilots);
	auto clean = recovered.model.symbolAt(graph.source.lastIndexOf("Pair"));
	check("graph/recovery", !recovered.errors.isEmpty() && clean && clean->comment.isEmpty()
	      && clean->declaration.getStart() == graph.source.indexOf("Pair"));
	graph.source = "export /** Keep me */ core.gain -> /** Help. */ math.clear[Comment:\"Explicit\"]"
		" -> /** Stale. */ // core.gain ->\nmath.clear -> /* private */ core.gain;";
	const auto network = Graph::compile(graph, pilots);
	auto children = network.network.getChild(0).getChildWithName("Nodes");
	check("graph/network_comments", network.errors.isEmpty() && children.getChild(0)["Comment"].toString() == "Keep me"
	      && children.getChild(1)["Comment"].toString() == "Explicit" && children.getNumChildren() == 4
	      && children.getChild(2)["Comment"].toString().isEmpty() && children.getChild(3)["Comment"].toString().isEmpty());

	/** Setup: A directly exported public stage and a mix of matched and transformed inputs.
	 *  Scenario: Inspect the linked interface with explicit, absent and unresolved help.
	 *  Expected: Exact canonical IDs win, only direct matches inherit, and bad links stay errors.
	 */
	auto stageHelp = [&](const String& body, bool valid, const String& expected)
	{
		graph.source = body + " export @stage;";
		const auto result = Graph::analyse(graph, pilots);
		auto* stage = result.model.symbolAt(graph.source.lastIndexOf("stage"));
		if (result.errors.isEmpty() != valid || !stage || stage->publicParameters.size() != 1) return false;
		const auto& help = stage->publicParameters.front().description;
		return expected.isEmpty() ? help.isEmpty() : help.contains(expected);
	};
	const String gainStage = "define @stage { Graph: core.gain[@gain]; Parameters: { Volume ";
	check("graph/direct_export", stageHelp(gainStage + "<=> @gain.Gain; }; };", true, "core.gain.Gain"));
	check("graph/exact_id", stageHelp("/** @param Volume: Wrong.\n * @param Vol ume: Exact. */ " + gainStage
	      + "[ID:\"Vol ume\"] <=> @gain.Gain; }; };", true, "Exact."));
	check("graph/ordinary", stageHelp(gainStage + "=> @gain.Gain; }; };", true, {}));
	check("graph/raw", stageHelp(gainStage + "|=> @gain.Gain; }; };", true, {}));
	check("graph/transformed", stageHelp("define @stage { Graph: core.fix_delay[@d]; "
	      "Parameters: { Rate[$hz] <=> { $hz -> $ms } => @d.DelayTime; }; };", true, {}));
	check("graph/first_match", stageHelp("define @stage { Graph: core.gain[@a] -> core.gain[@b]; "
	      "Parameters: { Volume <=> (@a.Gain, @b.ResetValue); }; };", true, "core.gain.Gain"));
	check("graph/unresolved", stageHelp(gainStage + "<=> @missing.Gain; }; };", false, {}));
	check("graph/cycle", stageHelp("define @loop { Graph: math.clear; Parameters:{ Value <=> @loop.Value; }; }; "
	      "define @stage { Graph: @loop -> math.clear; Parameters:{ Volume <=> @loop.Value; }; };", false, {}));
#endif
#if HISE_INCLUDE_SNEX_PREPROCESSOR
	/** Setup: A documented function after inactive source with a recoverable tag error.
	 *  Scenario: Inspect its declaration and comment in the same diagnostics snapshot.
	 *  Expected: Exact original spans, no inactive entries and no blocking documentation errors.
	 */
	/** Setup: A public type with a hidden constructor and one hidden overload, and an internal type.
	 *  Scenario: Inspect live declaration metadata including unannotated children.
	 *  Expected: Visibility does not leak to siblings or depend on language access.
	 */
	const String library = "struct Visible { /** @internal */ Visible() {}\n"
		"/** @internal */ int run(int x) { return x; }\n"
		"float run(float x) { return x; } private: int local = 0; };\n"
		"/** @internal */ struct Hidden { int value = 0; struct Nested { int field = 1; }; };\n"
		"enum Options { /** @internal */ First, Second };\n";
	auto visibilityReport = jit::Diagnostics::createReport({ library, {} });
	StringArray internalNames, publicNames;
	auto collectVisibility = [&](auto& visit, const hise::UriLocationTree& node) -> void
	{
		for (auto child : node)
		{
			auto& names = child->data->getProperty("apiVisibility").toString() == "internal"
				? internalNames : publicNames;
			names.add(child->id.toString());
			if (child->category == Identifier("struct") || child->category == Identifier("enum"))
				visit(visit, *child);
		}
	};
	if (visibilityReport->rootScope) collectVisibility(collectVisibility, *visibilityReport->rootScope);
	check("visibility/live", visibilityReport->errors.isEmpty() && visibilityReport->documentationWarnings.isEmpty()
	      && internalNames.joinIntoString(",") == "Visible,run,Hidden,value,Nested,field,First"
	      && publicNames.joinIntoString(",") == "Visible,run,local,Options,Second");
	const String live = "#if 0\r\n/** Hidden. */ int hidden;\r\n#endif\r\n"
		"/** Public.\r\n * @param sample: Signal.\r\n * @unknown text\r\n */\r\n"
		"float adjust(float sample) { return sample; }";
	auto liveReport = jit::Diagnostics::createReport({ live, {} });
	check("live/editor_warning", liveReport->documentationWarnings.size() == 1
	      && liveReport->documentationWarnings[0].sourceType == hise::UriError::None
	      && liveReport->documentationWarnings[0].errorType == hise::UriError::Warning
	      && liveReport->documentationWarnings[0].highlightLength == 8
	      && liveReport->documentationWarnings[0].charIndex == live.indexOf("@unknown"));
	check("live/declaration", liveReport->errors.isEmpty() && liveReport->documentation.size() == 1
	      && liveReport->documentation.front().declaration->id.toString() == "adjust");
	if (liveReport->documentation.size() == 1)
	{
		const auto& comment = liveReport->documentation.front().comment;
		check("live/original_spans", !comment.annotations.isEmpty() && comment.findings.size() == 1
		      && comment.annotations[0].nameSpan.start.charIndex == live.indexOf("sample:")
		      && comment.findings[0].span.start.charIndex == live.indexOf("@unknown"));
	}
#endif
#if HISE_INCLUDE_SNEX_PREPROCESSOR && HISE_INCLUDE_GRAPH_PREPROCESSOR
	/** Setup: A function immediately followed by a graph and no further SNEX tokens.
	 *  Scenario: Annotate and check the call in main using the original mixed source.
	 *  Expected: Both scans stop at the brace and retain the real call and its location.
	 */
	using Diagnostics = jit::Diagnostics;
	const String mixed = "int main()\n{\n return Math.abs(1);\n}\n\n#graph\n"
		"/** blablabla\n @param Value A custom value.\n*/\ndefine @noise = math.add;\n"
		"export { Graph: @noise; Parameters: { Dudel <=> @noise.Value; }; };\n#endgraph\n";
	Diagnostics::Source mixedSource { mixed, {} };
	mixedSource.baseLocation.uri = "Mixed.snex";
	auto mixedReport = Diagnostics::createReport(mixedSource);
	Diagnostics::annotateFunctionCalls(mixedReport);
	int checkedCalls = 0, annotatedCalls = 0;
	Array<Diagnostics::CheckFunction> checks;
	checks.add([&](Diagnostics::CallItem::Ptr call, hise::UriLocationTree::Ptr)
	{
		if (call->callSite.charIndex == mixed.indexOf("Math.abs")) ++checkedCalls;
		return hise::UriError::ok();
	});
	Diagnostics::performDiagnostics(mixedReport, checks);
	if (mixedReport->rootScope != nullptr)
		for (auto function : *mixedReport->rootScope)
			for (auto item : *function)
				if (item->category == Identifier("call") && item->charIndex == mixed.indexOf("Math.abs"))
					++annotatedCalls;
	check("live/graph_after_function", mixedReport->graphs.size() == 1 && checkedCalls == 1 && annotatedCalls == 1);
	check("live/graph_warning", mixedReport->errors.isEmpty() && mixedReport->blockIssues.isEmpty()
	      && mixedReport->documentationWarnings.size() == 1
	      && mixedReport->documentationWarnings[0].sourceType == hise::UriError::None
	      && mixedReport->documentationWarnings[0].charIndex == mixed.indexOf("Value A")
	      && mixedReport->documentationWarnings[0].highlightLength == String("Value A custom value.").length());
#endif
	const auto snapshot = JSON::toString(pilots.toJSON());
	check("pilot/v4_round_trip", (int)pilots.toJSON()["schemaVersion"] == 4
	      && loaded.load(JSON::parse(snapshot)).wasOk()
	      && JSON::toString(loaded.toJSON()) == snapshot);
	auto reverb = loaded.find("fx.reverb");
	auto fader = loaded.find("control.xfader");
	auto envelope = loaded.find("envelope.ahdsr");
	if (!reverb || !fader || !envelope) return 1;
	auto retired = JSON::parse(snapshot);
	for (int version : { 2, 3 })
	{
		retired.getDynamicObject()->setProperty("schemaVersion", version);
		check(version == 2 ? "pilot/v2_rejection" : "pilot/v3_rejection",
		      loaded.load(retired).failed() && loaded.find("fx.reverb") == reverb);
	}
	check("pilot/width", reverb->findParameter("Width")
	      && reverb->documentation.get(Help::ParameterHelp, "Width").isEmpty());
	auto projected = docs::nodes::project(*reverb, scriptnode::NativeNodeInfo{}).toMetadata();
	StringArray signatures;
	for (auto field : projected->children)
		if (field->id.toString() == "process") signatures.add(Helpers::methodSignature(*field));
	check("pilot/process", signatures == processes && text(*projected, "process")
	      == "Applies reverb in place without mixing in the dry signal.");
	check("pilot/choices", scriptnode::docs::markdown(*fader, "Mode").contains(
	      "Fade curve: Switch, Linear, Overlap, Squared, RMS, Cosine, Cosine Half, Harmonics, Threshold. "
	      "Default: `Linear`."));
	check("pilot/warning", fader->documentation.notes.size() == 2
	      && fader->documentation.notes[0].kind == "warning"
	      && fader->documentation.notes[1].kind == "hint"
	      && scriptnode::docs::markdown(*fader).contains("Harmonics mode can produce values above 1.0"));
	check("pilot/reset", text(*projected, "reset").contains("comb and allpass delay buffers")
	      && reverb->documentation.get(Help::CallbackHelp, "handleHiseEvent").isEmpty());
	auto hasHelp = [&](const String& path, Help::Kind kind, const String& id, const String& phrase)
	{
		auto node = loaded.find(path);
		return node && node->documentation.get(kind, id).contains(phrase);
	};
	using Support = md::Node::Support;
	for (const auto& entry : loaded.entries())
	{
		const auto& path = entry.first;
		const auto& node = entry.second;
		if (node.kind != md::Node::Leaf && node.kind != md::Node::Container) continue;
		if (node.kind == md::Node::Leaf)
		{
			// Clone logic is selected at runtime. All other builtin handlers have been reviewed.
			check(("events/" + path).toRawUTF8(),
			      (node.processesEvents == Support::Unknown) == (path == "control.clone_cable"));
		}
		const auto& help = node.documentation;
		check(("summary/" + path).toRawUTF8(), help.summary.isNotEmpty() && !help.tags.isEmpty());
		for (const auto& p : node.parameters)
		{
			const auto id = p.info.getId();
			if (path == "fx.reverb" && id == "Width") continue; // Withheld and checked by pilot/width.
			check(("parameter/" + path + "." + id).toRawUTF8(), help.get(Help::ParameterHelp, id).isNotEmpty());
		}
	}
	const auto* receiver = loaded.find("routing.global_receive");
	const auto* player = loaded.find("core.file_player");
	const auto* stretch = loaded.find("core.stretch_player");
	check("events/players", player && player->processesEvents == Support::Yes
	      && stretch && stretch->processesEvents == Support::No && stretch->findParameter("Prewarm"));
	check("events/global_receive", receiver && receiver->voicePolicy == md::Node::VoicePolicy::Separate
	      && receiver->processesEvents == Support::Yes
	      && hasHelp(receiver->factoryPath, Help::CallbackHelp, "handleHiseEvent", "read offset"));
	for (auto path : { "control.clone_cable", "control.clone_forward", "control.clone_pack", "dynamics.comp",
	                   "dynamics.envelope_follower", "dynamics.gate", "dynamics.limiter", "dynamics.updown_comp" })
	{
		auto node = loaded.find(path);
		check((String("output/") + path).toRawUTF8(), node && node->modulationOutput);
	}
	const auto* compressor = loaded.find("dynamics.updown_comp");
	const auto* rms = compressor ? compressor->findParameter("RMS") : nullptr;
	check("dynamics/rms_switch", rms && rms->names == StringArray{ "Off", "On" } && rms->info.defaultValue == 1);
	// Host factories can have help without a separate DSP record. Check their native endpoint names,
	// not the logical graph spelling (eg. Oversampling vs Factor).
	const auto& nativeHelp = scriptnode::docs::javadoc::getResource();
	const auto* reverbDoc = nativeHelp.find("node", "fx.reverb");
	check("search/qualified_tags", reverbDoc && reverbDoc->getTags().contains("spatial")
	      && !nativeHelp.find("node", "project.reverb") && !nativeHelp.find("node", "reverb"));
	for (String path : { "core.snex_node", "core.snex_osc", "core.snex_shaper", "core.faust", "math.neural" })
	{
		auto doc = nativeHelp.find("node", path);
		const bool deprecated = path.startsWith("core.snex_");
		check(path.toRawUTF8(), doc && doc->getDescription().isNotEmpty() && !loaded.find(path)
		      && doc->getDescription().startsWith("Deprecated:") == deprecated
		      && doc->getTags().contains("deprecated") == deprecated);
	}
	auto container = [&](String id, StringArray endpoints = {})
	{
		const auto path = "container." + id;
		auto doc = nativeHelp.find("node", path);
		check(path.toRawUTF8(), doc && doc->getDescription().isNotEmpty() && !doc->getTags().isEmpty());
		if (!doc) return;
		StringArray actual;
		for (const auto& member : doc->getMembers())
			if (member.kind != "callback" && member.description.isNotEmpty())
				actual.add(member.kind + ":" + member.id);
		check((path + "/members").toRawUTF8(), actual == endpoints);
		for (auto link : doc->getSeeAlso())
			check((path + "/" + link).toRawUTF8(), nativeHelp.find("node", link) != nullptr);
	};
	for (auto id : { "chain", "split", "multi", "sidechain", "modchain", "midichain", "no_midi", "offline",
	                 "frame1_block", "frame2_block", "framex_block" })
		container(id);
	for (int size = 8; size <= 256; size *= 2) container("fix" + String(size) + "_block");
	for (int factor = 2; factor <= 16; factor *= 2)
		container("oversample" + String(factor) + "x", { "param:FilterType" });
	container("oversample", { "param:Oversampling", "param:FilterType" });
	container("branch", { "param:Index" });
	container("clone", { "param:NumClones", "param:SplitSignal" });
	container("repitch", { "param:RepitchFactor", "param:Interpolation" });
	container("dynamic_blocksize", { "param:BlockSize" });
	container("fix_blockx", { "property:BlockSize" });
	container("soft_bypass", { "property:SmoothingTime" });
	check("container/callbacks", hasHelp("container.branch", Help::CallbackHelp, "handleHiseEvent", "selected")
	      && hasHelp("container.chain", Help::CallbackHelp, "process", "same audio buffer"));
	check("control/triggers", hasHelp("control.bang", Help::ParameterHelp, "Bang", "Each write above 0.5")
	      && hasHelp("control.midi_cc", Help::ParameterHelp, "EnableMPE", "does not use")
	      && hasHelp("control.delay_cable", Help::CallbackHelp, "processFrame", "one sample"));
	check("control/outputs", hasHelp("control.xy", Help::ParameterHelp, "X", "first output")
	      && hasHelp("control.xy", Help::OutputHelp, "X", "Horizontal control")
	      && hasHelp("control.branch_cable", Help::PropertyHelp, "NumParameters", "slots"));
	check("control/aliases", hasHelp("control.pack8_writer", Help::CallbackHelp, "setExternalData", "eight")
	      && hasHelp("control.minmax2norm", Help::ParameterHelp, "Value", "clipped")
	      && hasHelp("control.smoothed_parameter_unscaled", Help::CallbackHelp, "reset", "voice start"));
	check("sources/reset", hasHelp("core.gain", Help::CallbackHelp, "reset", "ResetValue")
	      && hasHelp("routing.receive", Help::CallbackHelp, "reset", "source cable"));
	check("sources/endpoint_kinds", hasHelp("envelope.simple_ar", Help::ParameterHelp, "Gate", "manually")
	      && hasHelp("envelope.simple_ar", Help::OutputHelp, "Gate", "release")
	      && hasHelp("routing.global_cable", Help::PropertyHelp, "Connection", "cable ID"));
	check("processors/reset", hasHelp("filters.convolution", Help::CallbackHelp, "reset", "predelay")
	      && hasHelp("filters.ring_mod", Help::CallbackHelp, "reset", "phase zero")
	      && hasHelp("jdsp.jdelay_thiran", Help::CallbackHelp, "reset", "allpass")
	      && hasHelp("dynamics.limiter", Help::CallbackHelp, "reset", "lookahead"));
	check("processors/public_ids", hasHelp("jdsp.jcompressor", Help::ParameterHelp, "Treshold", "dB")
	      && hasHelp("dynamics.comp", Help::ParameterHelp, "Threshhold", "dB")
	      && hasHelp("dynamics.gate", Help::ParameterHelp, "Ratio", "Unused")
	      && hasHelp("dynamics.updown_comp", Help::ParameterHelp, "RMS", "30 ms"));
	const auto& env = envelope->documentation;
	check("pilot/gate", env.get(Help::ParameterHelp, "Gate")
	      == "Opens or releases the envelope. Note events can also drive this input."
	      && env.get(Help::OutputHelp, "Gate")
	      == "Reports envelope activity, including the release tail. Connect to `@life.KillVoice`.");
	check("pilot/shared_callback", text(*projected, "prepare") == "Configures the node before processing."
	      && env.get(Help::CallbackHelp, "prepare") == "Updates envelope timing for the sample rate.");
	std::cout << count - failures << "/" << count << " passed\n";
	return failures ? 1 : 0;
}
}
