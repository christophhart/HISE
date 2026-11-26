#pragma once

namespace snex
{
namespace cppgen
{
/** Converts SNEX source into C++ source without changing identifiers or comments. */
class SnexCppConverter
{
public:
	explicit SnexCppConverter(const juce::String& source);

	juce::String createCode() const;

private:
	juce::String source;
};
}
}
