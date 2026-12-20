#if SNEX_CLI_EMBEDDED
#include "snex_EmbeddedData.h"
#endif

namespace snex::cli
{
namespace input
{
#if SNEX_CLI_EMBEDDED
static bool matchesUri(const String& path, const String& pattern)
{
	const auto part = pattern.upToFirstOccurrenceOf("/", false, false);
	const auto rest = pattern.fromFirstOccurrenceOf("/", false, false);
	if (part == "**" && (rest.isEmpty() || matchesUri(path, rest)))
		return true;
	if (!path.containsChar('/'))
		return rest.isEmpty() && path.matchesWildcard(part, false);
	if (rest.isEmpty() || !path.upToFirstOccurrenceOf("/", false, false).matchesWildcard(part, false))
		return false;
	return matchesUri(path.fromFirstOccurrenceOf("/", false, false), part == "**" ? pattern : rest);
}
#else
// Preserve the literal URI prefix separately from the directory used for I/O.
static void expand(const File& directory, const String& prefix, const String& pattern, StringArray& matches)
{
	const auto part = pattern.upToFirstOccurrenceOf("/", false, false);
	const auto rest = pattern.fromFirstOccurrenceOf("/", false, false);
	const bool recursive = part == "**";
	if (recursive && rest.isNotEmpty())
		expand(directory, prefix, rest, matches);
	for (const auto& file : directory.findChildFiles(File::findFilesAndDirectories, false))
	{
		const auto name = file.getFileName();
		if (file.isDirectory() && !file.isSymbolicLink())
		{
			if (recursive || (rest.isNotEmpty() && name.matchesWildcard(part, false)))
				expand(file, prefix + name + "/", recursive ? pattern : rest, matches);
		}
		else if (rest.isEmpty() && file.existsAsFile() && name.matchesWildcard(part, false))
			matches.addIfNotAlreadyThere(prefix + name);
	}
}
#endif

static StringArray inputs(const CommandLineRunner& runner, const String& input)
{
	StringArray result;
	for (const auto& token : StringArray::fromTokens(input, ",", ""))
	{
		if (token.isEmpty())
			throw UriError::fail("Empty input");
		if (!token.containsChar('*'))
		{
			result.addIfNotAlreadyThere(token);
			continue;
		}
		auto path = token.replaceCharacter('\\', '/');
		StringArray matches;
#if SNEX_CLI_EMBEDDED
		ignoreUnused(runner);
		for (const auto& item : EmbeddedData::getInputs())
		{
			const auto uri = String::fromUTF8(item.uri);
			if (matchesUri(uri.replaceCharacter('\\', '/'), path))
				matches.add(uri);
		}
#else
		const auto start = path.substring(0, path.indexOfChar('*')).lastIndexOfChar('/') + 1;
		const auto prefix = path.substring(0, start);
		expand(runner.getFile(prefix), prefix, path.substring(start), matches);
#endif
		if (matches.isEmpty())
			throw UriError::fail("No inputs matched " + token);
		matches.sort(false);
		for (const auto& match : matches)
			result.addIfNotAlreadyThere(match);
	}
	if (result.isEmpty())
		throw UriError::fail("No inputs");
	return result;
}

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
