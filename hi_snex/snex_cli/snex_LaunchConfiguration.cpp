#include <cstdlib>
#include <cerrno>

namespace snex {
namespace cli {
using namespace juce;

static bool isDefinitionName(const String& name)
{
	return name.isNotEmpty() && !CharacterFunctions::isDigit(name[0]) &&
	       name.containsOnly("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_");
}

static bool validDefinition(const Identifier& name, const var& value, bool allowStrings)
{
	return isDefinitionName(name.toString()) && (value.isInt() || value.isInt64() ||
	       (value.isDouble() && std::isfinite((double)value)) || (allowStrings && value.isString()));
}

static bool parseDefinitionNumber(const String& text, var& value)
{
	if (text.isEmpty() || !text.containsOnly("0123456789+-.eE"))
		return false;

	const auto* start = text.toRawUTF8();
	char* end = nullptr;
	errno = 0;
	if (!text.containsAnyOf(".eE"))
	{
		const auto n = std::strtoll(start, &end, 10);
		if (errno == ERANGE || end == start || *end != 0)
			return false;
		value = n >= INT_MIN && n <= INT_MAX ? var((int)n) : var((int64)n);
	}
	else
	{
		const auto n = std::strtod(start, &end);
		if (end == start || *end != 0 || !std::isfinite(n) || (errno == ERANGE && n == 0.0))
			return false;
		value = n;
	}
	return true;
}

static Result addDefinition(var& preprocessors, var& metadata, const String& argument)
{
	const bool allowStrings = argument.startsWith("-M");
	const auto suffix = argument.substring(2);
	const auto name = suffix.upToFirstOccurrenceOf("=", false, false);
	if (!isDefinitionName(name))
		return Result::fail("Invalid definition name: " + argument);
	if (preprocessors.hasProperty(name) || metadata.hasProperty(name))
		return Result::fail("Duplicate or conflicting definition: " + name);

	var value(1);
	if (suffix.containsChar('='))
	{
		const auto text = suffix.fromFirstOccurrenceOf("=", false, false);
		if (!parseDefinitionNumber(text, value))
		{
			if (!allowStrings)
				return Result::fail("Expected an integer or double in " + argument + ". Use -M for metadata strings.");
			value = text;
		}
	}
	(allowStrings ? metadata : preprocessors).getDynamicObject()->setProperty(name, value);
	return Result::ok();
}

var CommandLineRunner::javascriptDefinitions() const
{
	auto result = preprocessors.clone();
	for (const auto& entry : metadataDefinitions.getDynamicObject()->getProperties())
		result.getDynamicObject()->setProperty(entry.name, entry.value);
	return result;
}

/** Resolve named configurations independently of execution. Discovery deliberately has no live host callbacks. */
struct LaunchConfiguration
{
	using Runner = CommandLineRunner;
	using Action = Runner::Action;
	using Options = Runner::Options;
	using OptionData = Runner::OptionData;

	Result load(const String& uri, const std::pair<bool, String>& content, const var& definitions)
	{
		javascriptUri = uri;
		if (!content.first)
			return Result::fail("Missing Javascript metadata: " + uri);

		JavascriptEngine engine;
		engine.registerNativeObject("Preprocessors", definitions.getDynamicObject());
		for (auto api : StockJavascriptRuntimeCallable::registerJavascriptApi())
		{
			auto object = api.createNativeObject();
			if (object == nullptr)
				return Result::fail("Cannot register Javascript API: " + api.getRootId().toString());
			// Even Signal methods must be inert. Return an empty signal for top-level fixture setup.
			for (const auto& method : object->getProperties())
				object->setMethod(method.name, [](const var::NativeFunctionArgs&) { return var(Array<var>()); });
			engine.registerNativeObject(api.getRootId(), object.get());
		}
		if (auto result = engine.execute(content.second); result.failed())
			return result;
		configurations = engine.getRootObjectProperties()["CommandLineConfig"];
		if (configurations.getDynamicObject() == nullptr)
			return Result::fail("Expected a CommandLineConfig object in " + uri);

		// JUCE's Javascript parser represents true/false as integer literals. Restore booleans only
		// for declared presence flags so discovery and execution agree and numeric zero stays numeric.
		for (const auto& entry : configurations.getDynamicObject()->getProperties())
		{
			auto* object = entry.value.getDynamicObject();
			if (object == nullptr)
				continue;
			const auto mode = findMode(entry.value["mode"].toString());
			for (const auto& option : mode.options)
			{
				const auto data = Runner::getHelp(option.first, mode.action);
				if (!data.definedMeansTrue)
					continue;
				const Identifier id(data.name.substring(2));
				const auto& value = object->getProperty(id);
				if (value.isInt() && ((int)value == 0 || (int)value == 1))
					object->setProperty(id, (bool)value);
			}
		}
		return Result::ok();
	}

	static Runner::ModeData findMode(const String& name)
	{
		for (auto action : { Action::Process, Action::Compare, Action::Run, Action::Compile, Action::Validate })
		{
			auto candidate = Runner::getHelp(action);
			if (candidate.modeName == name)
				return candidate;
		}
		return {};
	}

	Result mergeDefinitions(const var& definitions, const Identifier& key, var& dest) const
	{
		auto* object = definitions.getDynamicObject();
		if (object == nullptr)
			return Result::fail(key.toString() + " must be an object");
		for (const auto& item : object->getProperties())
		{
			const auto& v = item.value;
			if (!validDefinition(item.name, v, key == Identifier("metadata")))
				return Result::fail("Invalid " + key.toString() + " definition: " + item.name.toString());
			if (!dest.hasProperty(item.name)) // Explicit CLI definitions take precedence.
				dest.getDynamicObject()->setProperty(item.name, v);
		}
		return Result::ok();
	}

	Result resolve(const String& name, const String& entry, const StringArray& overrides,
	               var& preprocessors, var& metadata, Array<StringArray>& commands, Array<var>& scenarios) const
	{
		if (name.isEmpty() || !configurations.hasProperty(name))
		{
			StringArray names;
			for (const auto& item : configurations.getDynamicObject()->getProperties())
				names.add(item.name.toString());
			return Result::fail("Unknown configuration " + name.quoted() + ". Available: " + names.joinIntoString(", "));
		}

		const auto& config = configurations[Identifier(name)];
		if (!config.getDynamicObject() || !config["mode"].isString())
			return Result::fail("Expected a mode in configuration " + name);
		const auto mode = findMode(config["mode"].toString());
		if (mode.action == Action::Unknown)
			return Result::fail("Invalid launch mode: " + config["mode"].toString());

		if (mode.action == Action::Validate && (config.hasProperty("preprocessors") || config.hasProperty("metadata") ||
		    preprocessors.getDynamicObject()->getProperties().size() || metadata.getDynamicObject()->getProperties().size()))
			return Result::fail("validate does not accept -D or -M definitions");
		if (config.hasProperty("preprocessors"))
			if (auto r = mergeDefinitions(config["preprocessors"], "preprocessors", preprocessors); r.failed())
				return r;

		auto mergeMetadata = [&](var& values) -> Result
		{
			if (config.hasProperty("metadata"))
				if (auto r = mergeDefinitions(config["metadata"], "metadata", values); r.failed())
					return r;
			for (const auto& item : values.getDynamicObject()->getProperties())
				if (preprocessors.hasProperty(item.name))
					return Result::fail("Conflicting -D and -M definitions: " + item.name.toString());
			return Result::ok();
		};

		if (config.hasProperty("scenarios"))
		{
			const auto* list = config["scenarios"].getArray();
			if ((mode.action != Action::Process && mode.action != Action::Compare) || list == nullptr || list->isEmpty())
				return Result::fail("scenarios requires a non-empty array in process or audio compare mode");

			for (const auto& item : *list)
			{
				const auto prefix = "Invalid scenario " + String(scenarios.size()) + ": ";
				// Fill absent keys only: CLI -M wins over scenario, which wins over config metadata.
				auto merged = metadata.clone();
				if (auto r = mergeDefinitions(item, "metadata", merged); r.failed())
					return Result::fail(prefix + r.getErrorMessage());
				if (auto r = mergeMetadata(merged); r.failed())
					return Result::fail(prefix + r.getErrorMessage());
				scenarios.add(merged);
			}
		}
		else if (auto r = mergeMetadata(metadata); r.failed())
			return r;

		std::map<String, OptionData> allowed;
		for (const auto& option : mode.options)
		{
			auto data = Runner::getHelp(option.first, mode.action);
			if (data.name.startsWith("--") && option.first != Options::InputFile &&
			    option.first != Options::RuntimeJavascript)
				allowed.emplace(data.name.substring(2).upToFirstOccurrenceOf(":", false, false), data);
		}
		std::map<Options, String> arguments;
		for (const auto& item : config.getDynamicObject()->getProperties())
		{
			const auto key = item.name.toString();
			if (key == "mode" || key == "input" || key == "metadata" || key == "preprocessors" || key == "scenarios")
				continue;
			auto it = allowed.find(key);
			if (it == allowed.end())
				return Result::fail("Unknown " + mode.modeName + " option: " + key);
			const auto& option = it->second;
			const auto& value = item.value;
			if (option.definedMeansTrue)
			{
				if (!value.isBool())
					return Result::fail(key + " requires a boolean");
				if ((bool)value)
					arguments[option.o] = option.name;
			}
			else
			{
				if (!(value.isString() || value.isInt() || value.isInt64() || value.isDouble()) ||
				    value.toString().isEmpty())
					return Result::fail(key + " requires a string or number");
				arguments[option.o] = option.name + value.toString();
			}
		}
		for (const auto& arg : overrides)
		{
			auto it = allowed.find(arg.substring(2).upToFirstOccurrenceOf(":", false, false));
			if (!arg.startsWith("--") || it == allowed.end())
				return Result::fail("Unsupported override: " + arg);
			const auto& option = it->second;
			if (option.definedMeansTrue ? arg != option.name : !arg.startsWith(option.name) || arg == option.name)
				return Result::fail("Invalid override: " + arg);
			arguments[option.o] = arg;
		}
		for (const auto& option : mode.options)
			if (option.second == Runner::ArgMode::Required && option.first != Options::InputFile &&
			    !arguments.count(option.first))
				return Result::fail("Missing option: " + Runner::getHelp(option.first, mode.action).name);

		Array<var> inputs;
		if (config.hasProperty("input"))
		{
			if (auto* list = config["input"].getArray())
				inputs = *list;
			else
				inputs.add(config["input"]);
		}
		else
		{
			auto source = entry;
			if (source.endsWithIgnoreCase(".js"))
			{
				source = input::sibling(entry, "snex");
				auto header = input::sibling(entry, "h");
				if (!input::exists(source) && input::exists(header))
					source = header;
			}
			inputs.add(source);
		}
		if (inputs.isEmpty())
			return Result::fail("Configuration input array cannot be empty");

		for (const auto& input : inputs)
		{
			if (!input.isString() || input.toString().trim().isEmpty())
				return Result::fail("Expected a non-empty source path in input");
			auto source = cli::input::resolveLaunchInput(input.toString(), javascriptUri);
			StringArray args { mode.modeName, "--input:" + source };
			for (const auto& argument : arguments)
				args.add(argument.second);
			commands.add(args);
		}
		return Result::ok();
	}

	String javascriptUri;
	var configurations;
};

int CommandLineRunner::launch()
{
	auto entry = getInputUri();
	const auto source = getJavascriptSource();
#if !SNEX_CLI_EMBEDDED
	// A project metadata entry may not live beside the source it describes.
	if (project->active() && entry.endsWithIgnoreCase(".js") && !input::exists(input::sibling(entry, "snex"))
	    && !input::exists(input::sibling(entry, "h")))
	{
		auto file = project->resolve(File(entry).getFileName(), ProjectContext::Resource::Network);
		entry = file.getFullPathName();
	}
#endif
	if (hasOption(Options::ListConfigs))
		options.erase(Options::Agent); // Discovery always emits a single bare JSON object.
	LaunchConfiguration config;
	if (auto r = config.load(source.uri, source.content, javascriptDefinitions()); r.failed())
	{
		if (hasOption(Options::ListConfigs))
			errorOutput << r.getErrorMessage() << "\n";
		else
			logError(r.getErrorMessage());
		return 1;
	}
	if (hasOption(Options::ListConfigs))
	{
		output = config.configurations.getDynamicObject();
		consoleOutput << JSON::toString(config.configurations) << "\n";
		return 0;
	}

#if !SNEX_CLI_EMBEDDED
	// Discovery saw the effective definitions. Only caller overrides may outrank the target's config.
	preprocessors = buildOverrides["Preprocessors"].clone();
#endif
	const auto name = getOption(Options::Config, "default");
	if (hasOption(Options::WorkingDirectory))
		launchOverrides.add("--cwd:" + getFile("").getFullPathName());
	Array<StringArray> commands;
	auto result = config.resolve(name, entry, launchOverrides, preprocessors, metadataDefinitions, commands, scenarios);
	if (result.failed())
	{
		logError(result.getErrorMessage());
		return 1;
	}

	return executeCommands(commands, source, name);
}

int CommandLineRunner::executeCommands(const Array<StringArray>& commands, const JavascriptSource& source,
                                       const String& name)
{
	const bool fromConfig = source.uri.isNotEmpty();
	const bool agent = hasOption(Options::Agent);
	auto suffixFor = [&](const CommandLineRunner& runner) -> String
	{
		if (commands.size() == 1 || fromConfig)
			return renderSuffix;
		return "-" + String::toHexString(runner.getOption(Options::InputFile).hashCode64());
	};
	// Preflight destinations before the first render. A shared trace path is always ambiguous.
	Array<File> destinations;
	for (const auto& args : commands)
	{
		if (commands.size() == 1 && scenarios.size() <= 1)
			break;
		CommandLineRunner check(workingDirectory, project);
		if (check.parse(args) != 0)
			return 1;
		check.options.erase(Options::Agent);
		check.renderSuffix = suffixFor(check);
		if (check.selectedMode.action == Action::Compare || check.selectedMode.action == Action::Launch)
			continue; // Comparison uses unique artifact paths. Launch preflights its resolved commands.
		if (check.hasOption(Options::Trace))
		{
			logError("Multiple inputs or scenarios would overwrite the same --trace file");
			return 1;
		}
		for (int i = 0; i < jmax(1, scenarios.size()); ++i)
		{
			check.scenarioIndex = scenarios.isEmpty() ? -1 : i;
			File destination;
			if (check.selectedMode.action == Action::Compile)
				destination = check.getFileWithFallbackFromInputFile(Options::OutputFile, "snob");
			else if (check.hasOption(Options::OutputFile))
				destination = check.getProcessOutputFile(PrepareSpecs(), check.getOption(Options::OutputFile));
			else
				continue;
			if (destinations.contains(destination))
			{
				logError("Multiple inputs or scenarios would overwrite the same output: " + destination.getFullPathName());
				return 1;
			}
			destinations.add(destination);
		}
	}

	int failed = 0;
	Array<var> reports;
	for (const auto& args : commands)
	{
		CommandLineRunner child(workingDirectory, project);
		child.launchSource = fromConfig ? source : launchSource;
		child.scenarios = scenarios;
		child.expandedInput = !fromConfig;
		// Direct batches reparse the original -D/-M tokens. Config commands inherit resolved values instead.
		if (child.launchSource.uri.isNotEmpty())
		{
			child.preprocessors = preprocessors;
			child.metadataDefinitions = metadataDefinitions;
		}
		auto code = child.parse(args);
		child.renderSuffix = suffixFor(child);
		if (hasOption(Options::FailFast))
			child.options[Options::FailFast] = {};
		if (agent)
			child.options[Options::Agent] = {};
		const auto path = child.getOption(Options::InputFile);
		if (commands.size() > 1 && !agent)
			consoleOutput << "[INFO]    " << name << ": " << path << "\n";
		if (fromConfig && !path.containsAnyOf("*,") && !input::exists(child.getInputUri()))
		{
			child.logError("Missing input file: " + path);
			code = 1;
		}
		else if (code == 0)
			code = child.perform();
		if (child.hasOption(Options::Agent))
			options[Options::Agent] = {};
		else if (!agent)
		{
			consoleOutput << child.finish(code).consoleOutput;
			errorOutput << child.errorOutput;
		}

		if (commands.size() == 1 && fromConfig)
		{
			output = child.output;
			return code;
		}
		child.output->setProperty("input", path);
		child.output->setProperty("exitCode", code);
		reports.add(child.output.get());
		if (code != 0)
		{
			++failed;
			if (hasOption(Options::FailFast))
				break;
		}
	}
	output->setProperty("runs", reports);
	logMessage("Completed " + String(reports.size()) + " runs: " + String(reports.size() - failed) +
	           " passed, " + String(failed) + " failed");
	return failed == 0 ? 0 : 1;
}

} // namespace cli
} // namespace snex
