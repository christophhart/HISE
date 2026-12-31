/*  ===========================================================================
*
*   This file is part of HISE.
*   Copyright 2016 Christoph Hart
*
*   HISE is free software: you can redistribute it and/or modify
*   it under the terms of the GNU General Public License as published by
*   the Free Software Foundation, either version 3 of the License, or
*   (at your option any later version.
*
*   HISE is distributed in the hope that it will be useful,
*   but WITHOUT ANY WARRANTY; without even the implied warranty of
*   MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
*   GNU General Public License for more details.
*
*   You should have received a copy of the GNU General Public License
*   along with HISE.  If not, see <http://www.gnu.org/licenses/>.
*
*   Commercial licences for using HISE in an closed source project are
*   available on request. Please visit the project's website to get more
*   information about commercial licencing:
*
*   http://www.hartinstruments.net/hise/
*
*   HISE is based on the JUCE library,
*   which also must be licenced for commercial applications:
*
*   http://www.juce.com
*
*   ===========================================================================
*/


namespace snex {
namespace cli {
using namespace juce;
using namespace hise;

CommandLineRunner::ModeData CommandLineRunner::getHelp(Action a)
{
#if SNEX_CLI_EMBEDDED
	if (a == Action::Create || a == Action::Compile || a == Action::Validate || a == Action::Export)
		return {};
#endif
	ModeData d;
	d.action = a;
	
	switch (a)
	{
	case Action::Help:
		d.modeName = "--help";
		d.options[Options::RuntimeJavascript] = ArgMode::Optional;
		d.modeDescription = "Prints this help";
		break;
#if !SNEX_CLI_EMBEDDED
	case Action::Project:
		d.modeName = "project";
		d.modeDescription = "Inspect project nodes without loading DSP or rebuilding artifacts";
		for (auto option : { Options::PublicInterface, Options::Dependencies, Options::CompileSettings,
		                     Options::Status, Options::Verbose, Options::Filter, Options::Outdated, Options::Errors })
			d.options[option] = ArgMode::Optional;
		break;
#endif
	case Action::Version:
		d.modeName = "version";
		d.modeDescription = "Returns the compiler version";
		break;
	case Action::Validate:
		d.modeName = "validate";
		d.modeDescription = "Validate a SNOB or compile and check network XML without writing a SNOB";
		d.options[Options::InputFile] = ArgMode::Required;
		d.options[Options::ChannelCount] = ArgMode::Optional;
		d.options[Options::Optimizations] = ArgMode::Optional;
		d.options[Options::WrapNodeClass] = ArgMode::Optional;
		d.options[Options::Polyphonic] = ArgMode::Optional;
		break;
	case Action::Launch:
		d.modeName = "launch";
		d.modeDescription = "Run a named CommandLineConfig from Javascript, optionally overriding target options";
		d.options[Options::InputFile] = ArgMode::Required;
		d.options[Options::Config] = ArgMode::Optional;
		d.options[Options::ListConfigs] = ArgMode::Optional;
		d.options[Options::FailFast] = ArgMode::Optional;
		d.options[Options::RuntimeJavascript] = ArgMode::Optional;
		break;
	case Action::Export:
		d.modeName = "export";
		d.modeDescription = "Generate a standalone native SnexRunner project from sources or quoted * and ** globs";
		d.options[Options::InputFile] = ArgMode::Required;
		d.options[Options::OutputFile] = ArgMode::Required;
		for (auto o : { Options::ProjectName, Options::HisePath, Options::BuildConfig, Options::Build,
		                Options::WrapNodeClass, Options::WrappedInputs, Options::RuntimeJavascript, Options::ChannelCount,
		                Options::Optimizations, Options::Preprocessor, Options::Metadata })
			d.options[o] = ArgMode::Optional;
		break;
#if HISE_INCLUDE_GRAPH_PREPROCESSOR && !SNEX_CLI_EMBEDDED
	case Action::Convert:
		d.modeName = "convert";
		d.modeDescription = "Convert .xml to graph DSL or .snex to network XML (default: sibling file)";
		d.options[Options::InputFile] = ArgMode::Required;
		for (auto o : { Options::OutputFile, Options::Stdout, Options::Force, Options::Preprocessor })
			d.options[o] = ArgMode::Optional;
		break;
#endif
#if HISE_INCLUDE_GRAPH_PREPROCESSOR && HISE_INCLUDE_SNEX_PREPROCESSOR && !SNEX_CLI_EMBEDDED
	case Action::TestLibrary:
		d.modeName = "test-library";
		d.modeDescription = "Validate a standalone .snexlib and execute its declared runs in order";
		d.options[Options::InputFile] = ArgMode::Required;
		d.options[Options::Preprocessor] = ArgMode::Optional;
		break;
	case Action::TestCables:
		d.modeName = "test-cables";
		d.modeDescription = "Run cable tests in the active #graph and #lib blocks of a source file";
		d.options[Options::InputFile] = ArgMode::Required;
		d.options[Options::Preprocessor] = ArgMode::Optional;
		break;
	case Action::ExpandGraph:
		d.modeName = "expand-graph";
		d.modeDescription = "Preprocess graph source to a sibling .snexpanded file without compiling";
		d.options[Options::InputFile] = ArgMode::Required;
		d.options[Options::OutputFile] = ArgMode::Optional;
		d.options[Options::Preprocessor] = ArgMode::Optional;
		break;
#endif
	case Action::Compile:
		d.modeName = "compile";
		d.options[Options::RuntimeJavascript] = ArgMode::Optional;
		d.modeDescription = "Compile SNEX or network XML to a SNOB";
		d.options[Options::InputFile] = ArgMode::Required;
		d.options[Options::OutputFile] = ArgMode::Optional;
		d.options[Options::Polyphonic] = ArgMode::Optional;
		d.options[Options::WrapNodeClass] = ArgMode::Optional;
		d.options[Options::ChannelCount] = ArgMode::Optional;
		d.options[Options::Optimizations] = ArgMode::Optional;
		d.options[Options::DumpMir] = ArgMode::Optional;
		d.options[Options::DumpAst] = ArgMode::Optional;
		break;
	case Action::Create:
		d.modeName = "create";
		d.modeDescription = "Creates a .snex file with boilerplate for the callbacks";
		d.options[Options::OutputFile] = ArgMode::Required;
		d.options[Options::WrapNodeClass] = ArgMode::Optional;
		d.options[Options::ChannelCount] = ArgMode::Optional;
		d.options[Options::Parameters] = ArgMode::Optional;
		d.options[Options::Verbose] = ArgMode::Optional;
		d.options[Options::RuntimeJavascript] = ArgMode::Optional;
		break;
	case Action::List:
		if (!SNEX_CLI_EMBEDDED)
			return {};
		d.modeName = "list";
		d.modeDescription = "List embedded input URIs and available backends";
		break;
	case Action::Compare:
		d = getHelp(Action::Process);
		d.action = a;
		d.modeName = "compare";
		d.modeDescription = "Compare audio or numeric --function results against the first backend";
		for (auto o : { Options::Backend, Options::Trace, Options::DumpCpp, Options::ExportMetadata })
			d.options.erase(o);
		for (auto o : { Options::Backends, Options::Tolerance, Options::NoOutput, Options::Function,
		                Options::Arguments, Options::ChannelCount })
			d.options[o] = ArgMode::Optional;
		break;
	case Action::Run:
		d.modeName = "run";
		d.modeDescription = "Loads and executes a function from a .snex or .snob file";
		d.options[Options::InputFile] = ArgMode::Required;
		d.options[Options::Function] = ArgMode::Required;
		d.options[Options::RuntimeJavascript] = ArgMode::Optional;
		d.options[Options::Arguments] = ArgMode::Optional;
		d.options[Options::Backend] = ArgMode::Optional;
		d.options[Options::Optimizations] = ArgMode::Optional;
		d.options[Options::ChannelCount] = ArgMode::Optional;
		d.options[Options::Profile] = ArgMode::Optional;
		break;
	case Action::Process:
		d.modeName = "process";
		d.modeDescription = "Process SNEX, network XML or a SNOB using scriptnode callbacks";
		d.options[Options::InputFile] = ArgMode::Required;
		d.options[Options::RuntimeJavascript] = ArgMode::Optional;
		d.options[Options::OutputFile] = ArgMode::Optional;
		d.options[Options::Backend] = ArgMode::Optional;
		d.options[Options::WrapNodeClass] = ArgMode::Optional;
		d.options[Options::Polyphonic] = ArgMode::Optional;
		d.options[Options::Optimizations] = ArgMode::Optional;
		d.options[Options::Profile] = ArgMode::Optional;
		d.options[Options::ExportMetadata] = ArgMode::Optional;
		d.options[Options::BlockSize] = ArgMode::Optional;
		d.options[Options::Seed] = ArgMode::Optional;
		d.options[Options::Trace] = ArgMode::Optional;
		d.options[Options::Oversampling] = ArgMode::Optional;
		break;
	}

#if !SNEX_CLI_EMBEDDED && HISE_INCLUDE_GRAPH_PREPROCESSOR
	if (a == Action::Compile || a == Action::Validate || a == Action::Process)
		d.options[Options::DumpSource] = ArgMode::Optional;
#endif

	if (a == Action::Run || a == Action::Process)
		d.options[Options::FailFast] = ArgMode::Optional;

	if (a == Action::Compile || a == Action::Run || a == Action::Process || a == Action::Launch)
	{
		d.options[Options::Preprocessor] = ArgMode::Optional;
		d.options[Options::Metadata] = ArgMode::Optional;
	}

	if (!SNEX_CLI_EMBEDDED && (a == Action::Run || a == Action::Process))
		d.options[Options::DumpCpp] = ArgMode::Optional;

	if (a == Action::Compile || a == Action::Run || a == Action::Process)
		d.options[Options::TimeReport] = ArgMode::Optional;

	d.options[Options::Agent] = ArgMode::Optional;
	d.options[Options::WorkingDirectory] = ArgMode::Optional;
#if !SNEX_CLI_EMBEDDED
	d.options[Options::ClearCache] = ArgMode::Optional;
#endif

	return d;
}

CommandLineRunner::OptionData::OptionData() :
	o(Options::numOptions),
	name(""),
	args(""),
	description("")
{}

CommandLineRunner::OptionData::OptionData(Options o_, const String & a, const String & d) :
	o(o_),
	name(a.upToFirstOccurrenceOf(":", true, true)),
	args(a.fromFirstOccurrenceOf(":", false, false)),
	description(d)
{}

CommandLineRunner::OptionData CommandLineRunner::OptionData::withCondition(bool condition, const String & customArgs, const String & customDescription) const
{
	if (condition)
	{
		auto copy = *this;
		copy.description = customDescription;
		if (customArgs.isNotEmpty())
		{
			if (customArgs.containsChar(':'))
			{
				copy.name = customArgs.upToFirstOccurrenceOf(":", true, false);
				copy.args = customArgs.fromFirstOccurrenceOf(":", false, false);
			}
			else
			{
				copy.name = customArgs;
				copy.args = {};
			}
		}

		return copy;
	}

	return *this;
}

CommandLineRunner::OptionData CommandLineRunner::getHelp(Options o, Action a)
{
	switch (o)
	{
	case Options::Config:
		return { o, "--config:{name}", "Name in CommandLineConfig (default: default)" };
	case Options::ListConfigs:
		return OptionData(o, "--list-configs", "Print CommandLineConfig as JSON without running it")
			.withDefinedMeansTrue();
	case Options::PublicInterface:
		return OptionData(o, "--public-interface", "Show parameters, data and callbacks").withDefinedMeansTrue();
	case Options::Dependencies:
		return OptionData(o, "--dependencies", "Show graph edges and host requirements").withDefinedMeansTrue();
	case Options::CompileSettings:
		return OptionData(o, "--compile-settings", "Show stored and resolved build settings").withDefinedMeansTrue();
	case Options::Status:
		return OptionData(o, "--status", "Show paths, freshness, diagnostics and cache stats").withDefinedMeansTrue();
	case Options::Filter:
		return { o, "--filter:{glob}", "Match node IDs or paths relative to DspNetworks" };
	case Options::Outdated:
		return OptionData(o, "--outdated", "Select nodes needing a rebuild").withDefinedMeansTrue();
	case Options::Errors:
		return OptionData(o, "--errors", "Select nodes with diagnostics").withDefinedMeansTrue();
	case Options::Verbose:
		return OptionData(o, "--verbose", a == Action::Project ? "Show all project details"
		                                                     : "Include explanatory comments in generated SNEX and Javascript")
			.withDefinedMeansTrue();
	case Options::Preprocessor:
	case Options::Metadata:
	{
		auto data = o == Options::Preprocessor
			? OptionData(o, "-D", "Numeric SNEX and Javascript definition (repeatable, default value 1)")
			: OptionData(o, "-M", "Javascript-only number or string (repeatable, default value 1)");
		data.args = "NAME[=value]";
		return data;
	}
	case Options::Backends:
		return { o, "--backends:{list}", SNEX_CLI_EMBEDDED ? "Ordered backends (default jit,cpp)"
		                                                 : "Ordered backends (default jit,debug)" };
	case Options::Tolerance:
		return { o, "--tolerance:{number}", "Absolute tolerance (default 1e-6; use 0 for exact equality)" };
	case Options::ExportMetadata:
		return OptionData(o, "--export-metadata", "Write replay JSON beside a float32 --output WAV").withDefinedMeansTrue();
	case Options::NoOutput:
		return OptionData(o, "--no-output", "Suppress all comparison WAV files").withDefinedMeansTrue();
	case Options::Backend:
#if SNEX_CLI_EMBEDDED
		return { o, "--backend:{cpp|jit|debug|interpreter}", "Default: cpp. interpreter aliases debug." };
#else
		return { o, "--backend:{snob|jit|debug|interpreter}", "Select a backend. interpreter aliases debug." };
#endif
	case Options::Function:
		return { o, 
			"--function:{functionId}", 
			"The root function to call" };
	case Options::InputFile:
#if SNEX_CLI_EMBEDDED
		return { o, "--input:{uri}", "Exact embedded input URI (optional for a single input)" };
#else
		return { o, "--input:{filePath}", "The absolute or relative file path to the input file" };
#endif
	case Options::Stdout:
		return OptionData(o, "--stdout", "Print only the converted document; send diagnostics to stderr").withDefinedMeansTrue();
	case Options::Force:
		return OptionData(o, "--force", "Replace an existing conversion output").withDefinedMeansTrue();
	case Options::OutputFile:
		if (a == Action::Convert)
			return { o, "--output:{filePath}", "Opposite extension to input (.xml or .snex)" };
		if (a == Action::Export)
			return { o, "--output:{directory}", "Generated project directory" };
		if (a == Action::Compare)
			return { o, "--output:{wildcard|default}", "Write all renders, not just failures. Supports {backend} and {scenario}." };
		return OptionData(o, 
			"--output:{filePath}", 
			"The absolute or relative file path to the input file.If optional and ommitted, then it will be derived from\n"
			"    the input file(`sibling.ext`).")
			.withCondition(a == Action::Process, 
				"--output:{wildcard|default}", 
				"Writes the processed signal to a WAV file. No file is written unless this option is supplied.\n"
				"    Use `--output:default` to enable output with the filename template\n"
				"    `renders/{input}-{backend}-{sampleRate}Hz-{channels}ch-{blockSize}-{oversampling}x.wav`\n"
				"    or supply a custom template. Use {scenario} for the zero-based launch scenario index.")
			.withCondition(a == Action::Create, {},
				"The file path (either relative to CWD or an absolute path");
	case Options::HisePath:
		return { o, "--hise-path:{directory}", "Absolute HISE source root (default: compilerSettings.xml)" };
	case Options::ProjectName:
		return { o, "--name:{identifier}", "Project and executable name (default: SnexRunner)" };
	case Options::BuildConfig:
		return { o, "--build-config:{Debug|Release}", "Configuration for the generated script (default: Release)" };
	case Options::Build:
		return OptionData(o, "--build", "Run the generated build script after export").withDefinedMeansTrue();
	case Options::Arguments:
		return { o, 
			"--args:{a1,a2,a3}", 
			"the arguments for the function call (up to 3, must be numeric values)." };
	case Options::ChannelCount:
		return OptionData(o, 
			"--channels:{C}", 
			"The maximum amount of channels that the compiler is registering")
			.withCondition(a == Action::Create, 
				"--channels:{mask}", 
				"The channel mask for the callbacks. 1=mono, 2=stereo, 4=dynamic. Uses bitwise OR, so 5=dynamic+mono");
	case Options::Optimizations:
		return { o, 
			"--optimizations:{O0|O1|O2|O3}",
			"An optimization preset.\n"
			"    O0=no optimizations\n"
			"    O1=moderate optimizations\n"
			"    O2/O3=full optimization including stripping of debug calls" };
	case Options::BlockSize:
		return { o, "--block-size:{samples|fruity-loops}",
			"Use 1 for frames, a positive multiple of HISE_EVENT_RASTER (default 512),\n"
			"    or `fruity-loops` for a new raster-aligned size between 16 and 400 per callback." };
	case Options::Seed:
		return { o, "--seed:{integer}", "Seed for fruity-loops block sizes (default 1)." };
	case Options::RuntimeJavascript:
		if (a == Action::Create || a == Action::Help)
			return OptionData(o, "--js", a == Action::Create ? "Write sibling Javascript test metadata"
			                                                  : "Print the Javascript metadata schema")
				.withDefinedMeansTrue();
		return { o, "--js:{filePath}", "Javascript metadata file (default: sibling.js)" };
	case Options::Oversampling:
		return { o, 
			"--oversample:{1|2|4|8|16}", 
			"adds an oversampling stage before processing the signal. The output is then downsampled again for comparability"};
	case Options::Polyphonic:
		return OptionData(o, "--poly", a == Action::Compile
			? "Publish both <id>.snob and <id>_poly.snob for a voice-templated node."
			: "Enables polyphonic processing.").withDefinedMeansTrue();
	case Options::WrappedInputs:
		return { o, "--wrap-node:{patterns}", "Only wrap these input URIs or comma-separated patterns" };
	case Options::WrapNodeClass:
		return OptionData(o, 
			"--wrap-node", 
			"Wraps a voice-templated node class definition into callable root functions.")
			.withCondition(a == Action::Create, {}, 
				"Creates a voice templated class with callbacks for polyphonic instantiation.")
			.withDefinedMeansTrue();
	case Options::DumpMir:
		return OptionData(o, "--dump-mir", "Print regenerated MIR text.").withDefinedMeansTrue();
	case Options::DumpCpp:
		return OptionData(o, "--dump-cpp", "Show generated native C++ for a source session.").withDefinedMeansTrue();
	case Options::DumpSource:
		return { o, "--dump-source:{file}", "Write generated network source to a .snex file" };
	case Options::DumpAst:
		return OptionData(o, "--dump-ast", "Print the lowered AST as XML.").withDefinedMeansTrue();
	case Options::Trace:
		return { o, "--trace:{filePath}", "Write host and DSP chunk timings in microseconds to CSV. Implies --profile." };
	case Options::Profile:
		return OptionData(o, "--profile", "Profile average and maximum function or process callback durations.")
			.withDefinedMeansTrue();
	case Options::FailFast:
		return OptionData(o, "--fail-fast", "Stop after the first failed input or scenario.").withDefinedMeansTrue();
	case Options::TimeReport:
		return OptionData(o, "--time-report", "Report command and compiler phase timings in milliseconds.")
			.withDefinedMeansTrue();
	case Options::Parameters:
		return { o, "--parameters:{id1:value1,id1:value2}", "a comma-separated list of parameters. Will be used for the metadata generation & callback definition." };
	case Options::ClearCache:
		return OptionData(o, "--clear-cache", "Discard cached project metadata before discovery").withDefinedMeansTrue();
	case Options::WorkingDirectory:
		return { o, "--cwd:{path}", "Changes the working directory. Absolute paths are consumed as is, relative paths are constructed from the current CWD." };
	case Options::Agent:
		return OptionData(o, "--agent", "Enable JSON output.").withDefinedMeansTrue();
	}

	return { o, "--unimpl:{args}", "soon..." };
}

CommandLineRunner::CommandLineRunner(const File& directory, ProjectContext::Ptr inherited):
	workingDirectory(directory), project(inherited != nullptr ? inherited.get() : new ProjectContext()),
	nestedInvocation(inherited != nullptr), polyHandler(false)
{
	setEnableNotifications(false);
	resetReport();
}

void CommandLineRunner::resetReport()
{
	messages.clear();
	consoleOutput.clear();
	errorOutput.clear();
	errorCode = 0;
	output = new DynamicObject();
	output->setProperty("errors", Array<var>());
	output->setProperty("warnings", Array<var>());
	output->setProperty("logs", Array<var>());
}

InvocationResult CommandLineRunner::finish(int code)
{
	auto& diagnostics = selectedMode.action == Action::Convert && hasOption(Options::Stdout)
	                  ? errorOutput : consoleOutput;
	if (project->active() && !nestedInvocation && !hasOption(Options::ListConfigs))
	{
		auto name = project->root.getFileName();
		auto* info = output->getProperty("project").getDynamicObject();
		if (info == nullptr)
		{
			info = new DynamicObject();
			info->setProperty("name", name);
		}
		info->setProperty("root", project->root.getFullPathName());
#if !SNEX_CLI_EMBEDDED
		if (auto inventory = project->inventory)
		{
			auto warn = [&](const String& message)
			{
				if (!output->getProperty("warnings").isArray()) output->setProperty("warnings", Array<var>());
				auto warning = UriError::info(message);
				warning.errorType = UriError::Warning;
				logUriError(SourceType::Diagnostics, warning);
			};
			if (code == 0)
				if (auto r = inventory->save(); r.failed()) warn(r.getErrorMessage());
			info->setProperty("cache", inventory->statistics());
			if (selectedMode.action != Action::Project)
				for (const auto& pair : inventory->nodes)
					if (pair.second.error.isNotEmpty()) warn("project." + pair.first + ": " + pair.second.error);
		}
#endif
		output->setProperty("project", var(info));
		if (!hasOption(Options::Agent) && selectedMode.action != Action::Project)
			diagnostics = "[INFO]    Using HISE project '" + name + "' from CWD\n" + diagnostics;
	}
	if (hasOption(Options::Agent))
	{
		diagnostics = JSON::toString(var(output.get()));
	}
	else
	{
		String msg;

		auto getPrefix = [](UriError::ErrorType e)
		{
			switch (e)
			{
			case UriError::Error:   return "[ERROR]   ";
			case UriError::Warning: return "[WARNING] ";
			case UriError::Info:    return "[INFO]    ";
			case UriError::Profile: return "[PROFILE] ";
			default: return "";
			}
		};

		const bool showSource = selectedMode.action == Action::ExpandGraph || selectedMode.action == Action::TestCables
		                     || selectedMode.action == Action::TestLibrary;
		for (const auto& m : messages)
		{
			if (m.errorType == UriError::Profile)
			{
				msg << getPrefix(m.errorType) << String::repeatedString("  ", (int)m.callstack.size());
				msg << m.errorMessage << ": " << String((double)m.metadata["duration"], 3) << " ms"
				    << " (self " << String((double)m.metadata["selfTime"], 3) << " ms, "
				    << String((double)m.metadata["percentage"], 2) << "%, calls "
				    << (int)m.metadata["calls"] << ")\n";
			}
			else
			{
				msg << getPrefix(m.errorType);
				if (showSource && m.hasResolvedLineAndColNumbers())
					msg << m.uri << ": Line " << m.line << "(" << m.col << "): " << m.errorMessage << "\n";
				else
					msg << m.toMessageWithLocation() << "\n";

				if (showSource)
					for (auto i = m.callstack.rbegin(); i != m.callstack.rend(); ++i)
						msg << "    in " << i->first << " at line " << i->second.line << "(" << i->second.col << ")\n";

				if (m.metadata.getDynamicObject() != nullptr)
					msg << JSON::toString(m.metadata) << "\n";
			}
		}

		diagnostics << msg;
	}
	return { code, var(output.get()), consoleOutput, errorOutput };
}

String CommandLineRunner::getUriProcessorId() const { return "snex_compiler"; }

File CommandLineRunner::getFile(const String& path) const
{
	if (File::isAbsolutePath(path))
		return File(path);

	if (path.startsWith("{PROJECT_FOLDER}"))
		return project->resolve(path, ProjectContext::Resource::Network);

	auto f = workingDirectory;

	auto wd = getOption(Options::WorkingDirectory, "");

	if (wd.isNotEmpty())
	{
		if (File::isAbsolutePath(wd))
			f = File(wd);
		else
			f = f.getChildFile(wd);
	}
	
	return f.getChildFile(path);
}

void CommandLineRunner::logMessage(const String& message)
{
	auto e = UriError::info(message);
	e.processorId = getUriProcessorId();
	e.uri = "CLI argument parsing";
	logUriError(SourceType::Diagnostics, e);
}

void CommandLineRunner::logError(const String& error)
{
	// Compiler diagnostics may already carry a formatted location. Keep it intact in the CLI log.
	UriError e;
	e.errorMessage = error;
	e.errorType = UriError::Error;
	e.processorId = getUriProcessorId();
	e.uri = "CLI argument parsing";

	logUriError(SourceType::Diagnostics, e);
}

void CommandLineRunner::logUriError(SourceType s, const UriError& e, NotificationType n)
{
	if (e.errorType == UriError::Error)
		errorCode = 1;

	auto copy = e;
	copy.sourceType = s;

	messages.push_back(copy);

	switch (e.errorType)
	{
	case UriError::Error:
		output->getProperty("errors").getArray()->add(copy.toJSON());
		break;
	case UriError::Warning:
		output->getProperty("warnings").getArray()->add(copy.toJSON());
		break;
	case UriError::Profile:
		output->getProperty("profiles").getArray()->add(copy.toJSON());
		break;
	case UriError::Info:
		output->getProperty("logs").getArray()->add(copy.toJSON());
		break;
	}
}

int CommandLineRunner::printVersion()
{
	auto version = ProjectInfo::versionString;

	if (hasOption(Options::Agent))
	{
		output->clear();
		output->setProperty("version", version);
	}
	else
	{
		consoleOutput << version;
	}

	return 0;
}

int CommandLineRunner::printHelp()
{
	String nl = "\n";
	String id = "snex-compiler";
	String description = "A command line utility for compiling & testing SNEX code";

	if (hasOption(Options::RuntimeJavascript))
	{
		String msg;
		msg << id << nl;
		msg << description << nl << nl;
		msg << "// Built-in Javascript API (provided by snex_compiler, not configuration)" << nl;
		msg << "// Signal inputs accept VariantBuffers or numeric Javascript arrays." << nl;
		msg << "// Preprocessors.NAME contains -D numeric and -M metadata-only definitions." << nl;
		msg << "// Optional launch settings: var CommandLineConfig = { \"default\": { mode: \"process\" } };" << nl;

		for (auto api : StockJavascriptRuntimeCallable::registerJavascriptApi())
			msg << api.toHelpString() << nl;

		msg << "// User-provided Javascript configuration and optional listeners" << nl;
		msg << BuildConfig::javascript() << nl;

		for (auto m : StockJavascriptRuntimeCallable::registerMetadataScheme())
		{
			msg << m.toHelpString() << nl;
		}

		logMessage(msg);

		return 0;
	}

	std::vector<ModeData> allModes;

	for (int i = 0; i < (int)Action::numActions; i++)
		allModes.push_back(getHelp((Action)i));

	auto argMode2String = [](ArgMode am)
	{
		if (am == ArgMode::Optional)
			return "optional";
		else
			return "required";
	};

	if (hasOption(Options::Agent))
	{
		output->clear();

		for (auto m : allModes)
		{
			if (m.modeName.isEmpty())
				continue;

			std::map<Options, OptionData> allOptions;

			for (int i = 0; i < (int)Options::numOptions; i++)
				allOptions[(Options)i] = getHelp((Options)i, m.action);

			DynamicObject::Ptr mode = new DynamicObject();
			mode->setProperty("mode", m.modeName);
			mode->setProperty("description", m.modeDescription);

			Array<var> optionList;

			for (auto o : m.options)
			{
				auto h = allOptions[o.first];

				DynamicObject::Ptr option = new DynamicObject();
				option->setProperty("flag", h.name);
				option->setProperty("args", h.args);
				option->setProperty("description", h.description);
				option->setProperty("required", o.second == ArgMode::Required);
				option->setProperty("definedMeansTrue", h.definedMeansTrue);

				optionList.add(option.get());
			}

			mode->setProperty("options", var(optionList));

			output->setProperty(m.modeName, mode.get());
		}
	}
	else
	{
		String msg;
		

		msg << id << " - " << description << nl;
		msg <<       
		"Available actions ----------------------------------------------------------------------------" << nl;

		for (auto m : allModes)
		{
			if(m.modeName.isNotEmpty())
				msg << " snex_compiler " << m.modeName << " [OPTIONS]" << nl;
		}

		msg << nl << 
		"Command Reference -----------------------------------------------------------------------------" << nl;

		for (auto m : allModes)
		{
			if (m.modeName.isEmpty())
				continue;

			msg << nl;
			msg << "Command: snex_compiler " << m.modeName << " ";
			
			for (auto o : m.options)
			{
				if (o.second == ArgMode::Required)
				{
					auto args = getHelp(o.first).args.removeCharacters("{}");

					msg << getHelp(o.first).name << args << " ";
				}
			}
			
			msg << nl << m.modeDescription << nl << nl;

			std::map<Options, OptionData> allOptions;

			for (int i = 0; i < (int)Options::numOptions; i++)
				allOptions[(Options)i] = getHelp((Options)i, m.action);

			if (!m.options.empty())
			{
				auto printOption = [&](Options o, ArgMode am)
				{
					auto op = allOptions[o];

					if (o == Options::Agent)
						return;

					String optionTitle;
					optionTitle << op.name << op.args << " [" << argMode2String(am) << "]";

					msg << optionTitle << "\n";
					msg << "    " << op.description << nl;
				};

				for (auto o : m.options)
				{
					if (o.second == ArgMode::Required)
						printOption(o.first, o.second);
				}

				for (auto o : m.options)
				{
					if (o.second == ArgMode::Optional)
						printOption(o.first, o.second);
				}
			}

			msg << nl << 
			"-------------------------------------------------------------------------------------------" << nl;
		}

#if !SNEX_CLI_EMBEDDED
		msg << "HISE projects: project_info.xml in the working directory enables {PROJECT_FOLDER}.\n"
		    << "  --input:{PROJECT_FOLDER}Filter.snex uses DspNetworks/Networks.\n"
		    << "  JS audio inputs use AudioFiles. Test resources use DspNetworks/Tests.\n"
		    << "  Explicit --js wins over sibling JS, then Tests/Metadata.\n";
#endif
		consoleOutput << msg;
	}

	return 0;
}

#if HISE_INCLUDE_GRAPH_PREPROCESSOR && !SNEX_CLI_EMBEDDED
int CommandLineRunner::convertNetwork()
{
	if (hasOption(Options::Stdout) && hasOption(Options::OutputFile))
		throw UriError::fail("Use either --stdout or --output, not both");

	const auto input = getFileFromOption(Options::InputFile);
	const bool toXml = input.hasFileExtension("snex");
	if (!input.existsAsFile() || (!toXml && !input.hasFileExtension("xml")))
		throw UriError::fail("Expected a .xml or .snex file: " + input.getFullPathName());

	const String extension = toXml ? ".xml" : ".snex";
	const auto destination = getFileWithFallbackFromInputFile(Options::OutputFile, extension);
	if (!destination.hasFileExtension(extension))
		throw UriError::fail("Expected output extension " + extension);

	String source;
	if (toXml)
	{
#if HISE_INCLUDE_SNEX_PREPROCESSOR
		if (!prepareGraphFile(input, source, true)) return 1;
#else
		throw UriError::fail("SNEX preprocessing is disabled");
#endif
	}
	else
	{
		XmlDocument document(input);
		auto xml = document.getDocumentElement();
		if (xml == nullptr)
			throw UriError::fail(input.getFullPathName() + ": " + document.getLastParseError());

		auto result = scriptnode::dsl::Compiler::convert(ValueTree::fromXml(*xml), source);
		if (result.failed())
			throw UriError::fail(input.getFullPathName() + ": " + result.getErrorMessage());
	}

	if (hasOption(Options::Stdout))
	{
		consoleOutput = source;
		return 0;
	}

	const auto path = destination.getFullPathName();
	if (destination.isDirectory())
		throw UriError::fail("Invalid output file: " + path);
	if (destination.existsAsFile())
	{
		const auto inputId = input.getFileIdentifier();
		if (destination == input || (inputId != 0 && destination.getFileIdentifier() == inputId))
			throw UriError::fail("Cannot overwrite the input file: " + path);
		if (!hasOption(Options::Force))
			throw UriError::fail("Output already exists (use --force to replace): " + path);
	}

	TemporaryFile temp(destination);
	{
		FileOutputStream stream(temp.getFile());
		if (!stream.openedOk() || !stream.write(source.toRawUTF8(), source.getNumBytesAsUTF8()))
			throw UriError::fail("Cannot write output file: " + path);
		stream.flush();
		if (stream.getStatus().failed())
			throw UriError::fail("Cannot flush output file: " + path);
	}

	if (!temp.overwriteTargetFileWithTemporary())
		throw UriError::fail("Cannot save output file: " + path);

	output->setProperty("outputFile", path);
	logMessage("Output file: " + path);
	return 0;
}
#endif

#if HISE_INCLUDE_GRAPH_PREPROCESSOR && HISE_INCLUDE_SNEX_PREPROCESSOR && !SNEX_CLI_EMBEDDED
int CommandLineRunner::runSourceTests(bool standalone)
{
	using Graph = scriptnode::dsl::Compiler;
	const auto file = getFileFromOption(Options::InputFile);
	FileInputStream stream(file);
	if (!stream.openedOk())
		throw UriError::fail(stream.getStatus().getErrorMessage());

	const auto text = stream.readEntireStreamAsString();
	UriLocation base;
	base.processorId = getUriProcessorId();
	base.uri = file.getFullPathName();
	auto locate = [&](UriLocation& location)
	{
		if (location.uri.isEmpty()) location.uri = base.uri;
		if (location.uri != base.uri || location.charIndex < 0) return;
		const auto prefix = text.substring(0, location.charIndex);
		location.line = prefix.length() - prefix.removeCharacters("\n").length() + 1;
		location.col = prefix.length() - prefix.lastIndexOfChar('\n');
	};
	auto report = [&](UriError issue)
	{
		locate(issue);
		for (auto& frame : issue.callstack) locate(frame.second);
		logUriError(SourceType::Compilation, issue);
	};

	jit::GlobalScope scope;
	scope.setPreprocessorDefinitions(preprocessors, false);
	if (standalone && !file.hasFileExtension("snexlib"))
		throw UriError::fail("Expected a .snexlib file");
	jit::Preprocessor pp(text);
	if (standalone)
	{
		// The library compiler resolves includes separately for production and test code.
		pp.libraryInclude = [](int, const String&, bool) { return true; };
	}
	pp.setCurrentFileName(base.uri);
	pp.setIncludableLibraryNamespaces(Types::SnexObjectDatabase::getAvailableLibraryList());
	auto definitions = scope.getPreprocessorDefinitions();
	auto processed = pp.processWithResult(definitions, true);
	if (pp.getResult().failed())
	{
		auto message = pp.getResult().getErrorMessage();
		auto issue = UriError::fail(message.fromFirstOccurrenceOf(":", false, false));
		issue.fillLocation(base);
		issue.charIndex = message.getIntValue();
		report(issue);
		return 1;
	}

	// Inspect only handwritten node interfaces. Normal graph analysis expects a network
	// export and rejects #lib blocks; test compilation needs the original blocks instead.
	auto blocks = std::move(pp.blocksFound);
	pp.blocksFound.clear();
	for (const auto& block : blocks)
		if (block.parameters) pp.blocksFound.push_back(block);
	jit::Diagnostics::Source source { text, base, getChannelCount(), false, project->sourceLibraries };
	jit::LibraryTestSource library;
	if (standalone && !library.prepare(source, scope.getPreprocessorDefinitions(), *this)) return 1;
	auto analysis = standalone ? library.analysis : jit::Diagnostics::inspect(source, processed, pp);
	if (!standalone)
		for (const auto& issue : analysis->blockIssues) report(issue);

	scriptnode::metadata::Catalogue catalogue;
	if (auto r = scriptnode::metadata::Catalogue::createBuiltin(catalogue); r.failed())
		throw UriError::fail(r.getErrorMessage());

	jit::SourceLibraries::Document libraries;
	auto makeInput = [&](const jit::Preprocessor::SourceBlock& block)
	{
		Graph::Input input;
		input.source = block.source;
		input.originalIndices = block.originalIndices;
		input.origin = base;
		input.origin.charIndex = block.header;
		input.graphId = block.name.isEmpty() ? file.getFileNameWithoutExtension() : block.name;
		if (block.library && block.name.isEmpty())
			input.graphId = input.graphId.upToFirstOccurrenceOf(".", false, false);
		input.available = &analysis->embeddedNodes;
		return input;
	};
	for (const auto& block : blocks)
	{
		if (!block.library) continue;
		auto input = makeInput(block);
		if (!libraries.blocks.emplace(input.graphId, input).second)
		{
			auto issue = UriError::fail("Duplicate #lib block: " + input.graphId);
			issue.fillLocation(input.origin);
			report(issue);
		}
	}

	AssertionResults assertions;
	auto record = [&](const String& name, const String& failure, const UriLocation& location)
	{
		assertions.record(*this, name, failure, location);
	};
	std::vector<Graph::CableTest> runs;
	if (standalone && !libraries.blocks.count(file.getFileNameWithoutExtension().upToFirstOccurrenceOf(".", false, false)))
		throw UriError::fail("Missing library entry #lib block");
	for (const auto& block : blocks)
	{
		if (block.parameters) continue;
		if (standalone && !block.library) throw UriError::fail("Expected #lib, not #graph");
		auto input = makeInput(block);
		input.compileCableTests = true;
		Graph::Output result;
		if (!block.library)
			result = jit::SourceLibraries::processGraph(project->sourceLibraries, input, catalogue, false, &pp);
		else
			result = jit::SourceLibraries::compileLibraryTests(project->sourceLibraries, input, libraries, catalogue, pp);
		for (const auto& issue : result.errors) report(issue);
		for (const auto& issue : result.warnings) report(issue);
		for (auto& test : result.cableTests)
		{
			locate(test.location);
			for (auto& probe : test.probes) locate(probe.location);
			if (standalone || test.suiteName.isEmpty()) runs.push_back(std::move(test));
		}
	}
	if (errorCode) return errorCode;
	int passed = 0;
	const int total = (int)runs.size();
	if (standalone)
	{
		if (!library.runLibraryTests(runs, *this, record, passed))
			return 1;
	}
	else for (const auto& test : runs)
	{
		try
		{
			if (jit::runCableTest(test, *this, record)) ++passed;
		}
		catch (UriError& e)
		{
			if (e.uri.isEmpty()) e.fillLocation(test.location);
			report(e);
		}
	}
	if (!standalone && total == 0)
	{
		if (!errorCode) logError("No active cable tests in " + base.uri);
		return 1;
	}
	logMessage(String(standalone ? "Library tests passed: " : "Cable tests passed: ")
	           + String(passed) + "/" + String(total) + "; assertions: "
	           + String(assertions.total - assertions.failed) + "/" + String(assertions.total));
	return passed == total ? errorCode : 1;
}

int CommandLineRunner::expandGraph()
{
	const auto source = getFileFromOption(Options::InputFile);
	if (!source.existsAsFile() || source.hasFileExtension("snob"))
		throw UriError::fail("Expected a SNEX source file: " + source.getFullPathName());

	auto destination = getFileFromOption(Options::OutputFile);
	if (destination == File())
		destination = source.withFileExtension(".snexpanded");
	if (destination == source)
		throw UriError::fail("Cannot overwrite the input source");

	String text;
	if (!prepareGraphFile(source, text, false)) return 1;
	if (!destination.replaceWithText(text, false, false, "\n"))
		throw UriError::fail("Cannot write output file: " + destination.getFullPathName());
	output->setProperty("outputFile", destination.getFullPathName());
	logMessage("Output file: " + destination.getFullPathName());
	return 0;
}

bool CommandLineRunner::prepareGraphFile(const File& source, String& text, bool singleNetwork)
{
	FileInputStream stream(source);
	if (!stream.openedOk())
		throw UriError::fail(stream.getStatus().getErrorMessage());
	jit::GlobalScope scope;
	scope.setPreprocessorDefinitions(preprocessors, false);
	auto graphSource = stream.readEntireStreamAsString();
	UriLocation base;
	base.processorId = getUriProcessorId();
	base.uri = source.getFullPathName();
	auto status = jit::SourceLibraries::prepareHandwritten(project->sourceLibraries, graphSource, base,
	                                                     scope.getPreprocessorDefinitions());

	if (!status.wasOk())
		throw status;

	jit::Preprocessor pp(graphSource);
	pp.setCurrentFileName(source.getFullPathName());
	pp.preserveDirectives = !singleNetwork;
	pp.addDefinitionsFromScope(scope.getPreprocessorDefinitions());
	pp.setIncludableLibraryNamespaces(Types::SnexObjectDatabase::getAvailableLibraryList());
	String expanded;
	jit::Diagnostics::Source input { graphSource, base, getChannelCount(), singleNetwork, project->sourceLibraries };
	auto analysis = jit::Diagnostics::prepare(input, pp, expanded, !singleNetwork);
	StringArray seen;
	auto report = [&](UriError issue)
	{
		String key = issue.uri + ":" + String(issue.charIndex) + ":" + issue.errorMessage;
		for (auto& frame : issue.callstack)
		{
			key << ":" << frame.second.uri << ":" << frame.second.charIndex;

			if (frame.second.uri.isNotEmpty() && frame.second.uri != base.uri)
				continue;

			const auto prefix = graphSource.substring(0, frame.second.charIndex);
			frame.second.line = prefix.length() - prefix.removeCharacters("\n").length() + 1;
			frame.second.col = prefix.length() - prefix.lastIndexOfChar('\n');
		}
		if (seen.addIfNotAlreadyThere(key)) logUriError(SourceType::Compilation, issue);
	};
	bool failed = false;
	for (const auto& issue : analysis->blockIssues)
	{
		report(issue);
		failed |= issue.errorType == UriError::Error;
	}
	if (failed) return false;
	if (singleNetwork)
	{
		if (!analysis->network.isValid()) throw UriError::fail("Graph produced no network");
		text = analysis->network.createXml()->toString();
		return true;
	}

	// Keep authoring metadata in .snexpanded, not synthetic SNEX declarations.
	for (const auto& block : pp.blocksFound)
	{
		if (!block.parameters) continue;
		const auto id = block.name.isEmpty() ? source.getFileNameWithoutExtension() : block.name;
		pp.authoringSource << "\n#parameters <" << id << ">\n" << block.source << "\n#endparameters\n";
	}
	text = pp.authoringSource;
	return true;
}
#endif

int CommandLineRunner::compile()
{
	auto inputFile = getFileFromOption(Options::InputFile);

	if (!inputFile.existsAsFile())
	{
		logError(inputFile.getFullPathName() + " does not exist");
		return 1;
	}

	const bool publish = selectedMode.action == Action::Compile;
	const auto destination = publish ? getFileWithFallbackFromInputFile(Options::OutputFile, ".snob") : File();
	const bool paired = publish && hasOption(Options::Polyphonic);
	if (paired || (publish && networkSource.isEmpty() && project->isNetworkFile(destination)))
		options[Options::WrapNodeClass] = {};
	if (publish && destination == inputFile)
		throw UriError::fail("Cannot overwrite input: " + destination.getFullPathName());
	if (publish && destination.getFileNameWithoutExtension().endsWithIgnoreCase("_poly"))
		throw UriError::fail("Cannot publish a reserved _poly name: " + destination.getFullPathName());

	logMessage("Compiling " + inputFile.getFullPathName());
	options[Options::Backend] = "snob";

	// Compile both specializations before touching either file. Keep the requested variant's
	// diagnostics, dumps and agent metadata as the primary command result.
	MemoryBlock mono, data;
	if (paired)
	{
		String unusedAst, unusedMir;
		options.erase(Options::Polyphonic);
		const auto result = compileVariant(mono, unusedAst, unusedMir);
		options[Options::Polyphonic] = {};
		if (result != 0)
			return result;
	}

	String astText, mirText;
	if (auto result = compileVariant(data, astText, mirText))
		return result;

	SimpleProfiler validation("SNOB validation");
	const auto result = validateArtifact(data, destination, paired ? &mono : nullptr);
	validation.flush();
	if (result != 0 || !publish)
		return result;

	if (hasOption(Options::Agent))
	{
		if (hasOption(Options::DumpAst))
			output->setProperty("ast", astText);
		if (hasOption(Options::DumpMir))
			output->setProperty("mir", mirText);
	}
	else
	{
		if (hasOption(Options::DumpAst))
			logMessage("AST:\n" + astText);
		if (hasOption(Options::DumpMir))
			logMessage("MIR:\n" + mirText);
	}
	return 0;
}

int CommandLineRunner::compileVariant(MemoryBlock& bytes, String& astText, String& mirText)
{
	auto c = createCompiler();

	if (c == nullptr)
	{
		logError("Compiler creation failed");
		return 1;
	}

	auto metadata = createMetadataProvider();

	auto mr = metadata->getLastCompileResult();

	if (mr.failed())
	{
		logError(mr.getErrorMessage());
		return 1;
	}
	
	logMessage("Loaded " + String(metadata->getCallables().size()) + " internal runtime callables");

	if (auto* object = dynamic_cast<snex::snob::CallableObject*>(c->selectedBackend.get()))
		object->setDumpTargets(hasOption(Options::DumpAst) ? &astText : nullptr,
		                       hasOption(Options::DumpMir) ? &mirText : nullptr);

	if (!c->compile(*metadata))
	{
		logError("compilation failed");
		return 1;
	}

	if (auto snobObject = dynamic_cast<snex::snob::CallableObject*>(c->selectedBackend.get()))
	{
		bytes = snobObject->getSnobData();
		snobObject->setDumpTargets(nullptr, nullptr);
		return errorCode;
	}

	throw UriError::fail("Missing SNOB compiler backend");
}

bool CommandLineRunner::dumpCpp(CommandLineSession& compiler)
{
	if (!hasOption(Options::DumpCpp) || scenarioIndex > 0)
		return true;
	auto* session = dynamic_cast<SnexSession*>(compiler.selectedBackend.get());
	if (!session)
	{
		logError("--dump-cpp requires a source session");
		return false;
	}
	ReferenceCountedArray<SnexSession> sessions;
	sessions.add(session);
	auto code = cppgen::SnexSessionExporter().createCppCode(sessions);
	if (code.result.failed())
	{
		logError(code.result.getErrorMessage());
		return false;
	}
	auto text = code.dump();
	output->setProperty("cpp", text);
	if (!hasOption(Options::Agent))
		consoleOutput << text;
	return true;
}

int CommandLineRunner::performRun()
{
	auto functionId = getOption(Options::Function, "");

	if (functionId.isEmpty())
	{
		logError("function ID is empty");
		return 1;
	}
		
	auto compiler = createCompiler();
		
	if (compiler == nullptr)
	{
		logError("Compiler creation failed");
		return 1;
	}

	auto metadata = createMetadataProvider();

	if (errorCode != 0)
		return errorCode;

	if (!compiler->compile(*metadata))
	{
		logError(compiler->selectedBackend->getLastCompileResult().getErrorMessage());
		logError("compilation failed");
		return 1;
	}

	if (!dumpCpp(*compiler))
		return 1;

	SnexCallableObjectBase::CallWrapper wrapper;
	wrapper.setObject(compiler->selectedBackend);

	int index = -1;
	int numArgs = 0;

	if (wrapper.getIndexAndNumArgsForSnexFunction(functionId, index, numArgs))
	{
		auto argsString = getOption(Options::Arguments, "").trim();
		auto args = StringArray::fromTokens(argsString, ",", "");

		if (args.size() != numArgs)
		{
			logError("--args argument amount mismatch. Expected " + String(numArgs));
			return 1;
		}
			
		Array<var> argValues;

		for (auto a : args)
		{
			argValues.add(a.getDoubleValue());
		}

		SimpleProfiler execution("function execution");
		const auto start = Time::getMillisecondCounterHiRes();
		auto returnValue = wrapper.call(index, var::NativeFunctionArgs(var(), argValues.getRawDataPointer(), numArgs));
		if (capture != nullptr)
		{
			capture->elapsedMs = Time::getMillisecondCounterHiRes() - start;
			capture->value = returnValue;
		}
		execution.flush();
		logMessage("Output: " + returnValue.toString());
		metadata = nullptr;

		return errorCode;
	}
	else
	{
		logError("Can't find function " + functionId.quoted('`'));
		if (getBackend() == Identifier("snob"))
			validateInternal(getFileFromOption(Options::InputFile));
		return 1;
	}

	
}

int CommandLineRunner::performProcess()
{
	auto compiler = createCompiler();

	if (compiler == nullptr)
	{
		logError("Compiler creation failed");
		return 1;
	}

	if (!scenarios.isEmpty())
		return performScenarios(std::move(compiler));

	auto metadata = createMetadataProvider();

	auto jsEngine = dynamic_cast<StockJavascriptRuntimeCallable*>(metadata.get());

	if (jsEngine == nullptr)
	{
		logError("Process mode requires a Javascript metadata file");
		return 1;
	}
	if (errorCode != 0)
		return errorCode;

	auto ok = compiler->compile(*metadata);

	if (!ok)
	{
		logError("compilation failed");
		return 1;
	}

	auto status = processInstance(compiler.get(), jsEngine);
	SimpleProfiler cu("cleanup");
	compiler.reset();
	metadata.reset();
	return status != 0 ? status : errorCode;
}

int CommandLineRunner::processInstance(CommandLineSession* compiler, StockJavascriptRuntimeCallable* jsEngine)
{
	if (!dumpCpp(*compiler))
		return 1;

	{
		SimpleProfiler sp("resolving scriptnode function pointers");

		auto scriptnodeCallbacks = compiler->selectedBackend->initialiseScriptnodeFunctions();

		if (!scriptnodeCallbacks.wasOk())
		{
			logError(scriptnodeCallbacks.getErrorMessage());
			return 1;
		}
	}

	

	if (auto cb = jsEngine->createAudioCallbackSimulator())
	{
		

		const auto trace = getFileFromOption(Options::Trace);
		if (hasOption(Options::Trace) && (trace == File() || trace.exists()))
		{
			logError("--trace requires a new CSV file path");
			return 1;
		}
		if (trace != File() && project->active() && trace.isAChildOf(project->root))
		{
			if (auto r = trace.getParentDirectory().createDirectory(); r.failed())
				throw UriError::fail(r.getErrorMessage());
		}
		cb->setEnableProfiling(hasOption(Options::Profile), trace);
		cb->setPolyHandler(&polyHandler);

		scriptnode::wrap::oversample<-1, scriptnode::SnexCallableObjectNode> node;

		const int osFactor = jsEngine->getOversamplingFactor();

		node.setOversamplingFactor(std::log2(osFactor));
		node.getWrappedObject().setObject(compiler->selectedBackend);

		scriptnode::ParameterDataList parameters;
		node.getWrappedObject().createParameters(parameters);
		if (!cb->resolveParameters(parameters))
			return 1;

		if (isDebugBackend())
		{
			if (auto o = dynamic_cast<SnexSession*>(compiler->selectedBackend.get()))
			{
				auto exec = dynamic_cast<snex::interpreter::Engine*>(o->getExecutor());
				jsEngine->setInterpreter(exec);
			}
		}

		auto bl = getOption(Options::BlockSize, "512");
		auto blockSize = bl == "fruity-loops" ? -1 : bl.getIntValue();
		auto seed = getOption(Options::Seed, "1");
		if (seed.isEmpty() || !seed.containsOnly("0123456789") || seed.length() > 18)
		{
			logError("--seed expects a non-negative integer of up to 18 digits");
			return 1;
		}
		cb->setSeed(seed.getLargeIntValue());

		const bool exportMetadata = hasOption(Options::ExportMetadata);
		if (exportMetadata && (!hasOption(Options::OutputFile) || blockSize == -1))
		{
			logError("--export-metadata requires --output and a fixed block size");
			return 1;
		}

		if (blockSize == 1 && osFactor != 1)
		{
			logError("frame-processing is not available with oversampling");
			return 1;
		}

		if (bl != "fruity-loops" && (!bl.containsOnly("0123456789") || blockSize <= 0 || String(blockSize) != bl))
		{
			logError("--block-size expects a positive integer or fruity-loops");
			return 1;
		}

		if (blockSize > 1 && (blockSize % HISE_EVENT_RASTER != 0))
		{
			logError("block-size must be a multiple of HISE_EVENT_RASTER (" + String(HISE_EVENT_RASTER) + ")");
			return 1;
		}

		auto ps = cb->getPrepareSpecs(blockSize);

		

		auto numChannels = ps.numChannels;
		if (networkSource.isNotEmpty() && numChannels != getChannelCount())
		{
			logError("Test signal channel count conflicts with network CompileChannelAmount");
			return 1;
		}

		if (blockSize == 1 && numChannels > 2)
		{
			logError("frame processing is just available for mono & stereo input");
			return 1;
		}

		// Install cleanup before registration: even a partial setup must release borrowed sources.
		struct DisconnectTargets
		{
			AudioCallbackSimulator& simulator;
			scriptnode::SnexCallableObjectNode* target;
			void disconnect()
			{
				if (target != nullptr)
					simulator.connectRuntimeTargets(*target, false);
				target = nullptr;
			}
			~DisconnectTargets() { disconnect(); }
		} targets { *cb, &node.getWrappedObject() };

		{
			SimpleProfiler sp("loading external data & prepare");
			cb->connectRuntimeTargets(node.getWrappedObject(), true);

			ExternalData::forEachType([&](ExternalData::DataType dt)
			{
				int numObjects = cb->getNumDataObjects(dt);

				for (int i = 0; i < numObjects; i++)
				{
					auto obj = cb->getComplexBaseType(dt, i);
					if (obj == nullptr)
						continue; // Unassigned slot below a sparse external-data index.
					hise::SimpleReadWriteLock::ScopedWriteLock sl(obj->getDataLock());
					ExternalData ed(obj, i);

					node.getWrappedObject().setExternalData(ed, i);
				}
			});

			// Simulate the host's initial writes before prepare resets the node. Timestamp-zero
			// automation then overrides these values without synthesizing JS parameter events.
			{
				PolyHandler::ScopedAllVoiceSetter allVoices(polyHandler);
				for (auto& parameter : parameters)
					parameter.init();
			}

			PolyHandler::ScopedPrepareError host(ps.voiceIndex);
			node.prepare(ps);
			if (host.getErrors().getNumStored() != 0)
			{
				const auto& e = host.getErrors()[0];
				using Error = scriptnode::Error;
				if (e.error == Error::MissingBlockCallback || e.error == Error::MissingFrameCallback)
					logError(e.getCallbackMessage());
				else if (e.error == Error::ChannelMismatch)
					logError("Channel mismatch: expected " + String(e.expected) + ", got " + String(e.actual));
				else if (e.error == Error::NoGlobalCable)
					logError("Missing global cable with hash " + String(e.expected));
				else
					logError("scriptnode error");
				return 1;
			}
			jsEngine->notifyPrepared(ps, osFactor);
		}
		
		cb->setEventFunction([&](AudioCallbackSimulator::Event e)
		{
			if (e.isParameterEvent())
			{
				parameters[e.change.targetIndex].callback.call(e.change.value);
				jsEngine->callListener("onParameterChange", { e.change.id, e.change.value });
			}
			else
				node.handleHiseEvent(e.hiseEvent);

		});

		{
			SimpleProfiler sp("running audio callbacks");
			const auto start = Time::getMillisecondCounterHiRes();

			if (blockSize != 1)
			{
				cb->forEachBlock(blockSize, [&](ProcessDataDyn& d)
				{
					node.process(d);
				});
			}
			else
			{
				if (numChannels == 1)
				{
					cb->forEachBlock(blockSize, [&](ProcessDataDyn& d)
					{
						auto fd = d.template as<ProcessData<1>>().toFrameData();

						while (fd.next())
						{
							node.getWrappedObject().processFrame(fd.toSpan());
						}
					});
				}
				else if (numChannels == 2)
				{
					cb->forEachBlock(blockSize, [&](ProcessDataDyn& d)
					{
						auto fd = d.template as<ProcessData<2>>().toFrameData();

						while (fd.next())
						{
							node.getWrappedObject().processFrame(fd.toSpan());
						}
					});
				}
			}
			if (capture != nullptr)
			{
				capture->elapsedMs = Time::getMillisecondCounterHiRes() - start;
				capture->specs = ps;
				capture->sampleRate = cb->getSampleRate();
				capture->audio.makeCopyOf(cb->getSignal());
			}
		}

		if (capture == nullptr && hasOption(Options::OutputFile))
		{
			SimpleProfiler wf("writing files");
			auto targetFile = getProcessOutputFile(ps, getOption(Options::OutputFile, "default"));
			auto result = cb->writeOutputSignal(targetFile, hasOption(Options::Agent), osFactor, exportMetadata);
			if (result.failed())
			{
				logError(result.getErrorMessage());
				errorCode = 1;
			}
		}

		targets.disconnect();
		node.getWrappedObject().setObject(nullptr);
 		bool debugCallsEnabled = !getOptimizations().contains(OptimizationIds::NoDebugCalls);
		if (auto* session = dynamic_cast<SnexSession*>(compiler->selectedBackend.get()))
		{
			const auto& passes = session->getGlobalScope().getOptimizationPassList();
			debugCallsEnabled = !passes.contains(OptimizationIds::NoDebugCalls);
		}
		else if (auto* native = dynamic_cast<HardcodedSnexObject*>(compiler->selectedBackend.get()))
			debugCallsEnabled = native->hasDebugCalls();
		jsEngine->notifyFinished(osFactor, debugCallsEnabled);
	}

	return errorCode;
}

int CommandLineRunner::validate()
{
	if (networkSource.isNotEmpty())
		return compile();

	auto inputFile = getFileFromOption(Options::InputFile);

	return validateInternal(inputFile);
}

int CommandLineRunner::validateInternal(const File& f)
{
	MemoryBlock mb;

	auto read = input::readArtifact(f, mb);
	if (read.wasOk()) return validateArtifact(mb);
	logError("Cannot read SNOB: " + f.getFullPathName() + ": " + read.getErrorMessage());
	return 1;
}

void CommandLineRunner::publishVariants(const File& destination, const MemoryBlock& mono, const MemoryBlock* poly)
{
	const auto sibling = destination.getSiblingFile(destination.getFileNameWithoutExtension() + "_poly.snob");
	const bool manageSibling = hasOption(Options::WrapNodeClass) || networkSource.isNotEmpty();
	const bool hadMono = destination.existsAsFile();
	const bool changeSibling = poly != nullptr || (manageSibling && sibling.existsAsFile());
	if (changeSibling && sibling.exists())
	{
		// An older standalone project may have used the now reserved suffix for an unrelated node.
		MemoryBlock existing;
		snex::snob::Artifact::Metadata metadata;
		if (!sibling.existsAsFile() || input::readArtifact(sibling, existing).failed() ||
		    snex::snob::Artifact::readMetadata(existing, metadata).failed() || !metadata.nodeProperties.isPolyphonic)
			throw UriError::fail("Cannot replace unrecognised _poly sibling: " + sibling.getFullPathName());
	}
	// Finish every potentially large write before replacing either variant. A same-directory
	// backup allows rollback by rename even if the second replacement runs out of disk space.
	auto temporary = [&] { return destination.getSiblingFile(".snex-" + Uuid().toString() + ".tmp"); };
	TemporaryFile stagedMono(destination, temporary()), stagedPoly(sibling, temporary());
	if (!stagedMono.getFile().replaceWithData(mono.getData(), mono.getSize()) ||
	    (poly && !stagedPoly.getFile().replaceWithData(poly->getData(), poly->getSize())))
		throw UriError::fail("Cannot stage SNOB: " + destination.getFullPathName());
	const auto backup = temporary();
	if (changeSibling && hadMono && !destination.copyFileTo(backup))
	{
		backup.deleteFile();
		throw UriError::fail("Cannot back up SNOB: " + destination.getFullPathName());
	}
	if (!stagedMono.overwriteTargetFileWithTemporary())
	{
		backup.deleteFile();
		throw UriError::fail("Cannot write output file: " + destination.getFullPathName());
	}
	if (changeSibling && !(poly ? stagedPoly.overwriteTargetFileWithTemporary() : sibling.deleteFile()))
	{
		const bool restored = hadMono ? backup.replaceFileIn(destination) : destination.deleteFile();
		if (!restored)
			logError("Cannot roll back SNOB: " + destination.getFullPathName() +
			         (hadMono ? "; previous file: " + backup.getFullPathName() : String()));
		throw UriError::fail("Cannot update polyphonic SNOB: " + sibling.getFullPathName());
	}
	if (changeSibling && hadMono) backup.deleteFile();

	logMessage("Output file: " + destination.getFullPathName() + " - wrote " + String(mono.getSize()) + " bytes");
	if (poly != nullptr)
		logMessage("Output file: " + sibling.getFullPathName() + " - wrote " + String(poly->getSize()) + " bytes");
}

int CommandLineRunner::validateArtifact(const MemoryBlock& bytes, const File& destination, const MemoryBlock* mono)
{
	snex::snob::Artifact::Metadata metadata;
	auto result = snex::snob::Runtime::validate(bytes, getChannelCount(), &metadata);
	if (result.failed())
	{
		logError(result.getErrorMessage());
		return 1;
	}

	// Publish only validated bytes, before replacing the agent log with artifact metadata.
	if (mono != nullptr)
	{
		snex::snob::Artifact::Metadata monoMetadata;
		if (auto check = snex::snob::Runtime::validate(*mono, getChannelCount(), &monoMetadata); check.failed())
			throw UriError::fail(check.getErrorMessage());
		if (auto check = snex::snob::Runtime::checkVoicePair(monoMetadata, metadata); check.failed())
			throw UriError::fail(check.getErrorMessage());
		publishVariants(destination, *mono, &bytes);
	}
	else if (destination != File())
		publishVariants(destination, bytes, nullptr);

	auto obj = metadata.toJSON();
	if (hasOption(Options::Agent))
		output = obj.getDynamicObject();
	else
		logMessage(JSON::toString(obj, false));
	return 0;
}

int CommandLineRunner::create()
{
	using namespace scriptnode;


	auto f = getFileFromOption(Options::OutputFile);
	

	if (f.existsAsFile())
	{
		logError(f.getFullPathName() + " already exists");
		return 1;
	}

	auto jsFile = f.withFileExtension(".js");
	if (project->active())
	{
		jsFile = project->resolve(jsFile.getFileName(), ProjectContext::Resource::Metadata);
		if (getOption(Options::OutputFile).startsWith("{PROJECT_FOLDER}"))
			if (auto r = f.getParentDirectory().createDirectory(); r.failed())
				throw UriError::fail(r.getErrorMessage());
		if (hasOption(Options::RuntimeJavascript))
			if (auto r = jsFile.getParentDirectory().createDirectory(); r.failed())
				throw UriError::fail(r.getErrorMessage());
	}

	if (jsFile.existsAsFile() && hasOption(Options::RuntimeJavascript))
	{
		logError(jsFile.getFullPathName() + " already exists");
		return 1;
	}

	using CM = scriptnode::StaticNodeProperties::ChannelMask;
	using CallbackId = SnexCallableObjectBase::FunctionCollection::CallbackSlot;

	auto wrap = hasOption(Options::WrapNodeClass);
	auto channelMask = (CM)(getOption(Options::ChannelCount, "7").getIntValue());

	auto parameterList = StringArray::fromTokens(getOption(Options::Parameters, ""), ",", "");
	parameterList.trim();
	parameterList.removeEmptyStrings();
	parameterList.removeDuplicates(false);

	std::vector<parameter::pod> parameters;

	for (const auto& p : parameterList)
	{
		auto id = p.upToFirstOccurrenceOf(":", false, false).trim();
		auto value = p.fromFirstOccurrenceOf(":", false, false).getDoubleValue();

		parameter::pod data;
		data.ok = data.setId(id);
		if (!data.ok || id.trim().isEmpty()) throw UriError::fail("Invalid parameter ID: " + id);
		data.index = (int)parameters.size();
		data.defaultValue = value;
		data.setRange({ jmin(0.0, value), jmax(1.0, value) });
		parameters.push_back(data);
	}
	

	if (channelMask == CM::UndefinedMask)
	{
		logError("Can't resolve channel mask for callbacks");
		return 1;
	}

	auto createJs = hasOption(Options::RuntimeJavascript);

	String msg;

	if (wrap)
	{
		msg << "Create voice-count ";
		msg << "`template <int NV> struct " << f.getFileNameWithoutExtension() << ";`";
	}
	else
	{
		msg << "create root function callbacks";
	}

	logMessage(msg);
	
	StringArray maskString;

	if (scriptnode::StaticNodeProperties::isChannelMatch(1, channelMask))
		maskString.add("mono");
	if (scriptnode::StaticNodeProperties::isChannelMatch(2, channelMask))
		maskString.add("stereo");
	if (scriptnode::StaticNodeProperties::isChannelMatch(4, channelMask))
		maskString.add("dynamic");

	logMessage("Creating callbacks for channels: " + maskString.joinIntoString("|"));

	UriLocation bl;
	bl.processorId = getUriProcessorId();
	bl.uri = f.getFullPathName();
	
	CommandLineCodeBuilder b(*this, { f.getFileNameWithoutExtension(), bl });
	const bool verbose = hasOption(Options::Verbose);
	b.setVerbose(verbose);
	b.setWrapNodeTemplate(wrap);

	if ((channelMask & CM::MonoMask) == 0)
	{
		b.setDisableBody(CallbackId::process1);
		b.setDisableBody(CallbackId::processFrame1);
	}

	if ((channelMask & CM::StereoMask) == 0)
	{
		b.setDisableBody(CallbackId::process2);
		b.setDisableBody(CallbackId::processFrame2);
	}

	if ((channelMask & CM::DynamicMask) == 0)
	{
		b.setDisableBody(CallbackId::processDyn);
		b.setDisableBody(CallbackId::processFrameDyn);
	}

	String header;
	if (!parameters.empty()) header << "#parameters\nexport\n{\n";
	for (const auto& pData : parameters)
	{
		const auto id = pData.getId();
		const auto symbol = id.removeCharacters(" \t\r\n");
		header << "\t" << symbol << "[" << pData.min << " .. " << pData.max << ", DefaultValue:" << pData.defaultValue;
		if (id != symbol) header << ", ID:" << JSON::toString(var(id), true);
		header << "];\n";
		b.addParameter(pData.getId(), verbose ? "// default: " + String(pData.defaultValue) : String());
	}

	

	scriptnode::StaticNodeProperties defaultValues;

	b.addInitCode("SNEX_NODE(" + String(f.getFileNameWithoutExtension() + ");"));

#define ADD_INIT(x) b.addInitCode("static constexpr bool " + String(#x) + "() { return " + (defaultValues.x ? "true" : "false") + "; };");
	ADD_INIT(isModNode);
	ADD_INIT(isPolyphonic);
	ADD_INIT(hasTail);
	ADD_INIT(isSuspendedOnSilence);
	ADD_INIT(isProcessingHiseEvent);
	ADD_INIT(isNormalisedModulation);
#undef ADD_INIT

	b.addInitCode("static constexpr int getFixChannelAmount() { return -1; };");

	if (verbose)
		b.addInitCode("/* Complex data definitions. Change these to request complex data types. */");
	b.addInitCode("static constexpr int NumTables = 0;");
	b.addInitCode("static constexpr int NumSliderPacks = 0;");
	b.addInitCode("static constexpr int NumAudioFiles = 0;");
	b.addInitCode("static constexpr int NumFilters = 0;");
	b.addInitCode("static constexpr int NumDisplayBuffers = 0;");

	auto cp = b.makeCodeProvider();
	auto s = cp->getContent(bl.uri);
	auto cd = makeCreateData(f.getFullPathName());
	if (!parameters.empty())
	{
		s.second = header + "};\n#endparameters\n\n" + s.second;
		cp = std::make_unique<SnexSession::RawStringProvider>(s.second, bl.uri, Identifier(cd.getInstanceId()));
		cd.parameters = parameters;
	}

	SnexSession::Ptr validator = new SnexSession(cd, std::move(cp));
	validator->setUseInterpreter(true);
	validator->finaliseRuntimeCallables();

	if (validator->getLastCompileResult().failed())
		throw UriError::fail(validator->getLastCompileResult().getErrorMessage());
	{
		if (!f.replaceWithText(s.second)) throw UriError::fail("Cannot write " + bl.uri);
		b.logMessage("Created SNEX file " + f.getFullPathName());
		

		if (createJs)
		{
			String jsContent = BuildConfig::javascript();

			const auto id = parameters.empty() ? String() : parameters.front().getId();
			const auto scheme = StockJavascriptRuntimeCallable::registerMetadataScheme(channelMask == CM::MonoMask, id);
			for (const auto& mt : scheme)
			{
				if (mt.getRootId() == Identifier("GlobalCableEvents"))
					jsContent << "var GlobalCableEvents = [];\n";
				else if (mt.getRootId() == Identifier("RuntimeTargets"))
					jsContent << "var RuntimeTargets = {};\n";
				else if (mt.getRootId() == Identifier("ParameterEvents") && parameters.empty())
					jsContent << "var ParameterEvents = [];\n";
				else
					jsContent << mt.toHelpString(verbose) << "\n";
			}

			if (!jsFile.replaceWithText(jsContent))
				throw UriError::fail("Cannot write " + jsFile.getFullPathName());
			logMessage("Created JS metadata file " + jsFile.getFullPathName());
		}

		
		
	}

	SnexCallableObjectNode n;
	n.setObject(validator.get());
	auto fc = n.getScriptnodeFunctions();
	auto properties = fc->nodeProperties;
	

	jassert(properties.channelMaskFromDefinedCallbacks == channelMask);

	logMessage("Node properties:\n" + JSON::toString(properties.toJSON()));

	auto cwd = getFile("");

	String runCommand;
	runCommand << "Process with command:\n";
	auto target = getOption(Options::OutputFile);
	runCommand << "snex_compiler process --input:"
	           << (target.startsWith("{PROJECT_FOLDER}") ? target : f.getRelativePathFrom(cwd));
	
	if (hasOption(Options::WrapNodeClass))
		runCommand << " --wrap-node [--poly]";

	logMessage(runCommand);

	return 0;
}

SnexCallableObjectBase::CreateData CommandLineRunner::makeCreateData(const String& uri, String* resolved)
{
	SnexCallableObjectBase::CreateData cd;
	cd.url.first = networkSource.isNotEmpty() ? networkId : input::instanceId(uri);
	cd.url.second.processorId = getUriProcessorId();
	cd.url.second.uri = uri;

#if HISE_INCLUDE_GRAPH_PREPROCESSOR
	auto text = uri.endsWithIgnoreCase(".snob") || selectedMode.action == Action::Create
		? String() : (networkSource.isNotEmpty() ? networkSource : getUriContent(uri).second);

	if (resolved && networkSource.isEmpty() && project->sourceLibraries && text.contains("#include"))
	{
		jit::GlobalScope scope;
		scope.setPreprocessorDefinitions(preprocessors, false);
		auto original = text;
		auto status = jit::SourceLibraries::prepareHandwritten(project->sourceLibraries, text, cd.url.second,
			scope.getPreprocessorDefinitions(), &cd.linkedNamespaces);

		if (!status.wasOk())
			throw status;

		if (text != original)
			*resolved = text;
	}
	if (text.contains("#parameters") || text.contains("#endparameters") || text.contains("#graph") ||
	    text.contains("setParameter"))
	{
		jit::Preprocessor pp(text);
		pp.setCurrentFileName(uri);
		jit::GlobalScope scope;
		scope.setPreprocessorDefinitions(preprocessors, false);
		pp.addDefinitionsFromScope(scope.getPreprocessorDefinitions());
		pp.setIncludableLibraryNamespaces(Types::SnexObjectDatabase::getAvailableLibraryList());
		String processed;
		jit::Diagnostics::Source input { text, cd.url.second, getChannelCount(), false, project->sourceLibraries };
		// Report the graph generation boundary here, before a standalone JIT pass loses project imports.
		const bool executable = selectedMode.action == Action::Compile || selectedMode.action == Action::Process;
		auto analysis = jit::Diagnostics::prepare(input, pp, processed, executable && text.contains("#graph"));
		for (const auto& issue : analysis->blockIssues)
		{
			if (issue.errorType == UriError::Error) throw issue;
			logUriError(SourceType::Compilation, issue);
		}
		if (auto it = analysis->interfaces.find(cd.getInstanceId()); it != analysis->interfaces.end())
			for (const auto& p : it->second.parameters)
			{
				cd.parameters.push_back(p.info);
				cd.parameterUnits.add(scriptnode::metadata::unitName(p.unit));
			}
	}
#endif
	cd.numChannels = getChannelCount();
	cd.optimizations = getOptimizations();
	cd.preprocessors = preprocessors;
	cd.rootDirectory = getFile("");
#if !SNEX_CLI_EMBEDDED
	if (project->inventory && !project->inventory->nodes.empty())
		cd.projectNodes = std::make_shared<ProjectProvider>(project->inventory);
#endif
	// Compile and process must select the same voice specialization before wrapping.
	polyHandler.setEnabled(hasOption(Options::Polyphonic));
	cd.polyHandler = &polyHandler;

	cd.context = SnexCallableObjectBase::CreateData::Context::RawFunctions;

	if (selectedMode.action == Action::Process || selectedMode.action == Action::Create)
		cd.context = SnexCallableObjectBase::CreateData::Context::ScriptnodeCallbacks;

	if (networkSource.isNotEmpty() || hasOption(Options::WrapNodeClass))
		cd.context = SnexCallableObjectBase::CreateData::Context::WrappedTemplateNode;

	cd.owner = this;
	return cd;
}

File CommandLineRunner::getProcessOutputFile(PrepareSpecs ps, const String& wildcard) const
{
	auto f = wildcard;

	if(wildcard == "default")
		f = String(project->active() ? "{PROJECT_FOLDER}" : "renders/")
		    + "{input}-{backend}-{sampleRate}Hz-{channels}ch-{blockSize}-{oversampling}x.wav";

	f = f.replace("{input}", input::instanceId(getInputUri()) + renderSuffix);
	if (scenarioIndex >= 0)
		f = f.replace("{scenario}", String(scenarioIndex));
	f = f.replace("{backend}", getBackend().toString());
	f = f.replace("{sampleRate}", String(ps.sampleRate));
	f = f.replace("{channels}", String(ps.numChannels));
	f = f.replace("{blockSize}", String(ps.blockSize));
	f = f.replace("{oversampling}", getOption(Options::Oversampling, "1"));
	return f.startsWith("{PROJECT_FOLDER}") ? project->resolve(f, ProjectContext::Resource::Render) : getFile(f);
}

int CommandLineRunner::perform()
{
	if (!hasOption(Options::TimeReport) || !selectedMode.options.count(Options::TimeReport))
		return performAction();

	ProfileReport report;
	SimpleProfiler total("total runtime");
	const int result = performAction();
	total.flush();
	// Successful SNOB validation replaces the original agent output with artifact metadata.
	output->setProperty("profiles", Array<var>());
	report.publish(*this);
	return result;
}

void CommandLineRunner::resolveBuildConfig(const BuildSettings& parent, const String& dependency)
{
	if (dependency.isEmpty())
	{
		auto* explicitValues = buildOverrides.getDynamicObject();
		if (hasOption(Options::ChannelCount)) explicitValues->setProperty("NumChannels", getChannelCount());
		if (hasOption(Options::Optimizations))
			explicitValues->setProperty("Optimizations", getOption(Options::Optimizations));
		explicitValues->setProperty("Preprocessors", preprocessors);
	}
	const auto source = getJavascriptSource();
	try
	{
		buildConfig = BuildConfig::resolve(source.content.second, buildOverrides, parent);
	}
	catch (const UriError& error)
	{
		throw UriError::fail(source.uri + ": " + error.errorMessage);
	}
	// The SNOB exporter serializes an empty pass list as O0, unlike a JIT session. Make the
	// resolved project default explicit so a direct publication stays fresh when used as a child.
	const bool publishing = project->active() && selectedMode.action == Action::Compile;
	if (dependency.isEmpty() && !buildConfig.declared && !publishing)
		return;
	const auto& settings = buildConfig.settings;
	preprocessors = settings.definitions;
	for (const auto& entry : metadataDefinitions.getDynamicObject()->getProperties())
		if (preprocessors.hasProperty(entry.name))
			throw UriError::fail("Conflicting metadata definition: " + entry.name.toString());
	if (buildConfig.declared || dependency.isNotEmpty() || hasOption(Options::ChannelCount))
		options[Options::ChannelCount] = String(settings.channels);
	options[Options::Optimizations] = settings.optimizations;
	if (buildConfig.polyphonic && selectedMode.action == Action::Compile)
		options[Options::Polyphonic] = {};
}

int CommandLineRunner::performAction()
{
	if (hasOption(Options::WorkingDirectory))
	{
		auto cwd = getFile("");

		if (!cwd.isDirectory())
		{
			logError("working directory " + cwd.getFullPathName() + " is not a directory");
			return 1;
		}
	}

	try
	{
		const auto action = selectedMode.action;
		const auto pattern = getOption(Options::InputFile);
		if ((action == Action::Process || action == Action::Run || action == Action::Compare || action == Action::Launch)
		    && !expandedInput && pattern.containsAnyOf("*,"))
		{
			Array<StringArray> commands;
			for (const auto& uri : input::inputs(*this, pattern))
			{
				auto args = arguments;
				for (int i = 1; i < args.size(); ++i)
					if (args[i].startsWith("--input:"))
						args.set(i, "--input:" + uri);
				commands.add(args);
			}
			return executeCommands(commands, {}, selectedMode.modeName);
		}
		if (project->active() && (action == Action::Create || action == Action::Compile || action == Action::Process))
		{
			const auto source = getFileFromOption(action == Action::Create ? Options::OutputFile : Options::InputFile);
			if (source.hasFileExtension("snex;snexpanded") && project->isNetworkFile(source))
				options[Options::WrapNodeClass] = {};
		}
#if !SNEX_CLI_EMBEDDED
		if (action == Action::Compile || action == Action::Validate || action == Action::Process ||
		    action == Action::Run || action == Action::Launch)
			resolveBuildConfig({}, {});
#endif
		if (action == Action::Compile || action == Action::Validate || action == Action::Process)
			prepareNetworkInput();
#if !SNEX_CLI_EMBEDDED
		if (project->inventory && (action == Action::Compile || action == Action::Process || action == Action::Run))
		{
			buildConfig.settings.channels = getChannelCount();
			resolveProjectInputs();
		}
#endif

		switch (action)
		{
#if SNEX_CLI_EMBEDDED
		case Action::List:
		{
			Array<var> inputs;
			logMessage("Backends: cpp, jit, debug");
			for (const auto& item : EmbeddedData::getInputs())
			{
				const auto uri = String::fromUTF8(item.uri);
				inputs.add(uri);
				logMessage(uri);
			}
			output->setProperty("inputs", inputs);
			output->setProperty("backends", Array<var> { "cpp", "jit", "debug" });
			return 0;
		}
#endif
		case Action::Compare:
			return compare();
		case Action::Help:
			return printHelp();
			break;
		case Action::Version:
			return printVersion();
			break;
#if !SNEX_CLI_EMBEDDED
		case Action::Project:
			return inspectProject();
		case Action::Export:
			return exportProject();
#endif
#if HISE_INCLUDE_GRAPH_PREPROCESSOR && !SNEX_CLI_EMBEDDED
		case Action::Convert:
			return convertNetwork();
#endif
#if HISE_INCLUDE_GRAPH_PREPROCESSOR && HISE_INCLUDE_SNEX_PREPROCESSOR && !SNEX_CLI_EMBEDDED
		case Action::ExpandGraph:
			return expandGraph();
		case Action::TestCables:
		case Action::TestLibrary:
			return runSourceTests(selectedMode.action == Action::TestLibrary);
#endif
		case Action::Compile:
			return compile();
			break;
		case Action::Launch:
			return launch();
		case Action::Run:
			return performRun();
			break;
		case Action::Process:
			return performProcess();
		case Action::Validate:
			return validate();
		case Action::Create:
			return create();
		}
	}
	catch (UriError& e)
	{
		if (e.uri.isNotEmpty()) logUriError(SourceType::Compilation, e);
		else logError(e.errorMessage);
		return 1;
	}

	logError("unimplemented mode");
	return 1;
}

std::unique_ptr<CommandLineSession> CommandLineRunner::createCompiler()
{
	SimpleProfiler sp("creating compiler");

#if SNEX_CLI_EMBEDDED
	const auto* item = EmbeddedData::find(getInputUri());
	if (item == nullptr)
		throw UriError::fail("Unknown embedded input: " + getInputUri());
	if (!defaultsApplied && getBackend() == Identifier("cpp") && (preprocessors.getDynamicObject()->getProperties().size() != 0 ||
	                                         hasOption(Options::Optimizations)))
		throw UriError::fail("Native definitions and optimizations are fixed at export; use --backend:jit to override");
	const auto defaults = JSON::parse(String::fromUTF8(item->definitions));
	preprocessors = preprocessors.clone();
	for (const auto& entry : defaults.getDynamicObject()->getProperties())
	{
		if (metadataDefinitions.hasProperty(entry.name))
			throw UriError::fail("Conflicting export definition: " + entry.name.toString());
		if (!preprocessors.hasProperty(entry.name))
			preprocessors.getDynamicObject()->setProperty(entry.name, entry.value);
	}
	if (!hasOption(Options::Optimizations))
		options[Options::Optimizations] = String::fromUTF8(item->optimizations);
	if (!hasOption(Options::ChannelCount))
		options[Options::ChannelCount] = String(item->channels);
	if (item->wrapped)
		options[Options::WrapNodeClass] = {};
	defaultsApplied = true;
#endif
	String resolved;
	auto cd = makeCreateData(getInputUri(), &resolved);
#if SNEX_CLI_EMBEDDED
	if (*item->linkedNamespaces != 0)
		cd.linkedNamespaces = StringArray::fromTokens(String::fromUTF8(item->linkedNamespaces), ",", "");
#endif

	MultiBackendFactory f;
	f.setBackend(getBackend(), resolved.isEmpty() ? networkSource : resolved);
	SnexCallableObjectBase::Ptr ptr;
#if SNEX_CLI_EMBEDDED
	if (getBackend() == Identifier("cpp"))
	{
		auto factory = getSnexCallableObjectFactory();
		if (factory != nullptr)
			ptr = factory->create(cd);
	}
	else
#endif
		ptr = f.create(cd);

	if (ptr != nullptr)
	{
		// An empty pass list requests session defaults. Explicit O0 instead means no passes.
		if (getOption(Options::Optimizations).trim() == "O0")
			if (auto session = dynamic_cast<SnexSession*>(ptr.get()))
				session->getGlobalScope().clearOptimizations();

		return std::make_unique<CommandLineSession>(*this, cd.url.second, ptr);
	}

	return nullptr;
}

std::unique_ptr<MetadataProviderBase> CommandLineRunner::createMetadataProvider()
{
	SimpleProfiler sp("creating metadata engine");

	std::unique_ptr<MetadataProviderBase> metadata;

	auto source = getJavascriptSource();
	if (!source.content.first && hasOption(Options::RuntimeJavascript))
		throw UriError::fail("Missing Javascript metadata: " + source.uri);

	if (source.content.first)
	{
		UriLocation uri;
		uri.processorId = getUriProcessorId();
		uri.uri = source.uri;
		const int factor = jlimit(1, 16, getOption(Options::Oversampling, "1").getIntValue());
		if (!isPowerOfTwo(factor))
			throw UriError::fail("--oversample factor must be power of two");
		auto engine = new StockJavascriptRuntimeCallable(uri, *this, source.resourceRoot, source.content.second,
		                                                  getTestNamesFromEnum(), javascriptDefinitions(), factor, project->root);
		engine->setIsPolyphonic(hasOption(Options::Polyphonic));

		metadata.reset(engine);
	}
	else
	{
		metadata.reset(new ExportedMetadataProvider(getChannelCount()));
	}

	return metadata;
}

int CommandLineRunner::parse(const StringArray& cliArgs)
{
	if (cliArgs.isEmpty())
		return parse(StringArray { "help" });

	std::vector<ModeData> allModes;

	for (int i = 0; i < (int)Action::numActions; i++)
		allModes.push_back(getHelp((Action)i));

	arguments = cliArgs;
	auto mode = cliArgs[0];
	if (mode == "expand") mode = "expand-graph";

	for (const auto& m : allModes)
	{
		if (m.modeName == mode)
		{
			selectedMode = m;
			break;
		}
	}

	std::vector<OptionData> allOptions;

	for (int i = 0; i < (int)Options::numOptions; i++)
		allOptions.push_back(getHelp((Options)i, selectedMode.action));

	for (int i = 1; i < cliArgs.size(); i++)
	{
		const auto& ca = cliArgs[i];
		bool matched = false;
		for (const auto& o : allOptions)
		{
			const bool definition = o.o == Options::Preprocessor || o.o == Options::Metadata;
			if (!(o.definedMeansTrue ? ca == o.name : ca.startsWith(o.name)))
				continue;

			auto target = selectedMode.options.find(o.o);
			if (target == selectedMode.options.end() && selectedMode.action == Action::Launch)
				break; // Validate overrides against the selected target command later.

			matched = true;
			if (selectedMode.action == Action::Project && target == selectedMode.options.end())
				logError("Unsupported project option: " + ca);
			else if (selectedMode.action == Action::Convert && target == selectedMode.options.end())
				logError("Unsupported convert option: " + ca);
			else if (selectedMode.action == Action::Compare && target == selectedMode.options.end())
				logError("Unsupported compare option: " + ca);
			else if (selectedMode.action == Action::Export && target == selectedMode.options.end())
				logError("Unsupported export option: " + ca);
			else if (definition)
			{
				if (target == selectedMode.options.end())
					logError("Unsupported definition: " + ca);
				else if (auto result = addDefinition(preprocessors, metadataDefinitions, ca); result.failed())
					logError(result.getErrorMessage());
			}
			else if (!o.definedMeansTrue && (ca == o.name || ((selectedMode.action == Action::Export ||
			         selectedMode.action == Action::Compare || selectedMode.action == Action::Convert) &&
			         !definition && ca.fromFirstOccurrenceOf(":", false, false).isEmpty())))
				logError("Missing argument for " + o.name);
			else
				options[o.o] = ca.fromFirstOccurrenceOf(":", false, false);

			if (target != selectedMode.options.end())
				target->second = ArgMode::Resolved;
			break;
		}
		if (!matched && selectedMode.action == Action::Project)
			logError("Unknown project option: " + ca);
		if (!matched && selectedMode.action == Action::Convert)
			logError("Unknown convert option: " + ca);
		if (!matched && selectedMode.action == Action::Compare)
			logError("Unknown compare option: " + ca);
		if (!matched && selectedMode.action == Action::Export)
			logError("Unknown export option: " + ca);
		if (!matched && selectedMode.action == Action::Launch)
			launchOverrides.add(ca);
	}

	if (selectedMode.action == Action::Unknown)
	{
		logError("No mode specified");
		return errorCode;
	}

#if SNEX_CLI_EMBEDDED
	if (selectedMode.options.count(Options::InputFile) && !hasOption(Options::InputFile))
	{
		const auto& inputs = EmbeddedData::getInputs();
		if (inputs.size() == 1)
			options[Options::InputFile] = String::fromUTF8(inputs.front().uri);
		const bool hasScript = selectedMode.action == Action::Launch && hasOption(Options::RuntimeJavascript);
		if (hasOption(Options::InputFile) || hasScript)
			selectedMode.options[Options::InputFile] = ArgMode::Resolved;
	}
#endif
#if !SNEX_CLI_EMBEDDED
	const auto cwd = getFile("");
	if (!nestedInvocation && cwd.getChildFile("project_info.xml").existsAsFile())
		project = new ProjectContext(cwd);
	if (project->active() && !nestedInvocation)
		project->inventory = new ProjectInventory(cwd, hasOption(Options::ClearCache));

	if (project->active() && selectedMode.action == Action::Export && !hasOption(Options::OutputFile))
	{
		options[Options::OutputFile] = "{PROJECT_FOLDER}" + getOption(Options::ProjectName, "SnexRunner");
		selectedMode.options[Options::OutputFile] = ArgMode::Resolved;
	}
#endif
	for (const auto& o : selectedMode.options)
	{
		if (o.second == ArgMode::Required)
		{
			auto h = getHelp(o.first);
			logError("missing CLI option " + h.name.quoted('`'));
		}
	}

	return errorCode;
}

bool CommandLineRunner::hasOption(Options o) const
{
	return options.find(o) != options.end();
}

File CommandLineRunner::getFileFromOption(Options o) const
{
	auto filePath = getOption(o);

	if (selectedMode.options.find(o) == selectedMode.options.end())
	{
		// this shouldn't ever happen as the option request is internal logic
		jassertfalse;
		
		return File();
	}

	auto m = selectedMode.options.at(o);

	if (filePath.isEmpty())
	{
		if (m == ArgMode::Required)
			throw UriError::fail("missing file argument for " + getHelp(o).name);

		return File();
	}

	using Resource = ProjectContext::Resource;
	if (o == Options::Trace && project->active() && !filePath.containsAnyOf("/\\")
	    && !filePath.startsWith("{PROJECT_FOLDER}"))
		filePath = "{PROJECT_FOLDER}" + filePath;

	if (filePath.startsWith("{PROJECT_FOLDER}"))
	{
		if (o == Options::Trace)
			return project->resolve(filePath, Resource::Dump);
		if (o == Options::RuntimeJavascript || (o == Options::InputFile && filePath.endsWithIgnoreCase(".js")))
			return project->resolve(filePath, Resource::Metadata);
		if (o == Options::OutputFile && selectedMode.action == Action::Export)
			return project->resolve(filePath, Resource::Export);
		if (o == Options::OutputFile && selectedMode.action == Action::Process)
			return project->resolve(filePath, Resource::Render);
	}
	return getFile(filePath);
}

File CommandLineRunner::getFileWithFallbackFromInputFile(Options o, const String& fileExtension) const
{
	auto realFile = getFileFromOption(o);

	if (realFile == File())
	{
		auto f = getFileFromOption(Options::InputFile);
		return f.withFileExtension(fileExtension);
	}

	return realFile;	
}

int CommandLineRunner::getChannelCount() const
{
	return jlimit(1, NUM_MAX_CHANNELS, getOption(Options::ChannelCount, "2").getIntValue());
}

Identifier CommandLineRunner::getBackend() const
{
	auto b = getOption(Options::Backend, SNEX_CLI_EMBEDDED ? "cpp" : "jit");
	
#if SNEX_CLI_EMBEDDED
	if (b == "snob")
		throw UriError::fail("SNOB input is not available in the embedded runner");
#else
	if (b == "cpp")
		throw UriError::fail("The cpp backend requires an exported SnexRunner executable");
	if (getInputUri().endsWithIgnoreCase(".snob"))
		b = "snob";
#endif

	return Identifier(b);
}

bool CommandLineRunner::isDebugBackend() const
{
	return getBackend() == Identifier("debug") ||
		   getBackend() == Identifier("interpreter");
}

String CommandLineRunner::getOption(Options o, const String& defaultValue) const
{
	if (options.find(o) != options.end())
	{
		return options.at(o);
	}

	return defaultValue;
}

std::map<int, String> CommandLineRunner::getTestNamesFromEnum() const
{
	snex::Diagnostics::Source source;
	source.baseLocation.processorId = getUriProcessorId();
	source.baseLocation.uri = getInputUri();
	source.numChannels = 2;
#if HISE_INCLUDE_SNEX_PREPROCESSOR && HISE_INCLUDE_GRAPH_PREPROCESSOR
	source.sourceLibraries = project->sourceLibraries;
#endif
	source.code = getUriContent(source.baseLocation.uri).second;

	std::map<int, String> testNamesFromEnum;

	if (auto t = snex::Diagnostics::buildDiagnosticTree(source))
	{
		if (auto unitTestEnum = t->getSubTreeWithId("unit_tests", true))
		{
			if (unitTestEnum->category == Identifier("enum"))
			{
				for (auto v : *unitTestEnum)
				{
					auto enumId = v->id.toString();
					auto enumValue = (int)v->data->getProperty("value");
					testNamesFromEnum[enumValue] = "unit_tests::" + enumId;
				}
			}
		}
	}

	return testNamesFromEnum;
}

StringArray CommandLineRunner::getOptimizations() const
{
	auto sa = BuildSettings::passes(getOption(Options::Optimizations));
	if (sa.isEmpty()) return {};

	if (isDebugBackend() && sa.contains(OptimizationIds::NoDebugCalls))
	{
		const_cast<CommandLineRunner*>(this)->logMessage("reenabled debug calls for debug build configuration");
		sa.removeString(OptimizationIds::NoDebugCalls);
	}

	return sa;
}



}
} // namespace snex
