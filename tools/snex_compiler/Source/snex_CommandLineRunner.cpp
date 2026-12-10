#include "snex_CommandLineRunner.h"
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
	ModeData d;
	d.action = a;

	switch (a)
	{
	case Action::Help:
		d.modeName = "--help";
		d.modeDescription = "Prints this help";
		break;
	case Action::Version:
		d.modeName = "version";
		d.modeDescription = "Returns the compiler version";
		break;
	case Action::Validate:
		d.modeName = "validate";
		d.modeDescription = "Validates a .snob file against the current scheme";
		d.options[Options::InputFile] = ArgMode::Required;
		d.options[Options::ChannelCount] = ArgMode::Optional;
		d.options[Options::Optimizations] = ArgMode::Optional;
		break;
	case Action::Compile:
		d.modeName = "compile";
		d.modeDescription = "Compiles a .snex file to a .snob file";
		d.options[Options::InputFile] = ArgMode::Required;
		d.options[Options::OutputFile] = ArgMode::Optional;
		d.options[Options::ChannelCount] = ArgMode::Optional;
		d.options[Options::Optimizations] = ArgMode::Optional;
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
		d.modeDescription = "Simulates a DSP processing context. Requires a SNEX file with fully defined scriptnode callbacks";
		d.options[Options::InputFile] = ArgMode::Required;
		d.options[Options::RuntimeJavascript] = ArgMode::Optional;
		d.options[Options::OutputFile] = ArgMode::Optional;
		d.options[Options::Backend] = ArgMode::Optional;
		d.options[Options::Optimizations] = ArgMode::Optional;
		d.options[Options::Profile] = ArgMode::Optional;
	}

	d.options[Options::Agent] = ArgMode::Optional;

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

CommandLineRunner::OptionData CommandLineRunner::getHelp(Options o)
{
	switch (o)
	{
	case Options::Arguments:
		return { o, "--args:{arg1,arg2,arg3}", "The literal arguments for the function call. If omitted, then zero values are used. Must match the requested `--function` signature" };
	case Options::Backend:
		return { o, "--backend:{cpp|snob|jit|debug}", "The selected backend for the operation. Options are: `cpp|snob|jit|debug`." };
	case Options::Function:
		return { o, "--function:{functionId}", "The root function to call" };
	case Options::InputFile:
		return { o, "--input:{filePath}", "The absolute or relative file path to the input file" };
	case Options::OutputFile:
		return { o, "--output:{filePath}", "The absolute or relative file path to the input file. If optional and ommitted, then it will be derived from the input file (`sibling.ext`)." };
	case Options::HisePath:
		return { o, "--hisePath:{filePath}", "The directory path to the HISE source code" };
	case Options::ChannelCount:
		return { o, "--channels:{C}", "The maximum amount of channels that the compiler is registering" };
	case Options::Optimizations:
		return { o, "--optimizations:O1|O2|O3|{Optimization1,Optimization2}", "A comma-separated list of optimizations to perform. Use O1|O2|O3 for a preselection or the full list:\n\t" + OptimizationIds::Helpers::getAllIds().joinIntoString(",")};
	case Options::RuntimeJavascript:
		return { o, "--js:{filePath}", "The absolute or relative file path to the Javascript metadata file. If optional and ommitted, then it will be derived from the input file (`sibling.js`)." };
	case Options::Agent:
		return { o, "--agent", "Enables JSON formatting of the output. Use this in agentic coding workflows." };
	}

	return { o, "--unimpl:{args}", "soon..." };
}

CommandLineRunner::CommandLineRunner()
{
	setEnableNotifications(false);

	output = new DynamicObject();
	output->setProperty("errors", Array<var>());
	output->setProperty("warnings", Array<var>());
	output->setProperty("logs", Array<var>());
}

CommandLineRunner::~CommandLineRunner()
{
	if (hasOption(Options::Agent))
	{
		auto response = JSON::toString(var(output.get()));
		std::cout << response;
		DBG(response);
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
			default: return "";
			}
		};

		for (const auto& m : messages)
		{
			msg << getPrefix(m.errorType) << m.toMessageWithLocation() << "\n";

			if (m.metadata.getDynamicObject() != nullptr)
				msg << JSON::toString(m.metadata) << "\n";
		}

		std::cout << msg;
		DBG(msg);
	}
}

String CommandLineRunner::getUriProcessorId() const { return "snex_compiler"; }

std::pair<bool, String> CommandLineRunner::getUriContent(const String& uri) const
{
	UriLocation l;
	l.processorId = getUriProcessorId();
	l.uri = uri;

	File cwd;
	auto f = l.getFile(cwd);

	if (f.existsAsFile())
		return { true, f.loadFileAsString() };

	return { false, String() };
}

File CommandLineRunner::getFile(const String& path)
{
	if (File::isAbsolutePath(path))
		return File(path);

	auto f = File::getCurrentWorkingDirectory();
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
	auto e = UriError::fail(error);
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
		std::cout << version;
		DBG(version);
	}

	return 0;
}

int CommandLineRunner::printHelp()
{
	String id = "snex-compiler";
	String description = "A command line utility for compiling & testing SNEX code";

	std::vector<ModeData> allModes;

	for (int i = 0; i < (int)Action::numActions; i++)
		allModes.push_back(getHelp((Action)i));

	std::map<Options, OptionData> allOptions;

	for (int i = 0; i < (int)Options::numOptions; i++)
		allOptions[(Options)i] = getHelp((Options)i);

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

				optionList.add(option.get());
			}

			mode->setProperty("options", var(optionList));

			output->setProperty(m.modeName, mode.get());
		}
	}
	else
	{
		String msg;
		String nl = "\n";

		msg << id << " - " << description << nl;
		msg << "Available actions: " << nl;

		for (auto m : allModes)
		{
			if (m.modeName.isEmpty())
				continue;

			msg << nl;
			msg << m.modeName << ": \t" << m.modeDescription << nl;

			if (!m.options.empty())
			{
				for (auto o : m.options)
				{
					auto op = allOptions[o.first];

					if (o.first == Options::Agent)
						continue;

					msg << "  " << op.name << op.args << " [" << argMode2String(o.second) << "] - " << op.description << nl;
				}
			}
		}

		std::cout << msg;
		DBG(msg);
	}

	return 0;
}

int CommandLineRunner::compile()
{
	auto inputFile = getFileFromOption(Options::InputFile);
	auto outputFile = getFileWithFallbackFromInputFile(Options::OutputFile, ".snob");

	logMessage("Compiling " + inputFile.getFullPathName());
	options[Options::Backend] = "snob";

	auto c = createCompiler();

	ExportedMetadataProvider p(getChannelCount());

	if (p.r.failed())
	{
		logError(p.r.getErrorMessage());
		return 1;
	}
	
	logMessage("Loaded " + String(p.getCallables().size()) + " internal runtime callables");

	if (!c->compile(p))
	{
		logError("compilation failed");
		return 1;
	}

	if (auto snobObject = dynamic_cast<mir_runtime::PortableMirSnexObject*>(c->selectedBackend.get()))
	{
		auto data = snobObject->getSnobData();
		outputFile.replaceWithData(data.getData(), data.getSize());
		logMessage("Output file: " + outputFile.getFullPathName() + " - wrote " + String(data.getSize()) + " bytes");
		return validateInternal(outputFile);
	}

	return errorCode;
	
}

int CommandLineRunner::performRun()
{
	if (auto jsEngine = createJavascriptEngine())
	{
		auto functionId = getOption(Options::Function, "");

		if (functionId.isEmpty())
		{
			logError("function ID is empty");
			return 1;
		}
		
		auto compiler = createCompiler();
		
		if (!compiler->compile(*jsEngine))
		{
			logError("compilation failed");
			return 1;
		}

		SnexCallableObjectBase::CallWrapper wrapper;
		wrapper.setObject(compiler->selectedBackend);

		int index = -1;
		int numArgs = 0;

		if (wrapper.getIndexAndNumArgsForSnexFunction(functionId, index, numArgs))
		{
			auto argsString = getOption(Options::Arguments, "").trim();
			auto args = StringArray::fromTokens(argsString, ",");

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

			auto returnValue = wrapper.call(index, var::NativeFunctionArgs(var(), argValues.getRawDataPointer(), numArgs));
			logMessage("Output: " + returnValue.toString());
			jsEngine = nullptr;

			return errorCode;
		}

		logError("Can't find function " + functionId.quoted('`'));
		return 1;
	}
}

int CommandLineRunner::performProcess()
{
	auto compiler = createCompiler();
	auto jsEngine = createJavascriptEngine();

	auto ok = compiler->compile(*jsEngine);

	if (!ok)
	{
		logError("compilation failed");
		return 1;
	}
	
	if (auto cb = jsEngine->createAudioCallbackSimulator())
	{
		scriptnode::SnexCallableObjectNode node;
		node.setObject(compiler->selectedBackend);

		if (compiler->selectedBackend->getBackend() == Identifier("interpreter"))
		{
			if (auto o = dynamic_cast<UriBreakpoint::Owner*>(compiler->selectedBackend.get()))
			{
				auto exec = dynamic_cast<snex::interpreter::Engine*>(o->getExecutor());
				jsEngine->setInterpreter(exec);
			}
		}

		auto ps = cb->getPrepareSpecs(512);

		auto numChannels = ps.numChannels;
		auto channelMask = node.getChannelConfigMask();
		
		auto hasMono = (channelMask & 1) != 0;
		auto hasStereo = (channelMask & 2) != 0;
		auto hasDynamic = (channelMask & 4) != 0;

		auto channelOk = false;

		if (numChannels < 3)
		{
			channelOk = (numChannels & channelMask) != 0;
			channelOk |= hasDynamic;
		}
		else
			channelOk = hasDynamic;

		if (!channelOk)
		{
			String defined;

			if (channelMask & 1)
				defined << "mono, ";
			if (channelMask & 2)
				defined << "stereo, ";
			if (channelMask & 4)
				defined << "dynamic, ";

			defined = defined.upToLastOccurrenceOf(", ", false, false);

			cb->logError("processing callback channels don't match test signal. Available: " + defined);
			return 1;
		}
		
		try
		{
			node.prepare(ps);
		}
		catch (scriptnode::Error e)
		{
			logError("scriptnode error");
			return 1;
		}
		
		cb->forEachBlock(512, [&](ProcessDataDyn& d)
		{
			node.process(d);
		});

		node.setObject(nullptr);
	}

	compiler = nullptr;
	jsEngine = nullptr;

	return errorCode;
}

int CommandLineRunner::validate()
{
	auto inputFile = getFileFromOption(Options::InputFile);

	return validateInternal(inputFile);
}

int CommandLineRunner::validateInternal(const File& f)
{
	MemoryBlock mb;

	if (f.loadFileAsData(mb))
	{
		mir_runtime::PortableMirRuntime runtime;

		auto [ok, metadata] = runtime.parseMetadata(mb, getChannelCount());

		if (!ok.wasOk())
		{
			logError(ok.getErrorMessage());
			return 1;
		}

		auto obj = metadata.toJSON();

		if (hasOption(Options::Agent))
			output = obj.getDynamicObject();
		else
			logMessage(JSON::toString(obj, false));
	}

	return 0;
}

int CommandLineRunner::perform()
{
	try
	{
		switch (selectedMode.action)
		{
		case Action::Help:
			return printHelp();
			break;
		case Action::Version:
			return printVersion();
			break;
		case Action::Compile:
			return compile();
			break;
		case Action::Run:
			return performRun();
			break;
		case Action::Process:
			return performProcess();
		case Action::Validate:
			return validate();
		}
	}
	catch (UriError& e)
	{
		logError(e.errorMessage);
		return 1;
	}

	logError("unimplemented mode");
	return 1;
}

std::unique_ptr<CommandLineSession> CommandLineRunner::createCompiler()
{
	auto f = getFileFromOption(Options::InputFile);

	UriLocation uri;
	uri.processorId = getUriProcessorId();
	uri.uri = f.getFullPathName();

	if (f.getFileExtension() == ".snob")
		options[Options::Backend] = "snob";

	return std::make_unique<CommandLineSession>(*this, uri, getOption(Options::Backend), getOptimizations());
}

std::unique_ptr<StockJavascriptRuntimeCallable> CommandLineRunner::createJavascriptEngine()
{
	auto f = getFileWithFallbackFromInputFile(Options::RuntimeJavascript, "js");

	UriLocation uri;
	uri.processorId = getUriProcessorId();
	uri.uri = f.getFullPathName();
	auto engine = std::make_unique<StockJavascriptRuntimeCallable>(uri, *this);
	engine->setTestNamesFromEnum(getTestNamesFromEnum());
	return engine;
}

int CommandLineRunner::parse(const StringArray& cliArgs)
{
	if (cliArgs.isEmpty())
	{
		selectedMode = getHelp(Action::Help);
		return 0;
	}
	

	std::vector<ModeData> allModes;

	for (int i = 0; i < (int)Action::numActions; i++)
		allModes.push_back(getHelp((Action)i));

	

	auto mode = cliArgs[0];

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
		allOptions.push_back(getHelp((Options)i));

	for (int i = 1; i < cliArgs.size(); i++)
	{
		auto ca = cliArgs[i];

		for (const auto& o : allOptions)
		{
			if (ca.startsWith(o.name))
			{
				options[o.o] = cliArgs[i].fromFirstOccurrenceOf(":", false, false);

				if (selectedMode.options.find(o.o) != selectedMode.options.end())
					selectedMode.options[o.o] = ArgMode::Resolved;
				else
					selectedMode.options[o.o] = ArgMode::NotNeeded;

				break;
			}
		}
	}

	if (selectedMode.action == Action::Unknown)
	{
		logError("No mode specified");
		return errorCode;
	}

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

	return getFile(filePath);
}

File CommandLineRunner::getFileWithFallbackFromInputFile(Options o, const String& fileExtension) const
{
	auto realFile = getFileFromOption(o);

	if (realFile == File())
	{
		auto f = getFileFromOption(Options::InputFile);
		return f.getSiblingFile(f.getFileNameWithoutExtension()).withFileExtension(fileExtension);
	}

	return realFile;	
}

int CommandLineRunner::getChannelCount() const
{
	return jlimit(1, NUM_MAX_CHANNELS, getOption(Options::ChannelCount, "2").getIntValue());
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
	auto f = getFileFromOption(Options::InputFile);

	snex::Diagnostics::Source source;
	source.baseLocation.processorId = getUriProcessorId();
	source.baseLocation.uri = f.getFullPathName();
	source.numChannels = 2;
	source.code = getUriContent(f.getFullPathName()).second;

	auto t = snex::Diagnostics::buildDiagnosticTree(source);

	std::map<int, String> testNamesFromEnum;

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

	return testNamesFromEnum;
}

StringArray CommandLineRunner::getOptimizations() const
{
	auto s = getOption(Options::Optimizations, "");

	if (s.isEmpty())
		return {};

	if (s.trim() == "O0")
		return {};

	if (s.trim() == "O1")
		return OptimizationIds::Helpers::getDefaultIds();

	if (s.trim() == "O2" || s.trim() == "O3")
		return OptimizationIds::Helpers::getAllIds();

	auto sa = StringArray::fromTokens(s.unquoted(), ",", "");
	sa.removeDuplicates(false);
	sa.removeEmptyStrings();
	return sa;
}



}
} // namespace snex