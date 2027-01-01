#pragma once

namespace snex
{

/** Maps positions in preprocessed SNEX code back to the original source. */
struct UriLocationBuilder : public juce::ReferenceCountedObject
{
	using Ptr = juce::ReferenceCountedObjectPtr<UriLocationBuilder>;

	UriLocationBuilder(const juce::String& code, const juce::String& preprocessedCode);

	String getContent() const { return resolvePreprocessedCode ? preprocessedDoc.getAllContent() : codeDoc.getAllContent(); }

	hise::UriLocation createLocation(int preprocessedCharIndex) const;
	hise::UriLocation createLocationFromLineAndCol(int line, int col) const;

	/** Apply once to a location in the composed (not preprocessed) source. */
	static void mapSourceLine(hise::UriLocation& location, const std::vector<hise::UriLocation>& lines);

	void fillCloseLocationForRoot(UriLocationTree& rootTree);

	juce::CodeDocument codeDoc;
	juce::CodeDocument preprocessedDoc;
	bool resolvePreprocessedCode = false;
	std::vector<hise::UriLocation> sourceLines; // Before include expansion, indexed by composed line.
	hise::UriLocation baseLocation;
};

} // namespace snex
