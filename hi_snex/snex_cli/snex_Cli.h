#pragma once

namespace snex::cli
{
/** Host-side layout. An empty root denotes standalone execution. */
struct ProjectContext
{
	enum class Resource { Network, Metadata, Audio, Render, Replay, Dump, Export };

	explicit ProjectContext(juce::File directory = {}) : root(directory) {}
	bool active() const { return root != juce::File(); }
	juce::File resolve(const juce::String& path, Resource type) const;
	bool isNetworkFile(const juce::File& file) const;
	juce::File root;
	std::shared_ptr<struct ProjectInventory> inventory;
};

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
InvocationResult perform(const juce::StringArray& args, const juce::File& workingDirectory);
}
