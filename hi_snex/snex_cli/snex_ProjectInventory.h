#pragma once

namespace snex::cli
{
/** One logical entry per project ID, including broken entries. No loaded programs or DSP objects. */
struct ProjectInventory : public juce::ReferenceCountedObject
{
	using Ptr = juce::ReferenceCountedObjectPtr<ProjectInventory>;

	struct Node
	{
		juce::String id, error;
		juce::File mono, poly;
		juce::Array<juce::File> conflicts;
		juce::var metadata, polyMetadata;
		bool thirdParty = false;
		juce::File select(bool voices) const;
		juce::StringArray dependencies(bool voices) const;
	};

	explicit ProjectInventory(const juce::File& projectRoot, bool clear);
	void refresh();
	juce::StringArray dependents(const juce::String& id) const;
	/** Postorder for one requested closure. Broken unrelated entries are never visited. */
	juce::StringArray resolve(const juce::String& rootId, const juce::StringArray& direct, bool voices) const;
	juce::Result save();
	juce::var statistics() const;
	std::map<juce::String, Node> nodes;
	int hits = 0, misses = 0;

private:
	std::map<juce::String, juce::StringArray> reverseEdges;
	juce::File root, cache;
	juce::var records;
	bool discarded = false;

	JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ProjectInventory)
};
}
