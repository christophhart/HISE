#pragma once

namespace snex::cli
{
/** One invocation owns its report. Only the executable writes to the console. */
struct InvocationResult
{
	int exitCode = 0;
	juce::var output;
	juce::String consoleOutput;
	juce::String errorOutput;
};

/** Arguments start with the command, not the executable name. */
InvocationResult perform(const juce::StringArray& args);
}
