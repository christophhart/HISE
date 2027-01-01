#if !SNEX_CLI_EMBEDDED
namespace snex::cli
{
File projectSource(const ProjectContext& project, const String& id)
{
	if (!project.active() || !isDefinitionName(id) || id.endsWithIgnoreCase("_poly")) return {};
	for (auto extension : { ".snex", ".snexpanded", ".xml" })
	{
		const auto file = project.resolve(id + extension, ProjectContext::Resource::Network);
		if (file.existsAsFile()) return file;
	}
	return {};
}

namespace projectBuild
{
BuildSettings storedSettings(const var& metadata)
{
	BuildSettings settings;
	settings.channels = (int)metadata["numChannels"];
	settings.definitions = metadata["preprocessors"];
	StringArray passes;
	if (auto* list = metadata["optimizations"].getArray())
		for (const auto& pass : *list) passes.add(pass.toString());
	if (passes.isEmpty()) settings.optimizations = "O0";
	else if (passes == OptimizationIds::Helpers::getDefaultIds()) settings.optimizations = "O1";
	else if (passes != OptimizationIds::Helpers::getAllIds()) settings.optimizations = passes.joinIntoString(",");
	return settings;
}
}

BuildConfig inspectBuildConfig(const ProjectContext& project, const File& source)
{
	const auto id = source.getFileNameWithoutExtension();
	const auto& inventory = *project.inventory;
	const auto text = input::readFile(input::metadataFile(project, source)).second;
	BuildConfig config;
	BuildRequests requests;
	// Use the last published parents as evidence for inheritance. Inspection never builds a parent.
	const auto parents = inventory.dependents(id);
	if (parents.isEmpty()) config = BuildConfig::resolve(text, {}, {});
	for (const auto& parent : parents)
	{
		const auto& node = inventory.nodes.at(parent);
		const auto& metadata = node.dependencies(false).contains(id) ? node.metadata : node.polyMetadata;
		config = BuildConfig::resolve(text, {}, projectBuild::storedSettings(metadata));
		requests.request(id, config.settings);
	}
	if (!config.declaresPolyphonic) config.polyphonic = inventory.nodes.at(id).poly != File();
	return config;
}

StringArray rebuildReasons(const ProjectContext& project, const ProjectInventory::Node& node,
                           const File& source, const BuildConfig& config)
{
	StringArray reasons;
	if (node.thirdParty || node.error.isNotEmpty() || !source.existsAsFile()) return reasons;

	// Export hashes the linked input, before voice specialization. Resolve it once for both variants.
	String linkedHash;
#if HISE_INCLUDE_SNEX_PREPROCESSOR && HISE_INCLUDE_GRAPH_PREPROCESSOR
	if (project.sourceLibraries && source.hasFileExtension("snex;snexpanded"))
	{
		auto text = input::readFile(source).second;
		if (text.contains("#include"))
		{
			jit::GlobalScope scope;
			scope.setPreprocessorDefinitions(config.settings.definitions, false);
			UriLocation origin;
			origin.uri = source.getFullPathName();
			auto status = jit::SourceLibraries::prepareHandwritten(project.sourceLibraries, text, origin,
			                                                     scope.getPreprocessorDefinitions());
			if (status.wasOk())
				linkedHash = snob::Artifact::hashSource(text);
			else
				reasons.add("Library resolution failed: " + status.errorMessage);
		}
	}
#endif
	const auto key = config.settings.key();
	auto check = [&](const File& file, const var& metadata, const String& variant)
	{
		if (!file.existsAsFile())
		{
			reasons.add("Missing " + variant + " SNOB");
			return;
		}
		if (source.getLastModificationTime() > file.getLastModificationTime())
			reasons.add("Source newer than " + variant + " SNOB");
		else if (linkedHash.isNotEmpty() && linkedHash != metadata["hash"].toString())
			reasons.add("Changed linked source for " + variant + " SNOB");
		auto stored = projectBuild::storedSettings(metadata);
		if (!stored.definitions.isObject() || stored.key() != key)
			reasons.add("Changed " + variant + " build settings");
	};
	check(node.mono, node.metadata, "mono");
	if (config.polyphonic)
		check(node.poly, node.polyMetadata, "poly");
	else if (node.poly != File())
		reasons.add("Obsolete poly SNOB");
	return reasons;
}

/** Plan the complete closure before publishing anything. A second route can still expose a
    conflict, and publication refreshes the inventory, invalidating all its node references. */
struct CommandLineRunner::ProjectBuild
{
	explicit ProjectBuild(CommandLineRunner& runner) : root(runner), inventory(*runner.project->inventory) {}

	CommandLineRunner& root;
	ProjectInventory& inventory;
	BuildRequests requests;
	StringArray path;
	struct Job
	{
		String id;
		StringArray reasons;
		std::unique_ptr<CommandLineRunner> child;
	};
	std::vector<Job> jobs;

	StringArray sourceInputs(const CommandLineRunner& runner) const
	{
		auto text = runner.networkSource.isNotEmpty() ? runner.networkSource
		                                            : runner.getUriContent(runner.getInputUri()).second;
		if (!text.contains("project") && !text.contains("#graph") && !text.contains("#include")) return {};
		jit::GlobalScope scope;
		scope.setPreprocessorDefinitions(runner.preprocessors);
#if HISE_INCLUDE_GRAPH_PREPROCESSOR
		UriLocation origin;
		origin.uri = runner.getInputUri();
		auto status = jit::SourceLibraries::prepareHandwritten(runner.project->sourceLibraries, text, origin,
		                                                     scope.getPreprocessorDefinitions());

		if (!status.wasOk())
			throw status;
#endif
		if (!text.contains("project") && !text.contains("#graph")) return {};

		jit::Preprocessor source(text);
		source.setCurrentFileName(runner.getInputUri());
		jit::Preprocessor::PreparedSource prepared;
		if (auto r = source.prepareForSnob(scope.getPreprocessorDefinitions(), prepared); r.failed())
			throw UriError::fail(path.joinIntoString(" -> ") + ": " + r.getErrorMessage());
		return jit::Preprocessor(prepared.code).projectNodeIds();
	}

	void visit(const StringArray& ids, bool voices, const BuildSettings& parent)
	{
		for (const auto& id : ids)
		{
			if (path.contains(id))
				throw UriError::fail("Project dependency cycle: " + path.joinIntoString(" -> ") + " -> " + id);
			path.add(id);
			dependency(id, voices, parent);
			path.remove(path.size() - 1);
		}
	}

	void dependency(const String& id, bool voices, const BuildSettings& parent)
	{
		const auto found = inventory.nodes.find(id);
		ProjectInventory::Node missing;
		const auto& node = found == inventory.nodes.end() ? missing : found->second;
		if (node.error.isNotEmpty()) throw UriError::fail(node.error + ": " + path.joinIntoString(" -> "));
		const auto source = node.thirdParty ? File() : projectSource(*root.project, id);
		if (source == File())
		{
			if (found == inventory.nodes.end())
				throw UriError::fail("Missing project dependency: " + path.joinIntoString(" -> "));
			// An immutable binary supplies its own settings, not the consumer's defaults.
			const bool poly = voices && node.poly != File();
			const auto settings = projectBuild::storedSettings(poly ? node.polyMetadata : node.metadata);
			if (requests.request(id + (poly ? "_poly" : ""), settings))
				visit(node.dependencies(poly), poly, settings);
			return;
		}

		auto child = std::make_unique<CommandLineRunner>(root.getFile(""), root.project);
		if (child->parse({ "compile", "--input:" + source.getFullPathName() }) != 0)
			fail(*child, id);
		child->buildOverrides = root.buildOverrides;
		try
		{
			child->resolveBuildConfig(parent, id);
		}
		catch (const UriError& error)
		{
			throw UriError::fail(path.joinIntoString(" -> ") + ": " + error.errorMessage);
		}
		auto& config = child->buildConfig;
		if (!config.declaresPolyphonic && node.poly != File())
		{
			config.polyphonic = true;
			child->options[Options::Polyphonic] = {};
		}
		if (source.hasFileExtension("snex;snexpanded")) child->options[Options::WrapNodeClass] = {};
		auto reasons = rebuildReasons(*root.project, node, source, config);
		const bool rebuild = !reasons.isEmpty();
		const bool poly = voices && config.polyphonic;
		// A paired publication always produces both variants, even for a mono consumer.
		if (!requests.request(id + (!rebuild && poly ? "_poly" : ""), config.settings)) return;
		if (!config.declared) root.logMessage(id + ": no BuildConfig; inheriting parent settings");
		if (!rebuild)
		{
			visit(node.dependencies(poly), poly, config.settings);
			return;
		}

		child->prepareNetworkInput();
		const auto direct = sourceInputs(*child);
		visit(direct, false, config.settings);
		if (config.polyphonic)
		{
			requests.request(id + "_poly", config.settings);
			visit(direct, true, config.settings);
		}
		jobs.push_back({ id, reasons, std::move(child) });
	}

	void fail(const CommandLineRunner& child, const String& id)
	{
		for (const auto& issue : child.messages)
			if (issue.errorType == UriError::Error || issue.errorType == UriError::Warning)
				root.logUriError(issue.sourceType, issue);
		throw UriError::fail("Failed to build project." + id);
	}

	void run()
	{
		const auto file = root.getFileFromOption(Options::InputFile);
		auto id = file.getFileNameWithoutExtension();
		if (file.hasFileExtension("snob"))
		{
			MemoryBlock bytes;
			snob::Artifact::Metadata metadata;
			if (auto r = input::readArtifact(file, bytes); r.failed())
				throw UriError::fail(file.getFullPathName() + ": " + r.getErrorMessage());
			if (auto r = snob::Artifact::readMetadata(bytes, metadata); r.failed())
				throw UriError::fail(r.getErrorMessage());
			if (id.endsWithIgnoreCase("_poly")) id = id.dropLastCharacters(5);
			path.add(id);
			visit(metadata.projectDependencies, metadata.nodeProperties.isPolyphonic,
			      projectBuild::storedSettings(metadata.toJSON()));
		}
		else
		{
			path.add(id);
			const auto direct = sourceInputs(root);
			const bool poly = root.hasOption(Options::Polyphonic);
			visit(direct, poly, root.buildConfig.settings);
			if (poly && root.selectedMode.action == Action::Compile) visit(direct, false, root.buildConfig.settings);
		}

		for (const auto& job : jobs)
		{
			root.logMessage("Building project." + job.id + ": " + job.reasons.joinIntoString(", "));
			if (job.child->compile() != 0 || job.child->errorCode != 0) fail(*job.child, job.id);
			inventory.refresh();
			const auto found = inventory.nodes.find(job.id);
			if (found == inventory.nodes.end())
				throw UriError::fail("No reusable SNOB published for project." + job.id);
			if (found->second.error.isNotEmpty())
				throw UriError::fail("project." + job.id + ": " + found->second.error);
		}
	}
};

void CommandLineRunner::resolveProjectInputs()
{
	ProjectBuild(*this).run();
}
}
#endif
