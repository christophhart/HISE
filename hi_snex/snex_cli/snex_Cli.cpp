// Opt-in unity implementation. Include after the application's JUCE module headers.
#include "snex_Cli.h"
#include "snex_TestSignalGenerator.h"
#include "snex_CommandLineHelpers.h"
#include "snex_BuildConfig.h"
#if !SNEX_CLI_EMBEDDED
#include "snex_ProjectInventory.h"
#endif
#include "snex_CommandLineRunner.h"
#include "snex_TestSignalGenerator.cpp"
#include "snex_CommandLineHelpers.cpp"
#include "snex_Input.cpp"
#include "snex_LaunchConfiguration.cpp"
#include "snex_BuildConfig.cpp"
#if !SNEX_CLI_EMBEDDED
#include "snex_ProjectInventory.cpp"
#include "snex_ProjectProvider.cpp"
#include "snex_ProjectBuild.cpp"
#include "snex_ProjectReport.cpp"
#endif
#include "snex_Scenarios.cpp"
#include "snex_Compare.cpp"
#include "snex_CommandLineRunner.cpp"
#if !SNEX_CLI_EMBEDDED
#include "snex_RunnerTemplate.cpp"
#include "snex_ProjectExport.cpp"
#endif

namespace snex::cli
{
File ProjectContext::resolve(const String& path, Resource type) const
{
	if (!active())
		throw UriError::fail("{PROJECT_FOLDER} requires project_info.xml in the working directory");

	String directory;
	switch (type)
	{
		case Resource::Network:  directory = "DspNetworks/Networks"; break;
		case Resource::Metadata: directory = "DspNetworks/Tests/Metadata"; break;
		case Resource::Audio:    directory = "AudioFiles"; break;
		case Resource::Render:   directory = "DspNetworks/Tests/renders"; break;
		case Resource::Replay:   directory = "DspNetworks/Tests/Replay"; break;
		case Resource::Dump:     directory = "DspNetworks/Tests/dumps"; break;
		case Resource::Export:   directory = "DspNetworks/Tests/Binaries"; break;
	}

	auto suffix = path.startsWith("{PROJECT_FOLDER}")
		? path.fromFirstOccurrenceOf("{PROJECT_FOLDER}", false, false).trimCharactersAtStart("/\\") : path;
	auto base = root.getChildFile(directory);
	auto file = base.getChildFile(suffix);
	if (file != base && !file.isAChildOf(base))
		throw UriError::fail("Path escapes project resource folder: " + path);
	return file;
}

bool ProjectContext::isNetworkFile(const File& file) const
{
	if (!active())
		return false;

	const auto folder = resolve({}, Resource::Network);
	const auto parent = file.getParentDirectory();
	if (parent == folder)
		return true;

	// The effective CWD may be canonical while an absolute input uses an alias (eg. /var on macOS).
	const auto id = folder.getFileIdentifier();
	return id != 0 && parent.getFileIdentifier() == id;
}

InvocationResult perform(const StringArray& args)
{
	return perform(args, File::getCurrentWorkingDirectory());
}

InvocationResult perform(const StringArray& args, const File& workingDirectory)
{
	auto tokens = args;
	tokens.trim();
	tokens.removeEmptyStrings();
	// Keep repeated -D and -M arguments for duplicate and case-sensitive name checks.
	CommandLineRunner runner(workingDirectory);
	auto code = runner.parse(tokens);
	if (code == 0)
		code = runner.perform();
	return runner.finish(code);
}
}
