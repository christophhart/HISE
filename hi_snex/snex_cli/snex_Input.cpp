#if SNEX_CLI_EMBEDDED
#include "snex_EmbeddedData.h"
#endif

namespace snex::cli
{
namespace input
{
static String sibling(const String& uri, const String& extension)
{
	const auto dot = uri.lastIndexOfChar('.');
	const auto separator = jmax(uri.lastIndexOfChar('/'), uri.lastIndexOfChar('\\'));
	return (dot > separator ? uri.substring(0, dot) : uri) + "." + extension;
}

static bool exists(const String& uri)
{
#if SNEX_CLI_EMBEDDED
	return EmbeddedData::find(uri) != nullptr;
#else
	return File(uri).existsAsFile();
#endif
}

static String instanceId(const String& uri)
{
#if SNEX_CLI_EMBEDDED
	if (const auto* item = EmbeddedData::find(uri))
		return String::fromUTF8(item->instanceId);
	throw UriError::fail("Unknown embedded input: " + uri);
#else
	return File(uri).getFileNameWithoutExtension();
#endif
}

static String resolveLaunchInput(const String& path, const String& javascriptUri)
{
#if SNEX_CLI_EMBEDDED
	return path;
#else
	return File(javascriptUri).getSiblingFile(path).getFullPathName();
#endif
}

static std::pair<bool, String> readFile(const File& file)
{
	if (auto stream = file.createInputStream())
		return { true, stream->readEntireStreamAsString() };
	return {};
}
}

String CommandLineRunner::getInputUri() const
{
#if SNEX_CLI_EMBEDDED
	return getOption(Options::InputFile);
#else
	return getFileFromOption(Options::InputFile).getFullPathName();
#endif
}

std::pair<bool, String> CommandLineRunner::getUriContent(const String& uri) const
{
#if SNEX_CLI_EMBEDDED
	if (const auto* item = EmbeddedData::find(uri))
		return { true, String::fromUTF8(item->source) };

	for (const auto& item : EmbeddedData::getInputs())
	{
		auto source = String::fromUTF8(item.uri);
		if (item.xml != nullptr && uri == input::sibling(source, "xml"))
			return { true, String::fromUTF8(item.xml) };
		if (item.javascript != nullptr && uri == input::sibling(source, "js"))
			return { true, String::fromUTF8(item.javascript) };
	}
	return {};
#else
	return input::readFile(getFile(uri));
#endif
}

CommandLineRunner::JavascriptSource CommandLineRunner::getJavascriptSource() const
{
	if (launchSource.uri.isNotEmpty())
		return launchSource;
	if (hasOption(Options::RuntimeJavascript))
	{
		const auto file = getFileFromOption(Options::RuntimeJavascript);
		return { file.getFullPathName(), file.getParentDirectory(), input::readFile(file) };
	}

	const auto uri = input::sibling(getInputUri(), "js");
#if SNEX_CLI_EMBEDDED
	auto root = getFile("");
#else
	auto root = File(uri).getParentDirectory();
#endif
	return { uri, root, getUriContent(uri) };
}
}
