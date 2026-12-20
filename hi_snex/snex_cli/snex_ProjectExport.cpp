namespace snex::cli
{
namespace project
{
using Files = std::map<String, String>;

// Traverse only the literal prefix and the matched subdirectories. Keep the public path separate
// from the absolute file used for I/O, including an explicit ./ or ../ in the pattern.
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

static StringArray inputs(const CommandLineRunner& runner, const String& input)
{
	StringArray result;
	for (const auto& token : StringArray::fromTokens(input, ",", ""))
	{
		if (token.isEmpty())
			throw UriError::fail("Empty export input");
		if (!token.containsChar('*'))
		{
			result.addIfNotAlreadyThere(token);
			continue;
		}
		auto path = token.replaceCharacter('\\', '/');
		const auto start = path.substring(0, path.indexOfChar('*')).lastIndexOfChar('/') + 1;
		const auto prefix = path.substring(0, start);
		StringArray matches;
		expand(runner.getFile(prefix), prefix, path.substring(start), matches);
		if (matches.isEmpty())
			throw UriError::fail("No inputs matched " + token);
		matches.sort(false);
		for (const auto& match : matches)
			result.addIfNotAlreadyThere(match);
	}
	if (result.isEmpty())
		throw UriError::fail("No export inputs");
	return result;
}

// Use byte arrays for source blobs: no raw string delimiter collisions, code-page dependence or
// MSVC's length limit on concatenated literals. Short strings remain readable in the registry.
static String blob(String& out, const String& id, const String& text)
{
	out << "static const unsigned char " << id << "[] = {\n";
	const auto* bytes = reinterpret_cast<const unsigned char*>(text.toRawUTF8());
	for (size_t i = 0; bytes[i] != 0; ++i)
	{
		out << (int)bytes[i] << ',';
		if (i % 28 == 27)
			out << '\n';
	}
	out << "0};\n";
	return "reinterpret_cast<const char*>(" + id + ")";
}

static String digest(const String& text)
{
	return SHA256(text.toRawUTF8(), text.getNumBytesAsUTF8()).toHexString();
}

static bool ownedName(const String& path)
{
	if (path == "Source/Main.cpp" || path == "Source/EmbeddedData.h" || path == "Source/snex_objects.cpp" ||
	    path == "build.bat" || path == "build.sh")
		return true;
	if (path.endsWith(".jucer"))
		return isDefinitionName(path.dropLastCharacters(6));
	return path.startsWith("Source/Object_") && path.endsWith(".h") &&
	       path.substring(14).dropLastCharacters(2).containsOnly("0123456789abcdef");
}

static void publish(const File& folder, Files& files)
{
	const String manifest = ".snex-export.json";
	const auto index = folder.getChildFile(manifest);
	const auto source = folder.getChildFile("Source");
	if ((index.exists() && index.isSymbolicLink()) || (source.exists() && source.isSymbolicLink()))
		throw UriError::fail("Refusing to publish through a linked Source directory or manifest");
	std::map<String, String> previous;
	if (index.exists())
	{
		auto data = JSON::parse(index);
		if (data["format"].toString() != "SnexRunner-1" || !data["files"].isArray())
			throw UriError::fail("Unrecognised export manifest: " + index.getFullPathName());
		for (const auto& entry : *data["files"].getArray())
		{
			const auto path = entry["path"].toString();
			if (!ownedName(path))
				throw UriError::fail("Invalid generated path in manifest: " + path);
			previous[path] = entry["hash"].toString();
		}
	}

	// Validate changed AND stale files before touching the previous export.
	for (const auto& item : previous)
	{
		const auto file = folder.getChildFile(item.first);
		if (file.exists() && (file.isSymbolicLink() || !file.existsAsFile() || SHA256(file).toHexString() != item.second))
			throw UriError::fail("Refusing to overwrite modified export file: " + item.first);
	}
	Array<var> entries;
	for (const auto& item : files)
	{
		const auto file = folder.getChildFile(item.first);
		if (!ownedName(item.first) || (file.exists() && (file.isSymbolicLink() || !previous.count(item.first))))
			throw UriError::fail("Export path collision: " + file.getFullPathName());
		DynamicObject::Ptr entry = new DynamicObject();
		entry->setProperty("path", item.first);
		entry->setProperty("hash", digest(item.second));
		entries.add(entry.get());
	}
	DynamicObject::Ptr record = new DynamicObject();
	record->setProperty("format", "SnexRunner-1");
	record->setProperty("files", entries);
	files[manifest] = JSON::toString(var(record.get()));
	if (auto r = folder.getChildFile("Source").createDirectory(); r.failed())
		throw UriError::fail(r.getErrorMessage());

	// Stage every write before replacing any target. The manifest commits last.
	std::unique_ptr<TemporaryFile> pendingManifest;
	std::vector<std::unique_ptr<TemporaryFile>> changes;
	for (const auto& item : files)
	{
		const auto target = folder.getChildFile(item.first);
		if (target.existsAsFile() && SHA256(target).toHexString() == digest(item.second))
			continue;
		auto temp = std::make_unique<TemporaryFile>(target);
		if (!temp->getFile().replaceWithData(item.second.toRawUTF8(), item.second.getNumBytesAsUTF8()))
			throw UriError::fail("Cannot stage " + item.first);
		if (item.first == manifest)
			pendingManifest = std::move(temp);
		else
			changes.push_back(std::move(temp));
	}
	for (auto& change : changes)
		if (!change->overwriteTargetFileWithTemporary())
			throw UriError::fail("Cannot publish " + change->getTargetFile().getFullPathName());
	for (const auto& item : previous)
		if (!files.count(item.first) && !folder.getChildFile(item.first).deleteFile())
			throw UriError::fail("Cannot remove stale file: " + item.first);
#if !JUCE_WINDOWS
	if (!folder.getChildFile("build.sh").setExecutePermission(true))
		throw UriError::fail("Cannot make build.sh executable");
#endif
	if (pendingManifest != nullptr && !pendingManifest->overwriteTargetFileWithTemporary())
		throw UriError::fail("Cannot update export manifest");
}
}

int CommandLineRunner::exportProject()
{
	project::Settings settings;
	settings.name = getOption(Options::ProjectName, "SnexRunner");
	settings.config = getOption(Options::BuildConfig, "Release");
	const StringArray devices { "CON", "PRN", "AUX", "NUL", "COM1", "COM2", "COM3", "COM4", "COM5", "COM6",
	                            "COM7", "COM8", "COM9", "LPT1", "LPT2", "LPT3", "LPT4", "LPT5", "LPT6", "LPT7", "LPT8", "LPT9" };
	if (!isDefinitionName(settings.name) || settings.name.length() > 96 || devices.contains(settings.name, true))
		throw UriError::fail("Invalid project name: " + settings.name);
	if (settings.config != "Release" && settings.config != "Debug")
		throw UriError::fail("--build-config must be Debug or Release");
	if (getOption(Options::OutputFile).isEmpty())
		throw UriError::fail("Expected an export directory");
	settings.load(getOption(Options::HisePath));
	const auto folder = getFileFromOption(Options::OutputFile);
	const auto uris = project::inputs(*this, getOption(Options::InputFile));
	StringArray wrappedUris;
	if (hasOption(Options::WrappedInputs))
	{
		if (hasOption(Options::WrapNodeClass))
			throw UriError::fail("Use either --wrap-node or --wrap-node:patterns, not both");
		wrappedUris = project::inputs(*this, getOption(Options::WrappedInputs));
		for (const auto& uri : wrappedUris)
			if (!uris.contains(uri))
				throw UriError::fail("Wrapped URI is not an export input: " + uri);
	}
	const auto definitions = JSON::toString(preprocessors, true);
	String registry = "#pragma once\nnamespace snex::cli\n{\n"
	                  "const std::vector<EmbeddedData::Input>& EmbeddedData::getInputs()\n{\n";
	String entries;
	Array<var> inputs;
	std::vector<std::unique_ptr<MetadataProviderBase>> providers;
	ReferenceCountedArray<SnexSession> sessions;
	for (const auto& uri : uris)
	{
		options[Options::InputFile] = uri;
		const auto file = getFile(uri);
		if (!file.hasFileExtension("snex;h"))
			throw UriError::fail("Expected .snex or .h input: " + uri);
		const auto source = input::readFile(file);
		if (!source.first || source.second.trim().isEmpty())
			throw UriError::fail("Missing or empty SNEX input: " + uri);
		const auto xml = input::readFile(file.withFileExtension("xml"));
		if (file.withFileExtension("xml").exists() && (!xml.first || !XmlDocument::parse(xml.second)))
			throw UriError::fail("Invalid parameter XML for " + uri);
		const auto js = getJavascriptSource();
		if (!js.content.first && (hasOption(Options::RuntimeJavascript) || File(js.uri).exists()))
			throw UriError::fail("Missing Javascript metadata: " + js.uri);
		launchSource = js;
		auto metadata = createMetadataProvider();
		launchSource = {};
		if (auto r = metadata->getLastCompileResult(); r.failed())
			throw UriError::fail(uri + ": " + r.getErrorMessage());
		if (errorCode != 0)
			return errorCode;

		auto cd = makeCreateData(file.getFullPathName());
		if (wrappedUris.contains(uri))
			cd.context = SnexCallableObjectBase::CreateData::Context::WrappedTemplateNode;
		cd.url.second.uri = uri;
		auto provider = std::make_unique<SnexSession::RawStringProvider>(source.second, uri, Identifier(cd.getInstanceId()));
		SnexSession::Ptr session = new SnexSession(cd, std::move(provider));
		if (getOption(Options::Optimizations) == "O0")
			session->getGlobalScope().clearOptimizations();
		CommandLineSession compiler(*this, cd.url.second, session.get());
		if (!compiler.compile(*metadata) || errorCode != 0)
			throw UriError::fail("Export compilation failed: " + uri);
		if (session->isSnexExclusive())
			throw UriError::fail(uri + ": Remove #pragma snexclusive before C++ export");
		const bool wrapped = cd.context == SnexCallableObjectBase::CreateData::Context::WrappedTemplateNode;
		if (!wrapped)
		{
			// Use the compiler's callback table rather than guessing from source text.
			if (auto r = session->initialiseScriptnodeFunctions(); r.failed())
				throw UriError::fail(uri + ": " + r.getErrorMessage());
		}
		if (!session->getCompiledNodeProperties().initialised &&
		    (wrapped || !session->forEachFunction([](const auto&) { return true; })))
			throw UriError::fail(uri + ": No callable entry points. Use --wrap-node for template nodes.");
		const auto suffix = String(sessions.size());
		const auto src = project::blob(registry, "source" + suffix, source.second);
		const auto params = xml.first ? project::blob(registry, "xml" + suffix, xml.second) : String("nullptr");
		const auto script = js.content.first ? project::blob(registry, "js" + suffix, js.content.second) : String("nullptr");
		entries << "\t\t{ " << JSON::toString(var(uri), true) << ", " << JSON::toString(var(cd.getInstanceId()), true)
		        << ", " << src << ", " << params << ", " << script << ", " << JSON::toString(var(definitions), true)
		        << ", " << JSON::toString(var(getOption(Options::Optimizations)), true) << ", "
		        << (wrapped ? "true" : "false") << ", " << cd.numChannels << " },\n";
		sessions.add(session.get());
		providers.push_back(std::move(metadata));
		inputs.add(uri);
	}
	registry << "\tstatic const std::vector<Input> inputs {\n" << entries << "\t};\n\treturn inputs;\n}\n}\n";
	auto code = cppgen::SnexSessionExporter().createCppCode(sessions);
	if (code.result.failed())
		throw UriError::fail(code.result.getErrorMessage());
	project::Files files;
	files[settings.name + ".jucer"] = settings.makeProject();
	files["Source/Main.cpp"] = project::mainSource;
	files["Source/EmbeddedData.h"] = registry;
	files["Source/" + code.includeFile.first] = code.includeFile.second;
	for (const auto& item : code.generatedFiles)
		files["Source/" + item.filePathUri] = item.content;
	files[settings.scriptName] = settings.script();
	project::publish(folder, files);
	const auto script = folder.getChildFile(settings.scriptName);
	output->setProperty("inputs", inputs);
	output->setProperty("project", folder.getChildFile(settings.name + ".jucer").getFullPathName());
	output->setProperty("buildScript", script.getFullPathName());
	output->setProperty("buildConfig", settings.config);
	logMessage("Exported " + String(inputs.size()) + " inputs to " + folder.getFullPathName());
	if (!hasOption(Options::Build))
		return 0;

	ChildProcess child;
#if JUCE_WINDOWS
	const auto path = script.getFullPathName();
	if (path.containsAnyOf("%\r\n"))
		throw UriError::fail("Cannot invoke cmd.exe with this export path");
	const auto command = "cmd.exe /d /v:off /s /c \"\"" + path + "\"\"";
#else
	const StringArray command { "/bin/sh", script.getFullPathName() };
#endif
	if (!child.start(command))
		throw UriError::fail("Cannot start " + script.getFullPathName());
	const auto diagnostics = child.readAllProcessOutput();
	child.waitForProcessToFinish(-1);
	const auto status = (int)child.getExitCode();
	output->setProperty("buildOutput", diagnostics);
	output->setProperty("buildExitCode", status);
	if (!hasOption(Options::Agent))
		consoleOutput << diagnostics;
	if (status != 0)
		logError("Native build failed (exit " + String(status) + "). Generated sources retained.");
	return status;
}
}
