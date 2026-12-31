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
#if !SNEX_CLI_EMBEDDED
		if (path.startsWith("{PROJECT_FOLDER}"))
			path = runner.getFile(path).getFullPathName().replaceCharacter('\\', '/');
#endif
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
	if (path.startsWith("{PROJECT_FOLDER}"))
		return path;
	return File(javascriptUri).getSiblingFile(path).getFullPathName();
#endif
}

#if !SNEX_CLI_EMBEDDED
static File metadataFile(const ProjectContext& project, const File& source)
{
	auto sibling = source.withFileExtension("js");
	if (project.active() && !sibling.existsAsFile())
	{
		auto file = project.resolve(sibling.getFileName(), ProjectContext::Resource::Metadata);
		if (file.existsAsFile()) return file;
	}
	return sibling;
}
#endif

static Result readArtifact(const File& file, MemoryBlock& bytes)
{
	FileInputStream stream(file);
	if (!stream.openedOk()) return stream.getStatus();
	return snob::Artifact::readStream(stream, bytes);
}

static std::pair<bool, String> readFile(const File& file)
{
	if (auto stream = file.createInputStream())
		return { true, stream->readEntireStreamAsString() };
	return {};
}
}

void CommandLineRunner::prepareNetworkInput()
{
#if !SNEX_CLI_EMBEDDED && HISE_INCLUDE_GRAPH_PREPROCESSOR
	const auto file = getFileFromOption(Options::InputFile);
	if (file.hasFileExtension("xml"))
	{
		// Parse the network once. Keep its file URI for diagnostics and JS lookup, but use
		// the declared root ID for wrapping and #parameters, even when the file is renamed.
		XmlDocument document(file);
		auto xml = document.getDocumentElement();
		if (xml == nullptr)
			throw UriError::fail(file.getFullPathName() + ": Invalid XML: " + document.getLastParseError());
		if (!xml->hasTagName("Network") || xml->getNumChildElements() != 1)
			throw UriError::fail(file.getFullPathName() + ": Expected a Network XML document with one root node");
		if (hasOption(Options::Polyphonic))
			throw UriError::fail("Polyphonic network XML specialization is not supported");

		const auto tree = ValueTree::fromXml(*xml);
		using Builder = cppgen::ValueTreeBuilder;
		if (selectedMode.action != Action::Process || getOption(Options::Backend) == "snob")
			Builder::stripCableProbes(tree);
		Builder builder(tree.getChild(0), Builder::Format::JitCompiledInstance);
		auto generated = builder.createJitCode();
		if (generated.r.failed())
			throw UriError::fail(file.getFullPathName() + ": " + generated.r.getErrorMessage());
		if (hasOption(Options::ChannelCount) && getOption(Options::ChannelCount) != String(generated.channels))
			throw UriError::fail("Channel count conflicts with network CompileChannelAmount");

		options[Options::ChannelCount] = String(generated.channels);
		networkId = tree["ID"].toString();
		networkSource = generated.code;
		if (hasOption(Options::OutputFile) && getFileFromOption(Options::OutputFile) == file)
			throw UriError::fail("Cannot overwrite the network XML input");
	}
#endif
	if (hasOption(Options::DumpSource))
	{
		const auto dump = getFileFromOption(Options::DumpSource);
		if (networkSource.isEmpty() || !dump.hasFileExtension("snex"))
			throw UriError::fail("--dump-source requires network XML input and a .snex destination");
		if ((hasOption(Options::OutputFile) && dump == getFileFromOption(Options::OutputFile)) ||
		    !dump.replaceWithText(networkSource))
			throw UriError::fail("Cannot write generated source: " + dump.getFullPathName());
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

#if SNEX_CLI_EMBEDDED
	const auto uri = input::sibling(getInputUri(), "js");
	return { uri, getFile(""), getUriContent(uri) };
#else
	const auto file = input::metadataFile(*project, File(getInputUri()));
	return { file.getFullPathName(), file.getParentDirectory(), input::readFile(file) };
#endif
}
}
