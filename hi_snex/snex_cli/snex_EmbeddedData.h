#pragma once

namespace snex::cli
{
/** The generated runner supplies this table. URIs are exact export arguments, never disk paths.
    String data is UTF-8 with static lifetime. nullptr means an optional sibling was absent. */
struct EmbeddedData
{
	struct Input
	{
		const char* uri;
		const char* instanceId;
		const char* source;
		const char* javascript;
		const char* definitions;
		const char* optimizations;
		bool wrapped;
		int channels;
		const char* linkedNamespaces = "";
	};

	static const std::vector<Input>& getInputs();

	static const Input* find(const juce::String& uri)
	{
		for (const auto& input : getInputs())
			if (uri == juce::String::fromUTF8(input.uri))
				return &input;
		return nullptr;
	}
};
}
