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
	check("scriptnode/parameter_attachment", help.summary == "Applies gain." && help.warning == "Avoid clipping."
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
	check("scriptnode/reload", restored.load(catalogue.toJSON()).wasOk() && restored.find("test.gain")
	      && restored.find("test.gain")->documentation.warning == "Avoid clipping.");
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
	check("scriptnode/resolved_link", catalogue.validateJavadocLinks(source).wasOk());
	std::cout << count - failures << "/" << count << " passed\n";
	return failures ? 1 : 0;
}
}
