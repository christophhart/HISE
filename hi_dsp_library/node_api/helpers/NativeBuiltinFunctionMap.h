#pragma once

#include <map>

namespace scriptnode
{

/** Fixed native callbacks outside the node libraries. Compiler metadata remains in hi_snex. */
struct NativeBuiltinFunctionMap
{
	const std::map<juce::String, void*>& getEntries() const { return entries; }

	void registerStandardFunctions();

private:
	std::map<juce::String, void*> entries;
};

} // namespace scriptnode
