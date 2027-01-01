/*  ===========================================================================
*   This file is part of HISE. Copyright 2026 Christoph Hart
*   HISE is free software: you can redistribute it and/or modify it under the
*   terms of the GNU General Public License as published by the Free Software
*   Foundation, either version 3 of the License, or (at your option) any later version.
*   HISE is distributed without any warranty, including the implied warranty of
*   merchantability or fitness for a particular purpose. See https://www.gnu.org/licenses/.
*   Commercial licences for using HISE in a closed source project are available
*   on request at https://www.hartinstruments.net/hise/.
*   HISE is based on JUCE, which must also be licensed for commercial applications.
*   ===========================================================================
*/
namespace snex
{
namespace jit
{
SourceLibraries::Provider::Provider(const File& projectRoot, std::function<void(const File&)> callback) :
	root(projectRoot), onDependency(std::move(callback))
{
}

SourceLibraries::Provider::Provider(const String& key, Files sources) :
	snapshot(new SourceLibraries(key, std::move(sources)))
{
}

SourceLibraries::Ptr SourceLibraries::Provider::getOrCreate()
{
	if (snapshot == nullptr && root != File())
	{
		snapshot = new SourceLibraries(root);
		snapshot->onDependency = std::move(onDependency);
	}

	return snapshot;
}

void SourceLibraries::recordDependency(const Target& target) const
{
	if (!onDependency || target.path.isEmpty()) return;
	const auto absolute = resolvePath(target.path);
	if (absolute.isNotEmpty()) onDependency(File(absolute));
}

StringArray SourceLibraries::getPublicIds() const
{
	StringArray ids;

	for (const auto& family : families)
		if (!family.first.containsChar('/') && family.second.error.isEmpty())
			ids.add(family.first);

	return ids;
}

struct SourceLibraries::Helpers
{
	static Document readDocument(const Target& target, const String* text,
		const ExternalPreprocessorDefinition::List& definitions, bool namespacesOnly);

	// Each expanded quoted include ends in an extra newline. Its own lines precede the
	// original directive line, which becomes blank. Angle includes are linked as a prefix.
	static void mapIncludes(SourceLines& lines, const String& uri, const String& text,
	                        const std::map<int, SourceLines>& children, int offset = 0, int line = 1)
	{
		auto child = children.begin();
		auto p = text.getCharPointer();
		int start = 0;
		for (int i = 0;; ++i)
		{
			auto c = p.getAndAdvance();
			if (c != 0 && c != '\n') continue;
			if (child != children.end() && child->first <= i)
			{
				lines.insert(lines.end(), child->second.begin(), child->second.end());
				++child;
			}
			auto& location = lines.emplace_back();
			location.uri = uri;
			location.line = line++;
			location.charIndex = offset + start;
			if (c == 0) break;
			start = i + 1;
		}
	}

	static String replaceIncludes(const String& text, const std::map<int, String>& replacements)
	{
		String result;
		int start = 0;

		for (const auto& item : replacements)
		{
			result << text.substring(start, item.first) << item.second;
			start = text.indexOfAnyOf("\r\n", item.first);

			if (start < 0)
				return result;
		}

		return result << text.substring(start);
	}

	static String directory(const String& path)
	{
		return path.substring(0, path.lastIndexOfChar('/') + 1);
	}

	static bool isId(const String& id)
	{
		if (id.isEmpty() || CharacterFunctions::isDigit(id[0]))
			return false;

		for (auto c : id)
			if (c != '_' && !CharacterFunctions::isLetterOrDigit(c))
				return false;

		return true;
	}

	// Compare decimal strings without truncating large components or treating 01 and 1 as distinct.
	static String version(const String& text)
	{
		auto parts = StringArray::fromTokens(text, ".", "");

		if (parts.size() != 3 || text.endsWithChar('.'))
			return {};

		for (auto& part : parts)
		{
			if (part.isEmpty() || !part.containsOnly("0123456789"))
				return {};

			part = part.trimCharactersAtStart("0");

			if (part.isEmpty())
				part = "0";
		}

		return parts.joinIntoString(".");
	}

	static bool newer(const String& a, const String& b)
	{
		auto lhs = StringArray::fromTokens(a, ".", "");
		auto rhs = StringArray::fromTokens(b, ".", "");

		for (int i = 0; i < 3; ++i)
		{
			if (lhs[i].length() != rhs[i].length())
				return lhs[i].length() > rhs[i].length();

			if (lhs[i] != rhs[i])
				return lhs[i] > rhs[i];
		}

		return false;
	}

	static String normalize(const String& base, const String& path)
	{
		if (path.isEmpty() || path.startsWithChar('/') || path.containsAnyOf(":\\") || path.endsWithChar('/'))
			return {};

		StringArray parts;

		for (const auto& part : StringArray::fromTokens(base + path, "/", ""))
		{
			if (part == "..")
			{
				if (parts.isEmpty())
					return {};

				parts.remove(parts.size() - 1);
			}
			else if (part != "." && part.isNotEmpty())
				parts.add(part);
		}

		return parts.joinIntoString("/");
	}

	static void scan(SourceLibraries& view, const File& dir, const String& prefix)
	{
		for (const auto& file : dir.findChildFiles(File::findFilesAndDirectories, false))
		{
			const auto path = prefix + file.getFileName();

			if (file.isSymbolicLink())
				view.issues.add("Skipped symbolic link: " + path);
			else if (file.isDirectory())
				scan(view, file, path + "/");
			else if (file.hasFileExtension("snex;snexlib"))
			{
				MemoryBlock data;

				if (file.loadFileAsData(data))
					view.files[path] = data.isEmpty() ? String() : String::createStringFromData(data.getData(),
						(int)data.getSize());
				else
					view.rejected[path] = "Cannot read source: " + path;
			}
		}
	}
};

StringArray SourceLibraries::getImportIds(const String& from) const
{
	auto ids = getPublicIds();
	const auto dir = Helpers::directory(from);
	if (dir.isEmpty()) return ids;
	for (const auto& family : families)
		if (Helpers::directory(family.first) == dir && family.second.error.isEmpty())
			ids.addIfNotAlreadyThere(family.first.substring(dir.length()));
	return ids;
}

StringArray SourceLibraries::getVersions(const String& from, const String& id) const
{
	StringArray versions;
	Dependencies deps;
	auto target = select(deps, from, id);
	if (target.error.isEmpty())
		for (const auto& release : families.at(target.family).releases)
			if (release.first.isNotEmpty()) versions.add(release.first);
	return versions;
}

SourceLibraries::SourceLibraries(const File& root) : project(root.getFullPathName())
{
	if (root == File())
		return;

	auto dir = root;

	for (auto component : { "DspNetworks", "Libraries" })
	{
		dir = dir.getChildFile(component);

		if (dir.isSymbolicLink())
		{
			issues.add("Skipped symbolic link: " + dir.getFullPathName());
			return;
		}
	}

	if (dir.isDirectory())
		Helpers::scan(*this, dir, {});

	index();
}

SourceLibraries::SourceLibraries(const String& key, Files sources) : project(key), files(std::move(sources))
{
	index();
}

void SourceLibraries::index()
{
	StringArray paths;
	std::map<String, String> spellings;

	auto checkCase = [&](const String& name)
	{
		const auto& first = spellings.emplace(name.toLowerCase(), name).first->second;

		if (first != name)
			rejected[first] = rejected[name] = "Case collision: " + first + " and " + name;
	};

	for (const auto& item : rejected)
		if (item.first.endsWithIgnoreCase(".snexlib"))
			paths.add(item.first);

	for (const auto& item : files)
	{
		const auto& path = item.first;

		if (Helpers::normalize({}, path) != path || path.isEmpty())
		{
			rejected[path] = "Invalid source path: " + path;
			continue;
		}

		paths.add(path);
		checkCase(path);

		for (int i = path.indexOfChar('/'); i >= 0; i = path.indexOfChar(i + 1, '/'))
			checkCase(path.substring(0, i));
	}

	for (const auto& item : rejected)
		issues.addIfNotAlreadyThere(item.second);

	std::map<String, String> familyCase;

	for (const auto& path : paths)
	{
		for (int i = path.indexOfChar('/'); i >= 0; i = path.indexOfChar(i + 1, '/'))
		{
			auto bad = rejected.find(path.substring(0, i));

			if (bad != rejected.end())
				rejected[path] = bad->second;
		}

		if (!path.endsWithIgnoreCase(".snexlib"))
			continue;

		const auto dir = Helpers::directory(path);
		const auto stem = path.substring(dir.length()).dropLastCharacters(8);
		const auto id = stem.upToFirstOccurrenceOf(".", false, false);
		const auto pin = Helpers::version(stem.fromFirstOccurrenceOf(".", false, false));
		const auto key = dir == id + "/" ? id : dir + id;
		auto& family = families[key];
		const auto& first = familyCase.emplace(key.toLowerCase(), key).first->second;

		if (first != key)
			families[first].error = family.error = "Case collision: " + first + " and " + key;
		else if (rejected.count(path))
			family.error = rejected.at(path);
		else if (!Helpers::isId(id) || !path.endsWith(".snexlib") || (stem != id && pin.isEmpty()))
			family.error = "Invalid library filename: " + path + "; expected id[.1.2.3].snexlib";
		else if (family.releases.count(pin))
			family.error = "Duplicate release: " + family.releases.at(pin) + " and " + path;
		else if (!family.releases.empty() && family.latest.isEmpty() != pin.isEmpty())
			family.error = "Mixed releases: " + family.releases.begin()->second + " and " + path;
		else
		{
			family.releases.emplace(pin, path);

			if (family.latest.isEmpty() || Helpers::newer(pin, family.latest))
				family.latest = pin;
		}

		if (family.error.isNotEmpty())
			issues.addIfNotAlreadyThere(family.error);
	}
}

SourceLibraries::Target SourceLibraries::resolve(const Dependencies::Edge& edge) const
{
	const auto dir = Helpers::directory(edge.from);
	const auto& id = edge.name;
	auto fail = [&](String error) { return Target { {}, id, {}, error }; };

	if (edge.from.isNotEmpty() && (!files.count(edge.from) || rejected.count(edge.from)))
		return fail("Unknown library document: " + edge.from);

	if (edge.quoted)
	{
		const auto path = Helpers::normalize(dir, id);

		if (edge.from.isEmpty() || path.isEmpty())
			return fail("Invalid relative include: " + id);

		if (rejected.count(path))
			return fail(rejected.at(path));

		if (!files.count(path))
			return fail("Missing include: " + path);

		return { path, {}, {}, {} };
	}

	if (!Helpers::isId(id))
		return fail("Invalid library ID: " + id);

	const auto pin = Helpers::version(edge.pin);

	if (edge.pin.isNotEmpty() && pin.isEmpty())
		return fail("Expected an exact version, e.g. " + id + ":1.5.0");

	auto it = families.find(dir + id);

	if (it == families.end())
		it = families.find(id);

	if (it == families.end())
		return fail("Unknown library: " + id);

	const auto& family = it->second;

	if (family.error.isNotEmpty())
		return { {}, id, {}, family.error, it->first };

	const auto& version = pin.isEmpty() ? family.latest : pin;
	auto release = family.releases.find(version);

	if (release == family.releases.end())
		return fail("Missing release: " + id + ":" + version);

	return { release->second, id, version, {}, it->first };
}

SourceLibraries::Target SourceLibraries::select(Dependencies& deps, const String& from, const String& id,
                                                const String& pin) const
{
	deps.edges.push_back({ from, id, pin, false, {} });
	auto& edge = deps.edges.back();
	return edge.target = resolve(edge);
}

SourceLibraries::Target SourceLibraries::include(Dependencies& deps, const String& from, const String& path) const
{
	deps.edges.push_back({ from, path, {}, true, {} });
	auto& edge = deps.edges.back();
	return edge.target = resolve(edge);
}

const String* SourceLibraries::read(const Target& target) const
{
	auto it = files.find(target.path);
	return target.path.isEmpty() || it == files.end() || rejected.count(target.path) ? nullptr : &it->second;
}

String SourceLibraries::relativePath(const String& path) const
{
	auto local = path.startsWithIgnoreCase("file:") ? URL(path).getLocalFile().getFullPathName() : path;
	if (File::isAbsolutePath(local))
	{
		if (!File::isAbsolutePath(project)) return {};
		const auto folder = File(project).getChildFile("DspNetworks/Libraries");
		if (!File(local).isAChildOf(folder)) return {};
		local = File(local).getRelativePathFrom(folder);
	}
	local = local.replaceCharacter('\\', '/');
	return files.count(local) && !rejected.count(local) ? local : String();
}

String SourceLibraries::resolvePath(const String& path) const
{
	const auto relative = relativePath(path);
	if (relative.isEmpty() || !File::isAbsolutePath(project)) return relative;
	return File(project).getChildFile("DspNetworks/Libraries").getChildFile(relative).getFullPathName();
}

SourceLibraries::Provider::Ptr SourceLibraries::withDocument(const String& path, const String& code) const
{
	const auto relative = relativePath(path);
	if (relative.isEmpty() || files.at(relative) == code) return nullptr;
	Provider::Ptr overlay = new Provider(File());
	auto& view = overlay->snapshot;
	view = new SourceLibraries(File());
	view->project = project;
	view->files = files;
	view->files[relative] = code;
	view->rejected = rejected;
	view->issues = issues;
	view->families = families;
	return overlay;
}

StringArray SourceLibraries::getOwners(const String& path) const
{
	StringArray owners;
	const auto wanted = relativePath(path);
	if (!wanted.endsWithIgnoreCase(".snex")) return owners;

	// Only private-file opens need the reverse lookup. Follow quoted includes, never imports.
	std::map<String, StringArray> parents;
	for (const auto& file : files)
	{
		if (rejected.count(file.first) || !file.second.contains("#include")) continue;
		Preprocessor pp(file.second);
		pp.setCurrentFileName(file.first);
		pp.compileLibrarySuites = true;
		pp.libraryInclude = [&](int, const String& name, bool quoted)
		{
			if (quoted)
			{
				Dependencies deps;
				auto child = include(deps, file.first, name);
				if (child.error.isEmpty()) parents[child.path].addIfNotAlreadyThere(file.first);
			}
			return true;
		};
		auto definitions = GlobalScope::getDefaultDefinitions();
		pp.processWithResult(definitions, true);
	}

	StringArray pending { wanted };
	for (int i = 0; i < pending.size(); ++i)
	{
		for (const auto& parent : parents[pending[i]])
		{
			if (parent.endsWith(".snexlib")) owners.addIfNotAlreadyThere(resolvePath(parent));
			else pending.addIfNotAlreadyThere(parent);
		}
	}
	return owners;
}

SourceLibraries::Target SourceLibraries::libraryRoot(const String& uri) const
{
	Target root;
	const auto path = (uri.startsWithIgnoreCase("file:") ? URL(uri).getLocalFile().getFullPathName() : uri)
		.replaceCharacter('\\', '/');
	root.path = path.fromLastOccurrenceOf("/", false, false);
	root.id = root.path.upToFirstOccurrenceOf(".", false, false);

	if (files.count(path))
		root.path = path;
	else if (File::isAbsolutePath(project) && File::isAbsolutePath(path))
	{
		const auto folder = File(project).getChildFile("DspNetworks/Libraries");
		if (File(path).isAChildOf(folder))
			root.path = File(path).getRelativePathFrom(folder).replaceCharacter('\\', '/');
		else
			return root;
	}

	for (const auto& family : families)
		for (const auto& release : family.second.releases)
			if (release.second == root.path)
			{
				root.family = family.first;
				root.version = release.first;
				return root;
			}

	return root;
}

bool SourceLibraries::hasFamily(const String& from, const String& id) const
{
	return families.count(id) || families.count(Helpers::directory(from) + id);
}

SourceLibraries::Document SourceLibraries::readBlocks(const Target& target,
                                                     const ExternalPreprocessorDefinition::List& definitions) const
{
	return Helpers::readDocument(target, read(target), definitions, false);
}

SourceLibraries::Document SourceLibraries::Helpers::readDocument(const Target& target, const String* text,
	const ExternalPreprocessorDefinition::List& definitions, bool namespacesOnly)
{
	Document doc;
	auto fail = [&](int offset, const String& message)
	{
		auto error = hise::UriError::fail(message);
		error.uri = target.path;
		error.charIndex = offset;
		doc.errors.add(error);
	};

	if (!text || target.id.isEmpty())
	{
		fail(0, target.error.isNotEmpty() ? target.error : "Expected a selected library entry");
		return doc;
	}

	try
	{
		Preprocessor pp(*text);
		pp.setCurrentFileName(target.path);
		int depth = 0;
		Document::NativeBlock* current = nullptr;
		pp.librarySource = [&](int offset, const String& code)
		{
			ParserHelpers::TokenIterator token(code);
			auto index = [&](String::CharPointerType p)
			{
				return offset + (int)CharacterFunctions::lengthUpTo(code.getCharPointer(), p);
			};

			while (!token.isEOF())
			{
				if (depth == 0 && token.currentType == JitTokens::namespace_)
				{
					const int start = index(token.location.location);
					token.skip();
					auto name = token.parseIdentifier().toString();
					current = &doc.namespaces.emplace_back();
					current->name = name;
					current->range = { start, start };
					token.match(JitTokens::openBrace);
					++depth;
					continue;
				}

				if (token.currentType == JitTokens::openBrace)
					++depth;
				else if (token.currentType == JitTokens::closeBrace && --depth == 0 && current)
				{
					current->range.setEnd(index(token.p));
					current = nullptr;
				}

				token.skip();
			}
		};
		pp.libraryInclude = [&](int at, const String& name, bool quoted)
		{
			if (!quoted)
				doc.dependencies.emplace(at, name);
			else if (current)
				current->includes.emplace(at, name);
			else
				doc.includes.add(name);

			return true;
		};
		pp.addDefinitionsFromScope(definitions);
		pp.process();

		if (current)
			fail(current->range.getStart(), "Unclosed namespace " + current->name);

		if (namespacesOnly)
			return doc;

		// Imported namespaces can themselves contain test-only methods. Never reactivate
		// those methods when the consumer happens to be another library under test.
		if (!doc.namespaces.empty()) doc.productionSource = pp.sourceWithoutTests();

		for (const auto& block : pp.blocksFound)
		{
			if (!block.library)
			{
				if (!block.parameters)
					fail(block.header, "Unexpected #graph in a source library");

				continue;
			}

			const auto id = block.name.isEmpty() ? target.id : block.name;
			auto inserted = doc.blocks.try_emplace(id);

			if (!inserted.second)
			{
				fail(block.header, "Duplicate #lib block: " + id);
				continue;
			}

			auto& input = inserted.first->second;
			input.source = block.source;
			input.graphId = id;
			input.version = target.version;
			input.originalIndices = block.originalIndices;
			input.origin.uri = target.path;
			input.origin.charIndex = block.header;
			const int at = block.name.isEmpty() ? block.header : text->indexOf(block.header + 4, id);
			input.blockDeclaration = Range<int>::withStartAndLength(at, block.name.isEmpty() ? 4 : id.length());
		}

		if (!doc.blocks.count(target.id))
			fail(0, "Missing #lib entry: " + target.id);
	}
	catch (hise::UriError& e)
	{
		doc.errors.add(e);
	}
	catch (ParserHelpers::Error& e)
	{
		fail((int)CharacterFunctions::lengthUpTo(e.location.program, e.location.location), e.errorMessage);
	}

	if (!doc.errors.isEmpty())
		doc.blocks.clear();

	return doc;
}

void SourceLibraries::locate(hise::UriLocation& location) const
{
	auto it = files.find(location.uri);

	if (it != files.end())
	{
		const auto prefix = it->second.substring(0, location.charIndex);
		location.line = prefix.length() - prefix.removeCharacters("\n").length() + 1;
		location.col = prefix.length() - prefix.lastIndexOfChar('\n');
	}
}

struct SourceLibraries::Traversal
{
	using Graph = Composition::Graph;
	using Key = Composition::Key;

	String sourceUri(const String& path, File folder = {}) const
	{
		if (folder == File() && File::isAbsolutePath(sources.project))
			folder = File(sources.project).getChildFile("DspNetworks/Libraries");
		return folder == File() ? path : folder.getChildFile(path).getFullPathName();
	}

	// Keep include state local to the selected release, not to the whole project snapshot.
	struct Implementation
	{
		String include(const String& from, const String& relative, SourceLines* lines = nullptr)
		{
			String path, text;
			if (standaloneFolder == File())
			{
				auto target = owner.sources.include(owner.result.dependencies, from, relative);
				if (target.error.isNotEmpty())
					throw hise::UriError::fail(target.error);
				path = target.path;
				owner.sources.recordDependency(target);
				text = *owner.sources.read(target);
			}
			else
			{
				// An explicit standalone file has no project snapshot. Only follow active
				// implementation includes under its own folder, without discovering libraries.
				path = Helpers::normalize(Helpers::directory(from), relative);
				if (!path.endsWithIgnoreCase(".snex"))
					throw hise::UriError::fail("Invalid relative include: " + relative);

				auto file = standaloneFolder;
				for (const auto& part : StringArray::fromTokens(path, "/", ""))
				{
					file = file.getChildFile(part);
					if (file.isSymbolicLink())
						throw hise::UriError::fail("Skipped symbolic link: " + path);
				}

				FileInputStream stream(file);
				if (!stream.openedOk())
					throw hise::UriError::fail("Missing include: " + path);
				text = stream.readEntireStreamAsString();
			}

			if (active.contains(path))
				throw hise::UriError::fail("Include cycle: " + active.joinIntoString(" -> ") + " -> " + path);

			if (!loaded.addIfNotAlreadyThere(path))
				return {};

			active.add(path);
			Preprocessor pp(text);
			pp.setCurrentFileName(path);
			pp.addDefinitionsFromScope(owner.definitions);
			std::map<int, String> replacements;
			std::map<int, SourceLines> children;
			pp.libraryInclude = [&](int at, const String& name, bool quoted)
			{
				if (quoted)
					replacements[at] = include(path, name, lines ? &children[at] : nullptr);
				else if (owner.sources.hasFamily(active[0], name))
				{
					dependencies.addIfNotAlreadyThere(name);
					replacements[at] = {};
				}
				else
					return false;

				return true;
			};
			pp.process();

			for (const auto& block : pp.blocksFound)
			{
				if (!block.parameters)
					throw hise::UriError::fail("Expected a private SNEX implementation in " + path);

				if (block.name.isEmpty())
				{
					const auto id = path.fromLastOccurrenceOf("/", false, false).upToFirstOccurrenceOf(".", false, false);
					replacements[block.header] = "#parameters <" + id + ">";
				}
			}

			active.remove(active.size() - 1);
			if (lines)
				Helpers::mapIncludes(*lines, owner.sourceUri(path, standaloneFolder), text, children);
			return Helpers::replaceIncludes(pp.sourceWithoutTests(), replacements) + "\n";
		}

		void load(const Target& target, Document& document)
		{
			active.add(target.path);
			String code;

			SourceLines lines;
			for (const auto& name : document.includes)
				code << include(target.path, name, &lines);

			lines.emplace_back(); // Final newline added by include().

			document.implementationDependencies = dependencies;

			Diagnostics::Source source;
			source.baseLocation.uri = target.path;
			source.code = code;
			source.sourceLines = lines;
			Preprocessor pp(code);
			pp.setCurrentFileName(target.path);
			pp.setIncludableLibraryNamespaces(Types::SnexObjectDatabase::getAvailableLibraryList());
			pp.addDefinitionsFromScope(owner.definitions);
			String processed;
			auto report = Diagnostics::prepare(source, pp, processed);

			for (const auto& error : report->errors)
				if (error.errorType == hise::UriError::Error)
					document.errors.add(error);

			if (!document.errors.isEmpty() || !report->rootScope)
				return;

			// Use a stable factory key across layout changes, without publishing a project processor.
			const auto identity = target.family + ":" + target.version;
			const auto prefix = "HiseLib_" + String::toHexString(identity.hashCode64()) + "_";

			if (!owner.prefixes.addIfNotAlreadyThere(prefix))
				throw hise::UriError::fail("Duplicate library implementation key for " + identity);
			std::map<String, String> types;

			for (auto child : *report->rootScope)
				if (child->category == Identifier("struct"))
				{
					const auto name = child->id.toString();
					types[name] = prefix + name;
					auto location = child->getTokenLocation();
					UriLocationBuilder::mapSourceLine(location, lines);
					owner.declarations.emplace(types[name], location);
				}

			auto linked = pp.linkLibraryTypes(types, false);

			for (auto& item : report->embeddedNodes)
			{
				const auto id = types.at(item.first);
				item.second.factoryPath = "project." + id;
				document.nodes.emplace(item);
				owner.result.nodes.emplace(id, item.second);
				owner.result.implementations.emplace(id, linked);
				owner.result.implementationLines.emplace(id, lines);
				owner.owners.emplace(id, target.path);
			}

			for (auto& block : document.blocks)
				block.second.available = &document.nodes;
		}

		Traversal& owner;
		StringArray active, loaded, dependencies;
		File standaloneFolder;
	};

	// Keep native sources separate from wrapped implementations until we know which
	// releases share a compilation. Each graph factory has its own compiler input.
	struct NativeSources
	{
		std::map<String, String> providers;
		StringArray sources, names;
		SourceLines lines;

		void add(const String& name, const String& path, const String& code, const SourceLines& origins)
		{
			auto entry = providers.emplace(name, path);

			if (entry.second)
			{
				names.add(name);
				sources.add(code);
				lines.insert(lines.end(), origins.begin(), origins.end());
			}
			else if (entry.first->second != path)
				throw hise::UriError::fail("Conflicting namespace " + name + ": " + entry.first->second + " and " + path);
		}
	};

	struct NativeUnit
	{
		StringArray dependencies, builtins;
		struct Block
		{
			String name, code;
			SourceLines lines;
		};
		std::vector<Block> blocks;
	};

	void collect(const String& path, NativeSources& output, StringArray& visited) const
	{
		if (!visited.addIfNotAlreadyThere(path) || !units.count(path))
			return;

		const auto& unit = units.at(path);

		for (const auto& dependency : unit.dependencies)
			collect(dependency, output, visited);

		for (const auto& builtin : unit.builtins)
			if (output.sources.addIfNotAlreadyThere("#include <" + builtin + ">"))
				output.lines.emplace_back();

		for (const auto& block : unit.blocks)
			output.add(block.name, path, block.code, block.lines);
	}

	void linkNative(const Target& target, const Document& document, Graph::Bindings& bound)
	{
		const auto& path = target.path;
		auto& unit = units[path];
		Implementation implementation { *this };
		implementation.active.add(path);
		const auto& text = document.productionSource;
		StringArray found;

		for (const auto& block : document.namespaces)
		{
			if (!bound.nativeExports.count(block.name))
				continue;

			if (!found.addIfNotAlreadyThere(block.name))
				throw hise::UriError::fail("Duplicate namespace block " + block.name);

			const int start = block.range.getStart();
			std::map<int, String> replacements;

			std::map<int, SourceLines> children;
			for (const auto& include : block.includes)
			{
				const int at = include.first - start;
				replacements[at] = implementation.include(path, include.second, &children[at]);
			}

			for (const auto& dependency : document.dependencies)
				if (block.range.contains(dependency.first))
					replacements[dependency.first - start] = {};

			auto code = text.substring(start, block.range.getEnd());
			auto& linked = unit.blocks.emplace_back();
			linked.name = block.name;
			linked.code = Helpers::replaceIncludes(code, replacements);
			const int line = 1 + text.substring(0, start).retainCharacters("\n").length();
			Helpers::mapIncludes(linked.lines, sourceUri(path), code, children, start, line);
		}

		for (const auto& item : bound.nativeExports)
		{
			if (!found.contains(item.first))
			{
				auto error = hise::UriError::fail("Missing namespace block " + item.first);
				error.fillLocation(bound.definition.locationAt(item.second));
				throw error;
			}
		}

		const auto builtins = Types::SnexObjectDatabase::getAvailableLibraryList();
		auto dependencies = document.implementationDependencies;
		dependencies.addArray(implementation.dependencies);

		for (const auto& item : document.dependencies)
			dependencies.addIfNotAlreadyThere(item.second);

		for (const auto& id : dependencies)
		{
			if (builtins.contains(Identifier(id)))
			{
				if (sources.hasFamily(path, id))
					throw hise::UriError::fail("Library conflicts with builtin include: " + id);

				unit.builtins.addIfNotAlreadyThere(id);
				continue;
			}

			Graph::Import request { id, {}, false, bound.definition.origin, {} };

			for (const auto& item : document.dependencies)
				if (item.second == id)
					request.location.charIndex = item.first;

			auto entry = getResolver(target, {})(request, bound.errors);

			if (!entry.target)
				return;

			unit.dependencies.addIfNotAlreadyThere(entry.target->location.uri);
		}
	}

	Document& loadDocument(const Target& target)
	{
		auto inserted = documents.try_emplace(target.path);
		auto& document = inserted.first->second;
		if (!inserted.second) return document;

		// Register the entry before any parse error can interrupt the include chain.
		sources.recordDependency(target);
		document = sources.readBlocks(target, definitions);
		if (!document.errors.isEmpty() || document.includes.isEmpty()) return document;

		Implementation implementation { *this };
		try
		{
			implementation.load(target, document);
		}
		catch (hise::UriError& e)
		{
			e.uri = implementation.active[implementation.active.size() - 1];
			document.errors.add(e);
		}
		catch (ParserHelpers::Error& e)
		{
			auto error = hise::UriError::fail(e.errorMessage);
			error.uri = implementation.active[implementation.active.size() - 1];
			document.errors.add(error);
		}
		return document;
	}

	Graph::Resolver getResolver(const Target& from, const String& graphId)
	{
		return [this, from, graphId](const Graph::Import& request, Array<hise::UriError>& errors) -> Graph::Interface
		{
			auto fail = [&](const String& message) -> Graph::Interface
			{
				auto error = hise::UriError::fail("sn_graph error: " + message);
				error.fillLocation(request.location);
				errors.add(error);
				return {};
			};

			if (request.relative && from.version.isEmpty())
				return fail("Relative import requires a versioned library");

			const auto& block = request.name;
			Target target = from;
			// Angle includes use the sibling search path, never a same-file DSL helper.
			const bool sameFile = graphId.isNotEmpty() && from.path.isNotEmpty()
			                   && documents.at(from.path).blocks.count(block);

			// An entry importing its own family can select another release. A helper's bare
			// import of the entry still refers to its own file, even in an older release.
			const bool familyImport = block == from.id && (graphId == block || request.pin.isNotEmpty());

			if (request.relative || !sameFile || familyImport)
			{
				target = sources.select(result.dependencies, from.path, request.relative ? from.id : block, request.pin);

				if (target.error.isNotEmpty())
					return fail(target.error);
			}
			else if (request.pin.isNotEmpty() && request.pin != from.version)
				return fail("Missing same-file release: " + block + ":" + request.pin);

			auto& document = loadDocument(target);

			auto propagate = [&](const Array<hise::UriError>& issues) -> Graph::Interface
			{
				auto location = request.location;
				sources.locate(location);

				for (auto error : issues)
				{
					if (error.uri == target.path)
						sources.locate(error);

					error.callstack.emplace_back(block, location);
					errors.add(error);
				}

				return {};
			};

			if (!document.errors.isEmpty())
				return propagate(document.errors);

			if (!document.blocks.count(block))
				return fail("Missing #lib block " + block + " in " + target.path);

			const Key key { target.path, block };
			result.imports.push_back({ request, key });
			auto cycle = std::find(active.begin(), active.end(), key);

			if (cycle != active.end())
			{
				String chain;

				for (; cycle != active.end(); ++cycle)
					chain << cycle->first << "#" << cycle->second << " -> ";

				return fail("Library import cycle: " + chain + target.path + "#" + block);
			}

			auto entry = result.blocks.try_emplace(key);
			auto& bound = entry.first->second;

			if (entry.second)
			{
				active.push_back(key);
				bound = visit(target, document.blocks.at(block));

				if (bound.publicInterface && block != target.id && !bound.nativeExports.empty())
				{
					auto error = hise::UriError::fail("Export native namespaces from the library entry block");
					error.fillLocation(bound.definition.locationAt(bound.nativeExports.begin()->second));
					bound.errors.add(error);
					bound.publicInterface = nullptr;
				}

				if (bound.publicInterface && block == target.id)
				{
					try
					{
						linkNative(target, document, bound);
					}
					catch (hise::UriError& e)
					{
						if (e.uri.isEmpty())
							e.uri = target.path;
						bound.errors.add(e);
					}
					catch (ParserHelpers::Error& e)
					{
						auto error = hise::UriError::fail(e.errorMessage);
						error.uri = target.path;
						bound.errors.add(error);
					}

					if (!bound.errors.isEmpty())
						bound.publicInterface = nullptr;
				}

				active.pop_back();
			}

			if (!bound.publicInterface)
			{
				// Report the full cause once, not once per path through a diamond.
				if (!entry.second)
					return fail("Invalid library block: " + target.path + "#" + block);

				return propagate(bound.errors);
			}

			const bool friends = request.pin.isNotEmpty() && from.family == target.family
			                  && graphId == block && from.version != target.version;
			return { bound.publicInterface, friends ? &bound.locals : nullptr };
		};
	}

	Graph::Bindings visit(const Target& from, const Graph::Input& input)
	{
		auto bound = Graph::bindImports(input, getResolver(from, input.graphId), catalogue, from.path.isNotEmpty());

		// The binder initially knows only the import site. All aliases share this symbol.
		for (const auto& use : bound.uses)
		{
			if (!use.target || use.target->wrappedId.isEmpty())
				continue;

			auto it = declarations.find(use.target->wrappedId);
			if (it != declarations.end())
			{
				use.target->location = it->second;
				use.target->implementationOwner = sourceUri(owners.at(use.target->wrappedId));
				use.target->declaration = Range<int>::withStartAndLength(it->second.charIndex, use.target->name.length());
			}
		}
		return bound;
	}

	void prefixImplementations()
	{
		for (auto& item : result.implementations)
		{
			NativeSources native;
			StringArray visited;
			try
			{
				collect(owners.at(item.first), native, visited);
				if (!native.sources.isEmpty())
				{
					item.second = native.sources.joinIntoString("\n") + "\n" + item.second;
					auto& lines = result.implementationLines.at(item.first);
					lines.insert(lines.begin(), native.lines.begin(), native.lines.end());
				}
			}
			catch (hise::UriError& e)
			{
				result.consumer.errors.add(e);
			}
		}
	}

	static Graph::Output expand(Graph::Input input, const scriptnode::metadata::Catalogue& catalogue,
	                            Composition& binding, bool analyse)
	{
		if (!binding.nodes.empty())
		{
			if (input.available)
				binding.nodes.insert(input.available->begin(), input.available->end());
			input.available = &binding.nodes;
		}

		auto output = Graph::expand(input, catalogue, std::move(binding.consumer), std::move(binding.blocks), analyse);
		for (const auto& id : output.model.instantiated)
		{
			if (!binding.implementations.count(id))
				continue;

			output.model.wrappedSources.emplace(id, std::move(binding.implementations.at(id)));
			output.model.wrappedSourceLines.emplace(id, std::move(binding.implementationLines.at(id)));
		}
		return output;
	}

	const SourceLibraries& sources;
	const scriptnode::metadata::Catalogue& catalogue;
	const ExternalPreprocessorDefinition::List& definitions;
	Composition result;
	std::map<String, Document> documents;
	std::vector<Key> active;
	StringArray prefixes;
	std::map<String, NativeUnit> units;
	std::map<String, String> owners;
	std::map<String, hise::UriLocation> declarations;
};

scriptnode::dsl::Compiler::Output SourceLibraries::compileLibraryTests(const Provider::Ptr& provider,
	const scriptnode::dsl::Compiler::Input& input, const Document& document,
	const scriptnode::metadata::Catalogue& catalogue, const Preprocessor& preprocessor)
{
	using Graph = scriptnode::dsl::Compiler;
	auto sources = provider ? provider->getOrCreate() : Ptr();
	if (!sources) sources = new SourceLibraries(File());
	const auto root = sources->libraryRoot(input.origin.uri);
	const auto definitions = preprocessor.getScopeDefinitions();
	Traversal traversal { *sources, catalogue, definitions };
	traversal.documents.emplace(root.path, document);
	traversal.active.emplace_back(root.path, input.graphId);
	auto binding = traversal.visit(root, input);

	// The CLI supplies the active DSL blocks, not readBlocks()'s native inventory.
	// Scan the production portion only, so a suite cannot satisfy a native export.
	if (binding.errors.isEmpty())
	{
		auto source = root;
		source.path = input.origin.uri;
		const auto text = preprocessor.getOriginalCode();
		auto native = Helpers::readDocument(source, &text, definitions, true);
		binding.errors.addArray(native.errors);
		for (const auto& item : binding.nativeExports)
		{
			const auto& blocks = document.namespaces.empty() ? native.namespaces : document.namespaces;
			const auto count = std::count_if(blocks.begin(), blocks.end(),
				[&](const auto& block) { return block.name == item.first; });
			if (count != 1)
			{
				auto error = hise::UriError::fail((count ? "Duplicate namespace block " : "Missing namespace block ")
				                                  + item.first);
				error.fillLocation(binding.definition.locationAt(item.second));
				binding.errors.add(error);
			}
		}
	}
	traversal.result.consumer = std::move(binding);
	traversal.prefixImplementations();
	return Traversal::expand(input, catalogue, traversal.result, false);
}

SourceLibraries::Composition SourceLibraries::bindAuthor(const scriptnode::dsl::Compiler::Input& input,
	const scriptnode::metadata::Catalogue& catalogue, const ExternalPreprocessorDefinition::List& definitions) const
{
	Traversal traversal { *this, catalogue, definitions };
	const auto root = libraryRoot(input.origin.uri);
	auto& document = traversal.loadDocument(root);
	auto author = input;
	author.version = root.version;
	if (author.graphId.isEmpty()) author.graphId = root.id;
	if (auto it = document.blocks.find(author.graphId); it != document.blocks.end())
		author.blockDeclaration = it->second.blockDeclaration;
	if (input.available) document.nodes.insert(input.available->begin(), input.available->end());
	author.available = &document.nodes;
	traversal.active.emplace_back(root.path, author.graphId);
	traversal.result.consumer = traversal.visit(root, author);
	for (const auto& node : document.nodes)
	{
		const auto id = node.second.factoryPath.fromLastOccurrenceOf(".", false, false);
		if (auto it = traversal.declarations.find(id); it != traversal.declarations.end())
			traversal.result.consumer.scope.wrappedImports.emplace(node.first, it->second);
	}
	return std::move(traversal.result);
}

SourceLibraries::Composition SourceLibraries::bind(const scriptnode::dsl::Compiler::Input& input,
                                                  const scriptnode::metadata::Catalogue& catalogue,
                                                  const ExternalPreprocessorDefinition::List& definitions) const
{
	Traversal traversal { *this, catalogue, definitions };
	traversal.result.consumer = traversal.visit({}, input);
	traversal.prefixImplementations();
	return std::move(traversal.result);
}

scriptnode::dsl::Compiler::Output SourceLibraries::processGraph(const Provider::Ptr& provider,
	const scriptnode::dsl::Compiler::Input& input, const scriptnode::metadata::Catalogue& catalogue,
	bool analyse, const Preprocessor* preprocessor)
{
	using Graph = scriptnode::dsl::Compiler;
	auto local = [&]() { return analyse ? Graph::analyse(input, catalogue) : Graph::compile(input, catalogue); };

	if (!provider || !input.source.contains("import"))
		return local();

	auto snapshot = provider->getOrCreate();

	if (!snapshot)
		return local();

	auto binding = preprocessor ? snapshot->bind(input, catalogue, preprocessor->getScopeDefinitions())
	                            : snapshot->bind(input, catalogue);

	if (binding.dependencies.edges.empty())
		return local();

	auto result = Traversal::expand(input, catalogue, binding, analyse);

	for (auto* issues : { &result.errors, &result.warnings })
	{
		for (auto& issue : *issues)
		{
			snapshot->locate(issue);

			for (auto& frame : issue.callstack)
				snapshot->locate(frame.second);
		}
	}

	return result;
}

hise::UriError SourceLibraries::prepareHandwritten(const Provider::Ptr& provider, String& code,
	const hise::UriLocation& origin, const ExternalPreprocessorDefinition::List& definitions,
	StringArray* linkedNamespaces, bool compileLibrarySuites, SourceLines* lines,
	scriptnode::dsl::Compiler::LibrarySymbol::Scope* interfaces)
{
	using Graph = scriptnode::dsl::Compiler;
	using Error = hise::UriError;

	const bool library = compileLibrarySuites || origin.uri.endsWithIgnoreCase(".snexlib");
	if ((!library && !provider) || !code.contains("#include"))
		return Error::ok();

	auto snapshot = provider ? provider->getOrCreate() : Ptr();
	const bool noProject = !snapshot;
	if (noProject && !library)
		return Error::ok();
	if (noProject)
		snapshot = new SourceLibraries(File());

	auto root = library ? snapshot->libraryRoot(origin.uri) : Target();
	scriptnode::metadata::Catalogue catalogue;
	Traversal traversal { *snapshot, catalogue, definitions };
	Traversal::Implementation implementation { traversal };
	if (library)
	{
		implementation.active.add(root.path);
		if (root.family.isNotEmpty())
			traversal.active.emplace_back(root.path, root.id);
		else
		{
			if (File::isAbsolutePath(origin.uri) && (noProject || provider->root != File()))
			{
				const File file(origin.uri);
				if (noProject || !file.isAChildOf(provider->root.getChildFile("DspNetworks/Libraries")))
					implementation.standaloneFolder = file.getParentDirectory();
			}
			root.path.clear(); // Project angles still resolve from the project root.
		}
	}

	const auto builtins = Types::SnexObjectDatabase::getAvailableLibraryList();
	std::map<int, String> replacements;
	std::map<String, int> requested;
	std::map<int, SourceLines> children;
	Preprocessor pp(code);
	pp.setCurrentFileName(origin.uri);
	pp.compileLibrarySuites = compileLibrarySuites;
	pp.addDefinitionsFromScope(definitions);
	pp.libraryInclude = [&](int at, const String& id, bool quoted)
	{
		if (quoted)
		{
			if (!library)
				return false;

			try
			{
				replacements[at] = implementation.include(implementation.active[0], id, lines ? &children[at] : nullptr);
			}
			catch (Error& e)
			{
				if (e.uri.isEmpty())
				{
					e.fillLocation(origin);
					e.charIndex = at;
				}
				throw;
			}
			for (const auto& dependency : implementation.dependencies)
				requested.emplace(dependency, at);
			return true;
		}

		if (!snapshot->hasFamily(root.path, id))
			return false;

		requested.emplace(id, at);
		const int end = code.indexOfAnyOf("\r\n", at);
		replacements.emplace(at, String::repeatedString(" ", (end < 0 ? code.length() : end) - at));
		return true;
	};

	try
	{
		pp.process();

		if (lines && (!requested.empty() || !children.empty()))
			Helpers::mapIncludes(*lines, origin.uri, code, children);

		if (requested.empty())
		{
			if (!replacements.empty())
				code = Helpers::replaceIncludes(code, replacements);
			return Error::ok();
		}

		if (auto status = scriptnode::metadata::Catalogue::createBuiltin(catalogue); status.failed())
			return Error::fail(status.getErrorMessage());

		auto resolve = traversal.getResolver(root, {});
		Traversal::NativeSources native;
		StringArray sources, visited;
		SourceLines wrappedLines;
		std::map<String, String> types;

		auto expose = [&](auto& self, const String& name, const Graph::LibrarySymbol& symbol) -> void
		{
			if (symbol.isNamespace)
			{
				for (const auto& member : symbol.members)
					self(self, name + "::" + member.first, *member.second);
			}
			else if (symbol.wrappedId.isNotEmpty())
			{
				types.emplace(name, symbol.wrappedId);
				traversal.collect(traversal.owners.at(symbol.wrappedId), native, visited);
				if (sources.addIfNotAlreadyThere(traversal.result.implementations.at(symbol.wrappedId)) && lines)
				{
					const auto& origins = traversal.result.implementationLines.at(symbol.wrappedId);
					wrappedLines.insert(wrappedLines.end(), origins.begin(), origins.end());
				}
			}
		};

		for (const auto& item : requested)
		{
			if (builtins.contains(Identifier(item.first)))
			{
				auto error = Error::fail("Library conflicts with builtin include: " + item.first);
				error.fillLocation(origin);
				error.charIndex = item.second;
				return error;
			}

			Graph::Import request { item.first, {}, false, origin, {} };
			request.location.charIndex = item.second;
			Array<Error> errors;
			auto entry = resolve(request, errors);

			if (!entry.target)
				return errors.getFirst();

			traversal.collect(entry.target->location.uri, native, visited);
			if (interfaces) interfaces->emplace(item.first, entry.target);
			expose(expose, item.first, *entry.target);
		}

		Preprocessor consumer(Helpers::replaceIncludes(code, replacements));
		consumer.compileLibrarySuites = compileLibrarySuites;
		if (linkedNamespaces != nullptr)
			*linkedNamespaces = native.names;

		native.sources.addArray(sources);
		auto linked = consumer.linkLibraryTypes(types, true);
		auto prefix = native.sources.isEmpty() ? String() : native.sources.joinIntoString("\n") + "\n";
		if (lines)
		{
			native.lines.insert(native.lines.end(), wrappedLines.begin(), wrappedLines.end());
			lines->insert(lines->begin(), native.lines.begin(), native.lines.end());
		}
		code = prefix + linked;
	}
	catch (hise::UriError& e)
	{
		if (e.uri.isEmpty())
			e.fillLocation(origin);
		return e;
	}
	catch (ParserHelpers::Error& e)
	{
		auto error = Error::fail(e.errorMessage);
		error.fillLocation(origin);
		error.charIndex = (int)CharacterFunctions::lengthUpTo(e.location.program, e.location.location);
		return error;
	}

	return Error::ok();
}

bool SourceLibraries::isStale(const Dependencies& deps, const SourceLibraries& replacement) const
{
	if (project != replacement.project)
		return true;

	for (const auto& edge : deps.edges)
	{
		const auto next = replacement.resolve(edge);

		if (next.path != edge.target.path || next.error != edge.target.error)
			return true;

		if (const auto* before = read(edge.target))
		{
			const auto* after = replacement.read(next);

			if (after == nullptr || *before != *after)
				return true;
		}
	}

	return false;
}
}
}
