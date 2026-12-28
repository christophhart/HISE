// Included by Main.cpp. Only the executable under test interprets the Hizyfile and C++ inputs.
struct FixtureWorkspace
{
	File dir = File::getSpecialLocation(File::tempDirectory).getChildFile("Hizy tests " + Uuid().toString());

	~FixtureWorkspace() { dir.deleteRecursively(); }
};

static Result invoke(const File& config, const StringArray& options, bool success, String& log)
{
	StringArray args;
	args.add(File::getSpecialLocation(File::currentExecutableFile).getFullPathName());
	args.add(config.getFullPathName());
	args.addArray(options);
	ChildProcess child;
	if (!child.start(args))
		return Result::fail("Could not start Hizywizard");

	if (!child.waitForProcessToFinish(15000))
	{
		child.kill();
		return Result::fail("Hizywizard did not exit");
	}

	log = child.readAllProcessOutput().trim();
	const auto code = child.getExitCode();
	if (code != (success ? 0u : 1u))
		return Result::fail(config.getFileName() + " " + options.joinIntoString(" ")
		                    + " exited " + String((int)code) + ": " + log);
	return Result::ok();
}

static Result checkGeneration(const File& source, const File& dir, const var& fixture)
{
	FixtureWorkspace reversed;
	if (!source.copyDirectoryTo(reversed.dir))
		return Result::fail("Could not copy reversed project");

	const auto config = dir.getChildFile("Hizyfile");
	const auto other = reversed.dir.getChildFile("Reversed.hizy");
	const auto output = dir.getChildFile("Documentation.json");
	String log;
	if (auto r = invoke(config, { "--validate" }, true, log); r.failed())
		return r;
	if (output.exists())
		return Result::fail("--validate wrote output");
	if (auto r = invoke(config, { "--check" }, false, log); r.failed())
		return r;
	if (output.exists() || !output.replaceWithText("stale"))
		return Result::fail("--check created missing output or stale setup failed");
	if (auto r = invoke(config, { "--check" }, false, log); r.failed())
		return r;
	if (output.loadFileAsString() != "stale")
		return Result::fail("--check changed stale output");
	if (auto r = invoke(config, {}, true, log); r.failed())
		return r;
	if (auto r = invoke(config, { "--check" }, true, log); r.failed())
		return r;

	for (auto extension : { ".json", ".xml", ".bin", ".cpp" })
	{
		const auto a = output.withFileExtension(extension);
		const auto b = reversed.dir.getChildFile(a.getFileName());
		if (a != output)
			if (auto r = invoke(config, { "--output:" + a.getFullPathName() }, true, log); r.failed())
				return r;
		if (auto r = invoke(other, { "--output:" + b.getFullPathName() }, true, log); r.failed())
			return r;
		if (a.getSize() <= 0 || !a.hasIdenticalContentTo(b))
			return Result::fail("Missing or nondeterministic " + a.getFileName());
	}

	const auto xml = output.withFileExtension(".xml");
	if (XmlDocument::parse(xml) == nullptr || !fixture["xmlContains"].isArray())
		return Result::fail("Invalid XML or missing xmlContains expectations");
	const auto text = xml.loadFileAsString();
	for (const auto& token : *fixture["xmlContains"].getArray())
		if (!text.contains(token.toString()))
			return Result::fail("Inspection XML lost " + token.toString());

	zstd::ZDefaultCompressor compressor;
	ValueTree tree;
	if (auto r = compressor.expand(output.withFileExtension(".bin"), tree); r.failed())
		return r;
	if (!tree.isValid() || !tree["version"].isInt())
		return Result::fail("Expected a compressed tree with an integer version");
	MemoryBlock bytes;
	if (!output.withFileExtension(".bin").loadFileAsData(bytes)) return Result::fail("Missing binary");
	const javadoc::Resource valid(bytes);
	const auto* gain = valid.find("node", "core.gain");
	if (valid.status().failed() || gain == nullptr || gain->getTags().size() != 2)
		return Result::fail("Cannot look up generated documentation: " + valid.status().getErrorMessage());

	// The first entry must not leak out if a later record invalidates the resource.
	auto rejected = [](const MemoryBlock& payload)
	{
		const javadoc::Resource bad(payload);
		return bad.status().failed() && bad.status().getErrorMessage().containsIgnoreCase("regenerate")
		    && bad.find("node", "core.gain") == nullptr;
	};
	if (!rejected(MemoryBlock("bad", 3))) return Result::fail("Accepted corrupt Zstd data");
	MemoryOutputStream truncated;
	tree.writeToStream(truncated);
	MemoryBlock partial(truncated.getData(), truncated.getDataSize() - 1);
	if (compressor.compress(partial, bytes).failed() || !rejected(bytes))
		return Result::fail("Accepted truncated tree inside valid Zstd frame");
	for (auto version : { var(2), var("1"), var(1.0) })
	{
		auto wrong = tree.createCopy();
		wrong.setProperty("version", version, nullptr);
		if (compressor.compress(wrong, bytes).failed() || !rejected(bytes))
			return Result::fail("Expected regeneration for incompatible version");
	}
	auto duplicate = tree.createCopy();
	duplicate.appendChild(tree.getChild(0).createCopy(), nullptr);
	auto malformed = tree.createCopy();
	malformed.getChild(1).removeAllChildren(nullptr);
	for (auto bad : { duplicate, malformed, ValueTree("Other") })
		if (compressor.compress(bad, bytes).failed() || !rejected(bytes))
			return Result::fail("Expected regeneration for duplicate or malformed tree");
	return Result::ok();
}

/** Setup: Copy an uncompiled C++ project into a fresh path containing spaces.
 *  Scenario: Run the production CLI and inspect the exit status, diagnostics and files.
 *  Expected: Exact ordered records or the specified diagnostics with no partial output.
 */
static Result runIntegration(const File& source, bool generation)
{
	var fixture;
	if (auto r = JSON::parse(source.getChildFile("expected.json").loadFileAsString(), fixture); r.failed())
		return r;
	const auto* errors = fixture["errors"].getArray();
	if (!source.getChildFile("Hizyfile").existsAsFile() || (errors != nullptr) == fixture["entries"].isArray()
	    || (errors != nullptr && (generation || errors->isEmpty())))
		return Result::fail("Expected a Hizyfile and exactly one of entries or errors");

	FixtureWorkspace workspace;
	if (!source.copyDirectoryTo(workspace.dir))
		return Result::fail("Could not copy fixture project");
	const auto output = workspace.dir.getChildFile("Documentation.json");
	if (generation)
	{
		if (auto r = checkGeneration(source, workspace.dir, fixture); r.failed())
			return r;
	}
	else
	{
		String log;
		const auto config = workspace.dir.getChildFile("Hizyfile");
		if (auto r = invoke(config, { "--output:" + output.getFullPathName() }, errors == nullptr, log); r.failed())
			return r;
		if (errors != nullptr)
		{
			if (output.exists())
				return Result::fail("Failed extraction published output");
			for (const auto& token : *errors)
				if (!token.isString() || token.toString().isEmpty() || !log.containsIgnoreCase(token.toString()))
					return Result::fail("Missing diagnostic " + token.toString() + ": " + log);
			return Result::ok();
		}
	}

	var actual;
	if (auto r = JSON::parse(output.loadFileAsString(), actual); r.failed())
		return r;
	return compare(fixture["entries"], actual["entries"], "entries");
}
