namespace snex
{

UriLocationBuilder::UriLocationBuilder(const juce::String& code, const juce::String& preprocessedCode)
{
	codeDoc.setDisableUndo(true);
	codeDoc.replaceAllContent(code);

	if (code != preprocessedCode)
	{
		preprocessedDoc.setDisableUndo(true);
		preprocessedDoc.replaceAllContent(preprocessedCode);
		resolvePreprocessedCode = true;
	}
}

hise::UriLocation UriLocationBuilder::createLocation(int preprocessedCharIndex) const
{
	hise::UriLocation location;
	location.fillLocation(baseLocation);

	if (preprocessedCharIndex < 0)
		return location;

	const auto& source = resolvePreprocessedCode ? preprocessedDoc : codeDoc;
	juce::CodeDocument::Position position(source, preprocessedCharIndex);
	location.fillLocation(juce::CodeDocument::Position(codeDoc, position.getLineNumber(), position.getIndexInLine()));
	if (location.line > 0 && (size_t)location.line <= sourceLines.size())
	{
		const auto& start = sourceLines[(size_t)location.line - 1];
		if (start.uri.isNotEmpty())
		{
			location.uri = start.uri;
			location.line = start.line;
			location.charIndex = start.charIndex + location.col - 1;
		}
	}
	return location;
}

hise::UriLocation UriLocationBuilder::createLocationFromLineAndCol(int line, int col) const
{
	hise::UriLocation location;
	location.fillLocation(baseLocation);

	if (line < 1 || col < 1)
		return location;

	const auto& source = resolvePreprocessedCode ? preprocessedDoc : codeDoc;
	juce::CodeDocument::Position position(source, line - 1, col - 1);
	return createLocation(position.getPosition());
}

void UriLocationBuilder::fillCloseLocationForRoot(UriLocationTree& rootTree)
{
	const auto& source = resolvePreprocessedCode ? preprocessedDoc : codeDoc;

	auto l = createLocation(source.getNumCharacters());
	rootTree.closeLocation = l;
}

} // namespace snex
