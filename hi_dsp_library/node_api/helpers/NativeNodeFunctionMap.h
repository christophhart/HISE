#pragma once

#include <map>

namespace scriptnode
{

/** Fixed native callbacks for nodes. This type has no dependency on SNEX compiler metadata. */
struct NativeNodeFunctionMap
{
	enum Channel : int
	{
		Mono = 1,
		Stereo = 2,
		Dynamic = 4
	};

	const std::map<juce::String, void*>& getEntries() const { return entries; }

	void registerStandardNodes();

private:
	template <typename T, int Channels> void registerNode(const juce::String& factory, int voiceCount = 0);

	std::map<juce::String, void*> entries;
};

} // namespace scriptnode
