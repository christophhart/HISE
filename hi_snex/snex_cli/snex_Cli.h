#pragma once

namespace snex::cli
{
/** Host-side layout. An empty root denotes standalone execution. */
struct ProjectContext : public juce::ReferenceCountedObject
{
	using Ptr = juce::ReferenceCountedObjectPtr<ProjectContext>;
	enum class Resource { Network, Metadata, Audio, Render, Replay, Dump, Export };

	explicit ProjectContext(juce::File directory = {}) : root(directory) {}
	bool active() const { return root != juce::File(); }
	juce::File resolve(const juce::String& path, Resource type) const;
	bool isNetworkFile(const juce::File& file) const;
	const juce::File root;
#if !SNEX_CLI_EMBEDDED
	ProjectInventory::Ptr inventory;
#endif
#if HISE_INCLUDE_SNEX_PREPROCESSOR && HISE_INCLUDE_GRAPH_PREPROCESSOR
	jit::SourceLibraries::Provider::Ptr sourceLibraries = active() ? new jit::SourceLibraries::Provider(root) : nullptr;
#endif

	JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ProjectContext)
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
