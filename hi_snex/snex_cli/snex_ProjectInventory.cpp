namespace snex::cli
{
namespace inventory
{
using namespace juce;

static var stamp(const File& root, const File& file)
{
	if (file == File()) return {};
	var result(new DynamicObject());
	auto* object = result.getDynamicObject();
	object->setProperty("path", file.getRelativePathFrom(root).replaceCharacter('\\', '/'));
	object->setProperty("mtime", file.getLastModificationTime().toMilliseconds());
	object->setProperty("size", file.getSize());
	FileInputStream stream(file);
	if (stream.openedOk()) object->setProperty("identity", snob::Artifact::cacheIdentity(stream));
	return result;
}

static var inspect(const File& mono, const File& poly)
{
	var result(new DynamicObject());
	auto* object = result.getDynamicObject();
	snob::Artifact::Metadata base, voices;
	auto read = [](const File& file, snob::Artifact::Metadata& metadata) -> String
	{
		MemoryBlock bytes;
		if (auto r = input::readArtifact(file, bytes); r.failed())
			return file.getFileName() + ": " + r.getErrorMessage();
		auto r = snob::Artifact::readMetadata(bytes, metadata);
		if (r.failed()) return file.getFileName() + ": " + r.getErrorMessage();
		if (metadata.numChannels > NUM_MAX_CHANNELS) return "Unsupported channel count: " + file.getFileName();
		if (auto check = snob::Runtime::checkMetadata(metadata, (int)metadata.numChannels); check.failed())
			return file.getFileName() + ": " + check.getErrorMessage();
		return {};
	};
	String error = mono == File() ? "Orphan _poly variant" : read(mono, base);
	if (error.isEmpty() && base.nodeProperties.isPolyphonic) error = "Expected mono SNOB";
	if (error.isEmpty() && poly != File())
	{
		error = read(poly, voices);
		if (error.isEmpty() && !voices.wrappedTemplateNode) error = "Unwrapped _poly variant";
		if (error.isEmpty()) error = snob::Runtime::checkVoicePair(base, voices).getErrorMessage();
	}
	if (error.isEmpty() && !base.wrappedTemplateNode)
	{
		if (poly == File()) object->setProperty("raw", true);
		else error = "Unwrapped mono variant";
	}
	else if (error.isEmpty())
	{
		object->setProperty("mono", base.toJSON());
		if (poly != File()) object->setProperty("poly", voices.toJSON());
	}
	if (error.isNotEmpty()) object->setProperty("error", error);
	return result;
}

static String digest(const var& files, const var& data)
{
	return snob::Artifact::hashSource(JSON::toString(files, true) + JSON::toString(data, true));
}
}

File ProjectInventory::Node::select(bool voices) const
{
	if (error.isNotEmpty()) throw UriError::fail("project." + id + ": " + error);
	return voices && poly != File() ? poly : mono;
}

StringArray ProjectInventory::Node::dependencies(bool voices) const
{
	StringArray ids;
	const auto& data = voices && poly != File() ? polyMetadata : metadata;
	if (const auto* list = data["projectDependencies"].getArray())
		for (const auto& item : *list) ids.add(item.toString());
	return ids;
}

StringArray ProjectInventory::dependents(const String& id) const
{
	auto found = reverseEdges.find(id);
	return found == reverseEdges.end() ? StringArray() : found->second;
}

StringArray ProjectInventory::resolve(const String& rootId, const StringArray& direct, bool voices) const
{
	StringArray path { rootId }, order;
	std::set<File> visited;
	std::function<void(const String&, bool)> visit = [&](const String& id, bool poly)
	{
		const bool cycle = path.contains(id);
		path.add(id);
		auto found = nodes.find(id);
		if (cycle || found == nodes.end() || found->second.error.isNotEmpty())
		{
			String reason = cycle ? "Project dependency cycle" : "Missing project dependency";
			if (!cycle && found != nodes.end()) reason = found->second.error;
			throw UriError::fail(reason + ": " + path.joinIntoString(" -> "));
		}
		const auto& node = found->second;
		const auto variant = node.select(poly);
		if (visited.insert(variant).second)
		{
			for (const auto& child : node.dependencies(poly)) visit(child, variant == node.poly);
			order.addIfNotAlreadyThere(id);
		}
		path.remove(path.size() - 1);
	};
	for (const auto& id : direct) visit(id, voices);
	return order;
}

ProjectInventory::ProjectInventory(const File& projectRoot, bool clear) : root(projectRoot),
	cache(root.getChildFile("DspNetworks/Tests/.snex-cache.json")), discarded(clear)
{
	if (!clear && cache.existsAsFile())
	{
		auto data = JSON::parse(cache);
		if ((int)data["version"] == 2 && (int)data["format"] == snob::Artifact::FormatVersion && data["records"].isArray())
			records = data["records"];
	}
	refresh();
}

void ProjectInventory::refresh()
{
	std::map<String, var> previous;
	if (auto* list = records.getArray())
		for (const auto& record : *list)
			previous[JSON::toString(record["files"], true)] = record;

	nodes.clear();
	Array<var> next;
	for (bool thirdParty : { false, true })
	{
		auto folder = root.getChildFile(thirdParty ? "DspNetworks/ThirdParty" : "DspNetworks/Networks");
		std::map<String, Node> groups;
		for (auto file : folder.findChildFiles(File::findFiles, false, "*"))
		{
			if (!file.hasFileExtension("snob")) continue;
			auto name = file.getFileNameWithoutExtension();
			const bool poly = name.endsWithIgnoreCase("_poly");
			auto id = poly ? name.dropLastCharacters(5) : name;
			auto& group = groups[id];
			group.id = id;
			group.thirdParty = thirdParty;
			auto& slot = poly ? group.poly : group.mono;
			if (slot != File()) group.error = "Duplicate SNOB variant";
			slot = file;
		}
		for (auto& pair : groups)
		{
			auto& group = pair.second;
			var files(Array<var> { inventory::stamp(root, group.mono), inventory::stamp(root, group.poly) });
			auto found = previous.find(JSON::toString(files, true));
			var data;
			if (found != previous.end() && found->second["metadata"].isObject() &&
			    found->second["checksum"].toString() == inventory::digest(files, found->second["metadata"]))
			{
				++hits;
				data = found->second["metadata"];
				next.add(found->second);
			}
			else
			{
				++misses;
				data = inventory::inspect(group.mono, group.poly);
				var record(new DynamicObject());
				record.getDynamicObject()->setProperty("files", files);
				record.getDynamicObject()->setProperty("metadata", data);
				record.getDynamicObject()->setProperty("checksum", inventory::digest(files, data));
				next.add(record);
			}
			if ((bool)data["raw"]) continue;
			if (group.error.isEmpty()) group.error = data["error"].toString();
			if (!isDefinitionName(group.id) || group.id.endsWithIgnoreCase("_poly")) group.error = "Invalid node ID";
			group.metadata = data["mono"];
			group.polyMetadata = data["poly"];
			auto added = nodes.emplace(group.id, group);
			if (!added.second)
			{
				auto& existing = added.first->second;
				existing.error = "Duplicate project ID in Networks and ThirdParty";
				for (auto file : { group.mono, group.poly })
					if (file != File()) existing.conflicts.add(file);
			}
		}
	}
	reverseEdges.clear();
	for (const auto& entry : nodes)
		for (bool poly : { false, true })
			for (const auto& id : entry.second.dependencies(poly))
				reverseEdges[id].addIfNotAlreadyThere(entry.first);
	records = var(next);
}

var ProjectInventory::statistics() const
{
	var stats(new DynamicObject());
	stats.getDynamicObject()->setProperty("hits", hits);
	stats.getDynamicObject()->setProperty("misses", misses);
	return stats;
}

Result ProjectInventory::save()
{
	InterProcessLock lock("snex-cache-" + String::toHexString(root.getFullPathName().hashCode64()));
	if (!lock.enter(2000)) return Result::fail("Timed out waiting for project metadata cache");
	struct Unlock { InterProcessLock& lock; ~Unlock() { lock.exit(); } } unlock { lock };
	// Reconcile the current directory under the writer lock, including publications by other invocations.
	const int initialHits = hits;
	refresh();
	hits = initialHits;
	var data(new DynamicObject());
	data.getDynamicObject()->setProperty("version", 2);
	data.getDynamicObject()->setProperty("format", snob::Artifact::FormatVersion);
	data.getDynamicObject()->setProperty("records", records);
	auto text = JSON::toString(data, true);
	if (!discarded && cache.existsAsFile() && text == cache.loadFileAsString()) return Result::ok();
	if (auto r = cache.getParentDirectory().createDirectory(); r.failed()) return r;
	TemporaryFile temp(cache);
	if (!temp.getFile().replaceWithText(text) || !temp.overwriteTargetFileWithTemporary())
		return Result::fail("Cannot write project metadata cache: " + cache.getFullPathName());
	return Result::ok();
}
}
