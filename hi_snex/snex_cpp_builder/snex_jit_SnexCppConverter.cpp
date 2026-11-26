namespace snex
{
namespace cppgen
{
SnexCppConverter::SnexCppConverter(const juce::String& source_) :
	source(source_)
{}

juce::String SnexCppConverter::createCode() const
{
	juce::String result;
	jit::ParserHelpers::TokenIterator tokens(source);
	auto cursor = source.getCharPointer();

	while (!tokens.isEOF())
	{
		auto start = tokens.location.location;
		auto end = tokens.p;

		// Copy the source between tokens verbatim, including comments and whitespace.
		result << juce::String(cursor, start);
		result << (tokens.currentType == JitTokens::bool_ ? juce::String("int") : juce::String(start, end));

		cursor = end;
		tokens.skip();
	}

	result << juce::String(cursor, tokens.p);
	return result;
}
}
}
