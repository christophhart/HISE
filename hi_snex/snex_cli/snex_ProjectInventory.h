#pragma once

namespace snex::cli
{
/** One logical entry per project ID, including broken entries. No loaded programs or DSP objects. */
struct ProjectInventory
{
	struct Node
	{
		juce::String id, error;
		juce::File mono, poly;
		juce::var metadata, polyMetadata;
		bool thirdParty = false;
		juce::File select(bool voices) const;
	};

	explicit ProjectInventory(const juce::File& projectRoot, bool clear);
	void refresh();
	juce::Result save();
	juce::var statistics() const;
	std::map<juce::String, Node> nodes;
	int hits = 0, misses = 0;

private:
	juce::File root, cache;
	juce::var records;
	bool discarded = false;
};
}
