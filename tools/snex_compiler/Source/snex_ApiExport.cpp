#if HISE_INCLUDE_SNEX_API_DOCS
#include "../../../hi_snex/snex_docs/OpenAPI.h"

namespace snex::cli
{
struct ApiExport
{
	static int run(const juce::StringArray& tokens)
	{
		if (tokens.size() != 2 || tokens[1].isEmpty() || tokens[1].startsWith("--"))
		{
			std::fputs("Usage: snex_compiler --export-api <output.json>\n", stderr);
			return 1;
		}
		try
		{
			auto doc = docs::OpenAPI().createDocument(docs::Helpers::createApi(), "SNEX API (preview)", "0.1.0");
			auto json = juce::JSON::toString(doc) + "\n";
			auto file = juce::File::getCurrentWorkingDirectory().getChildFile(tokens[1]);
			if (!file.replaceWithData(json.toRawUTF8(), json.getNumBytesAsUTF8()))
				throw juce::Result::fail("Cannot write " + file.getFullPathName());
			return 0;
		}
		catch (const juce::Result& error)
		{
			std::fprintf(stderr, "API export failed: %s\n", error.getErrorMessage().toRawUTF8());
			return 1;
		}
	}
};
} // namespace snex::cli
#endif
