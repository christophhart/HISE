// Included by Main.cpp only when the embedded agent is enabled.
namespace
{
using namespace juce;

struct PlaygroundSynth
{
	// The registry validates the whole patch before entering the callback and serialises all access.
	var values = JSON::fromString(R"({"ReverbMix":0.25,"FilterCutoff":0.75,"Volume":0.5})");

	Result registerTools(hise::mcp::Registry& registry)
	{
		using Context = hise::mcp::Context;
		const auto empty = JSON::fromString(R"({"type":"object","properties":{},"additionalProperties":false})");
		const auto search = JSON::fromString(R"({
			"type":"object","properties":{"search":{"type":"string"}},"additionalProperties":false
		})");
		const auto controls = JSON::fromString(R"({
			"type":"object","properties":{"controls":{"type":"array","items":{"type":"string"}}},
			"required":["controls"],"additionalProperties":false
		})");
		const auto patch = JSON::fromString(R"({
			"type":"object","properties":{"values":{"type":"object","properties":{
				"ReverbMix":{"type":"number","minimum":0,"maximum":1},
				"FilterCutoff":{"type":"number","minimum":0,"maximum":1},
				"Volume":{"type":"number","minimum":0,"maximum":1}
			},"additionalProperties":false}},"required":["values"],"additionalProperties":false
		})");
		const auto presets = JSON::fromString(R"({
			"type":"object","properties":{"presets":{"type":"array","items":{"type":"string"}}},
			"required":["presets"],"additionalProperties":false
		})");
		const auto preset = JSON::fromString(R"({
			"type":"object","properties":{"name":{"type":"string","enum":["Init","Dark Fantasy"]}},
			"required":["name"],"additionalProperties":false
		})");

		auto listControls = [this](const Context&, const var& input, var& output)
		{
			const auto query = input["search"].toString().trim();
			Array<var> names;
			for (const auto& pair : values.getDynamicObject()->getProperties())
				if (query.isEmpty() || pair.name.toString().containsIgnoreCase(query))
					names.add(pair.name.toString());

			output = new DynamicObject();
			output.getDynamicObject()->setProperty("controls", names);
			return Result::ok();
		};

		if (auto r = registry.add("list_controls", "List normalized controls, optionally filtered by substring.",
		                          search, controls, listControls, { true }); r.failed())
			return r;

		auto getValues = [this](const Context&, const var&, var& output)
		{
			output = new DynamicObject();
			output.getDynamicObject()->setProperty("values", values);
			return Result::ok();
		};

		if (auto r = registry.add("get_values", "Read all current control values (0 to 1).",
		                          empty, patch, getValues, { true }); r.failed())
			return r;

		auto setValues = [this, getValues](const Context& context, const var& input, var& output)
		{
			const auto& changes = input["values"].getDynamicObject()->getProperties();
			if (changes.size() == 0)
				return Result::fail("Specify at least one control");

			auto next = values.clone();
			for (const auto& pair : changes)
				next.getDynamicObject()->setProperty(pair.name, pair.value);

			values = std::move(next);
			return getValues(context, input, output);
		};

		if (auto r = registry.add("set_values", "Set one or more normalized controls in a single atomic batch.",
		                          patch, patch, setValues, { false, hise::mcp::Confirmation::Never }); r.failed())
			return r;

		auto listPresets = [](const Context&, const var&, var& output)
		{
			output = JSON::fromString(R"({"presets":["Init","Dark Fantasy"]})");
			return Result::ok();
		};

		if (auto r = registry.add("list_presets", "List available synth presets.",
		                          empty, presets, listPresets, { true }); r.failed())
			return r;

		auto loadPreset = [this, init = values, getValues](const Context& context, const var& input, var& output)
		{
			values = input["name"].toString() == "Init" ? init
			         : JSON::fromString(R"({"ReverbMix":0.7,"FilterCutoff":0.2,"Volume":0.4})");
			return getValues(context, input, output);
		};

		return registry.add("load_preset", "Replace all control values with a named preset.",
		                    preset, patch, loadPreset);
	}
};

struct PlaygroundTranscript final : hise::ai::Agent::Listener
{
	explicit PlaygroundTranscript(const String& key) : apiKey(key) {}

	String redact(const String& text) const
	{
		return apiKey.isEmpty() ? text : text.replace(apiKey, "[redacted]");
	}

	void inferenceStarted(int index) override
	{
		std::cout << "Inference: " << index << std::endl;
	}

	void toolCalled(const String& name, const var& args) override
	{
		std::cout << "Call: " << redact(name) << " " << json(args) << std::endl;
	}

	void toolCompleted(const String& name, const var& result) override
	{
		std::cout << "Result: " << redact(name) << " " << json(result) << std::endl;
	}

	String json(const var& data) const { return redact(JSON::toString(data, true, 17)); }
	const String apiKey;
};
}

static int runAgentPlayground(int argc, char** argv)
{
	using namespace juce;
	using Agent = hise::ai::Agent;
	using State = Agent::Outcome::State;
	String prompt, provider, configPath;
	Agent::Config options;
	auto usage = []
	{
		std::cerr << "Usage: mcp_playground --prompt TEXT [--provider NAME] [--summarize]" << std::endl;
		return 1;
	};

	for (int i = 1; i < argc; ++i)
	{
		const String flag(argv[i]);
		if (flag == "--summarize" && !options.summarize)
		{
			options.summarize = true;
			continue;
		}

		if (++i >= argc)
			return usage();

		const auto value = String::fromUTF8(argv[i]);
		if (value.trim().isEmpty() || value.startsWith("--"))
			return usage();

		if (flag == "--prompt" && prompt.isEmpty())
			prompt = value;
		else if (flag == "--provider" && provider.isEmpty())
			provider = value;
		else if (flag == "--config" && configPath.isEmpty()) // Mock endpoint fixtures only.
			configPath = value;
		else
			return usage();
	}

	if (prompt.isEmpty())
		return usage();

	const auto file = configPath.isEmpty()
		? File::getSpecialLocation(File::userHomeDirectory).getChildFile(".hise/mcp_playground.json")
		: File::getCurrentWorkingDirectory().getChildFile(configPath);
	const auto config = JSON::parse(file);
	if (provider.isEmpty() && config["default"].isString())
		provider = config["default"].toString();

	const auto entry = provider.isEmpty() ? var() : config["providers"][Identifier(provider)];
	if (!entry["baseUrl"].isString() || entry["baseUrl"].toString().trim().isEmpty()
	    || !entry["model"].isString() || entry["model"].toString().trim().isEmpty()
	    || (entry.hasProperty("apiKey") && !entry["apiKey"].isString())
	    || (entry.hasProperty("reasoning_effort") && !entry["reasoning_effort"].isString())
	    || (entry.hasProperty("allowInsecureHttp") && !entry["allowInsecureHttp"].isBool()))
	{
		std::cerr << "Missing or invalid playground provider configuration" << std::endl;
		return 1;
	}

	PlaygroundSynth synth;
	hise::mcp::Server server;
	if (auto r = synth.registerTools(server.tools); r.failed())
	{
		std::cerr << r.getErrorMessage() << std::endl;
		return 1;
	}

	PlaygroundTranscript transcript(entry["apiKey"].toString());
	hise::ai::OpenAIClient client({ entry["baseUrl"].toString(), entry["model"].toString(), transcript.apiKey,
	                               entry["reasoning_effort"].toString(), (bool)entry["allowInsecureHttp"] });
	options.instructions = "Control this disposable synth only. Discover relevant controls and read current values "
	                       "before editing. Use at most one write: batch all changes in set_values or load one preset. "
	                       "Report ambiguity without asking follow-up questions. Never claim an unverified edit.";
	Agent agent(client, server, options, &transcript);
	auto outcome = agent.perform(prompt);
	if (outcome.state == State::AwaitingConfirmation)
	{
		std::cout << "Proposed call: " << transcript.redact(outcome.proposal.name) << " "
		          << transcript.json(outcome.proposal.arguments) << "\nApprove? [y/N] " << std::flush;
		std::string answer;
		const bool approve = std::getline(std::cin, answer) && (answer == "y" || answer == "yes");
		std::cout << std::endl;
		outcome = agent.confirm(approve);
	}

	const auto status = outcome.state == State::Completed ? "Completed"
	                  : outcome.state == State::Rejected ? "Rejected" : "Failed";
	std::cout << status << ": inferences=" << outcome.iterations << " calls=" << outcome.calls << std::endl;
	if (!outcome.result.isVoid())
		std::cout << "Final result: " << transcript.json(outcome.result) << std::endl;
	if (outcome.message.isNotEmpty())
		std::cout << transcript.redact(outcome.message) << std::endl;

	return outcome.state == State::Completed ? 0 : 1;
}
