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

#pragma once

namespace snex {
namespace cli {
using namespace juce;
using namespace hise;

struct CommandLineRunner : public UriErrorLogger,
						   public SnexCallableObjectBase::Holder
{
	enum class Action
	{
		Unknown,
		Help,
		Version,
		Create,
		Validate,
		Compile,
		Export,
		Compare,
		List,
		Process,
		Run,
		Launch,
		Debug,
		Lsp,
		ExpandGraph,
		TestCables,
		TestLibrary,
		Convert,
		Project,
		numActions
	};

	enum class Options
	{
		Optimizations,
		InputFile,
		OutputFile,
		OutputDirectory,
		ProcessData,
		HisePath,
		ProjectName,
		BuildConfig,
		Build,
		CppFormat,
		Backend,
		Backends,
		Tolerance,
		NoOutput,
		ExportMetadata,
		Function,
		Arguments,
		Profile,
		Trace,
		Agent,
		Oversampling,
		BlockSize,
		Seed,
		Polyphonic,
		WrapNodeClass,
		WrappedInputs,
		DumpMir,
		DumpAst,
		DumpSource,
		DumpCpp,
		Parameters,
		WorkingDirectory,
		ClearCache,
		PublicInterface,
		Dependencies,
		CompileSettings,
		Status,
		Filter,
		Outdated,
		Errors,
		RuntimeJavascript,
		ChannelCount,
		Verbose,
		Preprocessor,
		Metadata,
		Config,
		ListConfigs,
		FailFast,
		TimeReport,
		Stdout,
		Force,
		numOptions
	};

	enum class ArgMode
	{
		Required,
		Optional,
		Resolved,
		NotNeeded
	};

	struct ModeData
	{
		Action action = Action::Unknown;
		String modeName;
		String modeDescription;
		std::map<Options, ArgMode> options;
	};

	static ModeData getHelp(Action a);

	struct OptionData
	{
		OptionData();;
		OptionData(Options o_, const String& a, const String& d);

		OptionData withCondition(bool condition, const String& customArgs, const String& customDescription) const;

		OptionData withDefinedMeansTrue() const
		{
			auto copy = *this;
			copy.definedMeansTrue = true;
			return copy;
		}

		bool definedMeansTrue = false;
		Options o;
		String name;
		String args;
		String description;
	};

	static OptionData getHelp(Options o, Action a=Action::Unknown);

	explicit CommandLineRunner(const File& directory, ProjectContext::Ptr inherited = nullptr);
	InvocationResult finish(int code);

	String getUriProcessorId() const override;
	std::pair<bool, String> getUriContent(const String& uri) const override;
	void handleAsyncUpdate() override {};

	File getFile(const String& path) const;

	int parse(const StringArray& cliArgs);
	int perform();

private:

	File workingDirectory;
	ProjectContext::Ptr project;
	bool nestedInvocation;
	BuildConfig buildConfig;
	var buildOverrides { new DynamicObject() };
	void resolveBuildConfig(const BuildSettings& parent, const String& dependency);
	struct ProjectBuild;
	void resolveProjectInputs();

	void resetReport();
	void logMessage(const String& message);
	void logError(const String& error);
	void logUriError(SourceType s, const UriError& e, NotificationType n = sendNotificationAsync) override;

	struct JavascriptSource
	{
		String uri;
		File resourceRoot;
		std::pair<bool, String> content;
	};

	int performAction();
	int printVersion();
	int inspectProject();
	int printHelp();
	int compile();
	int compileVariant(MemoryBlock& bytes, String& ast, String& mir);
	void publishVariants(const File& destination, const MemoryBlock& mono, const MemoryBlock* poly);
	int exportProject();
	int launch();
	int executeCommands(const Array<StringArray>& commands, const JavascriptSource& source, const String& name);
	int compare();
	int runScenario(struct ScenarioBindings& bindings, int index);
	struct Capture
	{
		var value;
		AudioSampleBuffer audio;
		PrepareSpecs specs {};
		double sampleRate = 0.0, elapsedMs = 0.0;
	};
	Capture* capture = nullptr;
	StringArray arguments;
	bool defaultsApplied = false;
	bool expandedInput = false;
	String renderSuffix;
	bool dumpCpp(CommandLineSession& compiler);
	int performRun();
	int performProcess();
	int performScenarios(std::unique_ptr<CommandLineSession> compiler);
	int processInstance(CommandLineSession* compiler, StockJavascriptRuntimeCallable* jsEngine);
	int validate();
#if HISE_INCLUDE_GRAPH_PREPROCESSOR && !SNEX_CLI_EMBEDDED
	int convertNetwork();
#endif
#if HISE_INCLUDE_GRAPH_PREPROCESSOR && HISE_INCLUDE_SNEX_PREPROCESSOR && !SNEX_CLI_EMBEDDED
	int expandGraph();
	int runSourceTests(bool standalone);
	bool prepareGraphFile(const File& source, String& text, bool singleNetwork);
#endif
	int validateInternal(const File& f);
	int validateArtifact(const MemoryBlock& bytes, const File& destination = {}, const MemoryBlock* mono = nullptr);
	void prepareNetworkInput();
	String networkSource, networkId;
	int create();

	String getInputUri() const;
	JavascriptSource getJavascriptSource() const;
	JavascriptSource launchSource;
	SnexCallableObjectBase::CreateData makeCreateData(const String& uri, String* resolved = nullptr);
	File getProcessOutputFile(PrepareSpecs ps, const String& wildcard) const;
	std::unique_ptr<CommandLineSession> createCompiler();
	std::unique_ptr<MetadataProviderBase> createMetadataProvider();
	bool hasOption(Options o) const;
	File getFileFromOption(Options o) const;
	File getFileWithFallbackFromInputFile(Options o, const String& fileExtension) const;
	int getChannelCount() const;
	Identifier getBackend() const;
	bool isDebugBackend() const;
	String getOption(Options o, const String& defaultValue = String()) const;
	std::map<int, String> getTestNamesFromEnum() const;;
	StringArray getOptimizations() const;

	String consoleOutput, errorOutput;
	int errorCode = 0;
	DynamicObject::Ptr output;
	std::vector<UriError> messages;

	var preprocessors { new DynamicObject() };
	var metadataDefinitions { new DynamicObject() };
	var javascriptDefinitions() const;
	StringArray launchOverrides;
	Array<var> scenarios;
	int scenarioIndex = -1;
	ModeData selectedMode;
	std::map<Options, String> options;
	PolyHandler polyHandler;

	JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(CommandLineRunner);
};

} // namespace cli
} // namespace snex