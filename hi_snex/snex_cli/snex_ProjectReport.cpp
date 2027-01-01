namespace snex::cli
{
namespace projectReport
{
using namespace juce;

static bool matches(const ProjectInventory::Node& node, const File& networks, const String& pattern)
{
	if (pattern.isEmpty() || node.id.matchesWildcard(pattern, true)) return true;

	Array<File> files { node.mono, node.poly };
	files.addArray(node.conflicts);
	for (const auto& file : files)
	{
		if (file == File()) continue;
		auto path = file.getRelativePathFrom(networks).replaceCharacter('\\', '/');
		if (file.getFileName().matchesWildcard(pattern, true) || path.matchesWildcard(pattern, true)
		    || path.upToLastOccurrenceOf(".", false, false).matchesWildcard(pattern, true))
			return true;
	}

	return false;
}

static var fields(const var& metadata, std::initializer_list<const char*> names)
{
	if (!metadata.isObject()) return {};
	var result(new DynamicObject());
	for (auto name : names)
		result.getDynamicObject()->setProperty(name, metadata[name]);
	return result;
}

static var publicInterface(const var& metadata)
{
	return fields(metadata, { "parameterIds", "parameterUnits", "parameterEnums", "nodeProperties",
	                          "functions", "callbacks", "numChannels", "blockChannelMask", "frameChannelMask" });
}

static var hostRequirements(const var& metadata)
{
	return fields(metadata, { "callbacks", "includedLibraries", "runtimePreprocessors" });
}

static var compileSettings(const var& metadata)
{
	return fields(metadata, { "numChannels", "optimizations", "preprocessors", "languageVersion", "libraryVersion" });
}

static StringArray graphDiagnostics(const ProjectInventory& inventory, const ProjectInventory::Node& node)
{
	StringArray errors;
	for (bool voices : { false, true })
	{
		if (voices && node.poly == File()) continue;
		// Check each direct branch separately so one bad edge does not hide its siblings.
		for (const auto& id : node.dependencies(voices))
		{
			try
			{
				inventory.resolve(node.id, StringArray { id }, voices);
			}
			catch (const UriError& error)
			{
				errors.addIfNotAlreadyThere(error.errorMessage);
			}
		}
	}
	return errors;
}
}

int CommandLineRunner::inspectProject()
{
	if (!project->active() || !project->inventory)
	{
		auto cwd = getFile("");
		String error = "No HISE project (project_info.xml) in " + cwd.getFullPathName();
		while (cwd != cwd.getParentDirectory())
		{
			cwd = cwd.getParentDirectory();
			if (cwd.getChildFile("project_info.xml").existsAsFile())
			{
				error << ". Try --cwd:\"" << cwd.getFullPathName() << "\"";
				break;
			}
		}
		logError(error);
		return 1;
	}

	const auto& inventory = *project->inventory;
	const auto networks = project->root.getChildFile("DspNetworks");
	const auto pattern = getOption(Options::Filter).replaceCharacter('\\', '/');
	const bool verbose = hasOption(Options::Verbose);
	const bool status = verbose || hasOption(Options::Status);
	const bool dependencies = verbose || hasOption(Options::Dependencies);
	const bool settings = verbose || hasOption(Options::CompileSettings);
	const bool errorsOnly = hasOption(Options::Errors);
	const bool outdatedOnly = hasOption(Options::Outdated);
	const bool human = !hasOption(Options::Agent);

	String name = project->root.getFileName(), version;
	if (auto xml = XmlDocument::parse(project->root.getChildFile("project_info.xml")))
	{
		if (auto* field = xml->getChildByName("Name")) name = field->getStringAttribute("value", name);
		if (auto* field = xml->getChildByName("Version")) version = field->getStringAttribute("value");
	}
	var info(new DynamicObject());
	info.getDynamicObject()->setProperty("name", name);
	info.getDynamicObject()->setProperty("version", version);
	output->setProperty("project", info);
	if (human)
	{
		consoleOutput << name << " (version " << (version.isEmpty() ? "unknown" : version) << ")\n"
		              << project->root.getFullPathName() << "\n";
		if (status)
			consoleOutput << "Cache: " << inventory.hits << " hits, " << inventory.misses << " misses\n";
	}

#if HISE_INCLUDE_SNEX_PREPROCESSOR && HISE_INCLUDE_GRAPH_PREPROCESSOR
	if (verbose && project->sourceLibraries != nullptr)
	{
		if (auto libraries = project->sourceLibraries->getOrCreate())
		{
			const auto ids = libraries->getPublicIds();
			info.getDynamicObject()->setProperty("sourceLibraries", var(ids));
			info.getDynamicObject()->setProperty("sourceLibraryIssues", var(libraries->getIssues()));

			if (human)
			{
				consoleOutput << "Source libraries: " << ids.joinIntoString(", ") << "\n";

				for (const auto& issue : libraries->getIssues())
					consoleOutput << "  " << issue << "\n";
			}
		}
	}
#endif

	Array<var> nodes;
	for (const auto& entry : inventory.nodes)
	{
		const auto& node = entry.second;
		if (!projectReport::matches(node, networks, pattern)) continue;

		StringArray diagnostics, reasons, graphErrors;
		if (node.error.isNotEmpty()) diagnostics.add(node.error);
		if (dependencies || status || errorsOnly)
		{
			graphErrors = projectReport::graphDiagnostics(inventory, node);
			diagnostics.addArray(graphErrors);
		}

		File source;
		var effective;
		if (!node.thirdParty && (status || settings || outdatedOnly || errorsOnly))
		{
			try
			{
				source = projectSource(*project, node.id);
				if (source.existsAsFile())
				{
					const auto config = inspectBuildConfig(*project, source);
					if (status || outdatedOnly) reasons = rebuildReasons(*project, node, source, config);
					if (settings)
					{
						effective = config.settings.toJSON();
						effective.getDynamicObject()->setProperty("Polyphonic", config.polyphonic);
					}
				}
			}
			catch (const UriError& error)
			{
				diagnostics.addIfNotAlreadyThere(error.errorMessage);
			}
		}
		if ((errorsOnly && diagnostics.isEmpty()) || (outdatedOnly && reasons.isEmpty())) continue;

		var item(new DynamicObject());
		auto* result = item.getDynamicObject();
		const bool poly = node.poly != File();
		result->setProperty("id", node.id);
		result->setProperty("thirdParty", node.thirdParty);
		result->setProperty("polyphonic", poly);
		if (human)
		{
			const auto variants = node.mono == File() ? " poly only" : (poly ? " mono/poly" : " mono");
			consoleOutput << "project." << node.id << (node.thirdParty ? " [ThirdParty]" : " [Networks]")
			              << variants << (diagnostics.isEmpty() ? "" : " [error]") << "\n";
		}

		auto section = [&](const String& key, const var& value)
		{
			result->setProperty(key, value);
			if (human) consoleOutput << "  " << key << ": " << JSON::toString(value, true) << "\n";
		};

		if (verbose || hasOption(Options::PublicInterface))
		{
			section("publicInterface", projectReport::publicInterface(node.metadata));
			if (poly) section("polyPublicInterface", projectReport::publicInterface(node.polyMetadata));
		}
		if (dependencies)
		{
			auto direct = node.dependencies(false);
			for (const auto& id : node.dependencies(true)) direct.addIfNotAlreadyThere(id);
			StringArray missing;
			for (const auto& id : direct)
				if (!inventory.nodes.count(id)) missing.add(id);
			section("dependencies", var(direct));
			section("dependents", var(inventory.dependents(node.id)));
			section("missingDependencies", var(missing));
			section("dependencyErrors", var(graphErrors));
			section("hostRequirements", projectReport::hostRequirements(node.metadata));
			if (poly) section("polyHostRequirements", projectReport::hostRequirements(node.polyMetadata));
		}
		if (settings)
		{
			section("compileSettings", projectReport::compileSettings(node.metadata));
			if (poly) section("polyCompileSettings", projectReport::compileSettings(node.polyMetadata));
			if (effective.isObject()) section("effectiveSettings", effective);
		}
		if (status)
		{
			section("monoPath", node.mono.getFullPathName());
			if (poly) section("polyPath", node.poly.getFullPathName());
			if (!node.conflicts.isEmpty())
			{
				StringArray paths;
				for (const auto& file : node.conflicts) paths.add(file.getFullPathName());
				section("conflictingPaths", var(paths));
			}
			if (source.existsAsFile()) section("sourcePath", source.getFullPathName());
			section("compatible", node.error.isEmpty());
		}
		if (status || outdatedOnly)
		{
			section("outdated", !reasons.isEmpty());
			section("rebuildReasons", var(reasons));
		}
		if (status || !diagnostics.isEmpty()) section("diagnostics", var(diagnostics));
		nodes.add(item);
	}
	output->setProperty("nodes", nodes);
	return 0;
}
}
