namespace snex::cli
{
/** Invocation-local project factory. Only artifact bytes are shared across instances. */
struct ProjectProvider final : public snex::ProjectNodeProvider,
                               public std::enable_shared_from_this<ProjectProvider>
{
	explicit ProjectProvider(std::shared_ptr<ProjectInventory> inventory) : inventory(std::move(inventory)) {}

	StringArray ids() const override
	{
		StringArray result;
		for (const auto& entry : inventory->nodes)
			if (entry.second.error.isEmpty())
				result.add(entry.first);
		return result;
	}

	Channels channels(const String& id) const override
	{
		using Mask = scriptnode::StaticNodeProperties::ChannelMask;
		const auto& data = inventory->nodes.at(id).metadata;
		return { (Mask)(int)data["blockChannelMask"], (Mask)(int)data["frameChannelMask"] };
	}

	StringArray parameters(const String& id) const override
	{
		StringArray result;
		auto found = inventory->nodes.find(id);
		if (found != inventory->nodes.end() && found->second.error.isEmpty())
			if (const auto* list = found->second.metadata["parameterIds"].getArray())
				for (const auto& parameter : *list)
					result.add(parameter.toString());
		return result;
	}

	Result create(const String& id, bool poly, scriptnode::OpaqueNode& node) override
	{
		auto found = inventory->nodes.find(id);
		if (found == inventory->nodes.end())
			return Result::fail("Missing project dependency: " + id);

		if (constructing.contains(id))
			return Result::fail("Project dependency cycle: " + constructing.joinIntoString(" -> ") + " -> " + id);

		constructing.add(id);
		struct Pop
		{
			StringArray& path;
			~Pop() { path.remove(path.size() - 1); }
		} pop { constructing };

		try
		{
			const auto& entry = found->second;
			const auto file = entry.select(poly);
			const bool useVoices = file == entry.poly;
			const auto& metadata = useVoices ? entry.polyMetadata : entry.metadata;
			auto& snapshot = snapshots[file];

			// A refresh replaces the metadata object when the file stamp changes.
			if (snapshot.metadata.getDynamicObject() != metadata.getDynamicObject())
			{
				MemoryBlock bytes;
				if (auto r = input::readArtifact(file, bytes); r.failed())
					return r;
				snapshot = { metadata, std::move(bytes) };
			}

			using Object = snex::SnexCallableObjectBase;
			auto wrapper = std::make_unique<Wrapper>(useVoices);
			Object::CreateData cd;
			cd.url.first = id;
			cd.url.second.uri = file.getFullPathName();
			cd.context = Object::CreateData::Context::ScriptnodeCallbacks;
			cd.numChannels = (int)metadata["numChannels"];
			cd.polyHandler = &wrapper->voices;
			cd.projectNodes = shared_from_this();

			Object::Ptr object = new snob::CallableObject(cd, snapshot.bytes);
			object->finaliseRuntimeCallables();
			if (auto r = object->getLastCompileResult(); r.failed())
				return Result::fail("project." + id + ": " + r.getErrorMessage());

			wrapper->setObject(object);
			node.create(std::move(wrapper));
			return Result::ok();
		}
		catch (const UriError& error)
		{
			return Result::fail(error.errorMessage);
		}
	}

	void destroy(scriptnode::OpaqueNode& node) override
	{
		node.callDestructor();
	}

private:
	struct Wrapper final : public scriptnode::SnexCallableObjectNode
	{
		explicit Wrapper(bool poly) : voices(poly) {}
		scriptnode::PolyHandler voices;
	};

	struct Snapshot
	{
		var metadata;
		MemoryBlock bytes;
	};

	std::shared_ptr<ProjectInventory> inventory;
	std::map<File, Snapshot> snapshots;
	StringArray constructing;
};
}
