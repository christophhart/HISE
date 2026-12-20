// Opt-in unity implementation. Include after the application's JUCE module headers.
#include "snex_Cli.h"
#include "snex_TestSignalGenerator.h"
#include "snex_CommandLineHelpers.h"
#include "snex_CommandLineRunner.h"
#include "snex_TestSignalGenerator.cpp"
#include "snex_CommandLineHelpers.cpp"
#include "snex_Input.cpp"
#include "snex_LaunchConfiguration.cpp"
#include "snex_Scenarios.cpp"
#include "snex_Compare.cpp"
#include "snex_CommandLineRunner.cpp"
#if !SNEX_CLI_EMBEDDED
#include "snex_RunnerTemplate.cpp"
#include "snex_ProjectExport.cpp"
#endif

namespace snex::cli
{
InvocationResult perform(const StringArray& args)
{
	auto tokens = args;
	tokens.trim();
	tokens.removeEmptyStrings();
	// Keep repeated -D and -M arguments for duplicate and case-sensitive name checks.
	CommandLineRunner runner;
	auto code = runner.parse(tokens);
	if (code == 0)
		code = runner.perform();
	return runner.finish(code);
}
}
