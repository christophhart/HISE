#pragma once

namespace snex::cli
{
/** Inheritable compiler inputs. Publication preferences belong to the node, not its children. */
struct BuildSettings
{
	int channels = 2;
	juce::String optimizations = "O2";
	juce::var definitions { new juce::DynamicObject() };

	juce::var toJSON() const;
	juce::String key() const;
	static juce::StringArray passes(const juce::String& level);
};

struct BuildConfig
{
	BuildSettings settings;
	bool polyphonic = false;
	bool declared = false;
	bool declaresPolyphonic = false;

	static juce::String javascript();
	static BuildConfig resolve(const juce::String& script, const juce::var& overrides,
	                           const BuildSettings& parent);
};

/** Owned by one dependency traversal. Compare effective inputs, not the route taken to the node. */
struct BuildRequests
{
	std::map<juce::String, juce::String> keys;
	bool request(const juce::String& variant, const BuildSettings& settings);
};
}
