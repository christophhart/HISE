namespace snex { namespace mir_runtime
{
std::vector<PortableFFT::Placement> PortableFFT::collect(const mir::LoweringInput& input,
                                                        const StringArray& labels) const
{
	std::vector<Placement> placements;
	std::set<String> required;
	for (const auto& label : labels)
		if (imports.count(label))
			required.insert(label.upToFirstOccurrenceOf("_", false, false));
	if (required.empty())
		return placements;

	// The same layout can describe several global instances. Resolve aliases before walking members.
	std::map<String, ValueTree> layouts;
	for (const auto& layout : input.dataLayouts)
	{
		layouts.emplace(layout["ID"].toString(), layout);
		if (layout.hasProperty("CanonicalID"))
			layouts.emplace(layout["CanonicalID"].toString(), layout);
	}

	std::set<String> resolved;
	auto visit = [&](auto& self, const ValueTree& layout, const String& root, size_t base, size_t extent) -> void
	{
		const auto owner = layout["ID"].toString();
		bool hasEngine = false;
		for (const auto& member : layout)
		{
			if (!member.hasType("Member") && !member.hasType("Item"))
				continue;
			auto child = member.getChildWithName("DataLayout");
			if (!child.isValid())
				continue;
			const auto type = child["ID"].toString();
			const auto offset = (size_t)(int64)member["offset"];
			const auto size = (size_t)(int64)member["size"];
			auto found = engines.find(type);
			if (found == engines.end())
			{
				// An invalid enclosing extent must not hide a second engine of an already resolved type.
				if (offset > extent || size > extent - offset)
					self(self, child, root, base, 0);
				else
					self(self, child, root, base + offset, size);
				continue;
			}
			const auto& engine = found->second;
			if (hasEngine || member["ID"].toString() != "engine" || !owner.startsWith(engine.labelRoot)
			    || offset > extent || size > extent - offset || size != engine.size
			    || (size_t)(int64)child["NumBytes"] != size || (base + offset) % engine.alignment != 0)
				throw String("Incompatible portable FFT engine layout: ") + type;
			hasEngine = true;
			placements.push_back({ root, base + offset, &engine });
			resolved.insert(type);
		}
		if (!hasEngine)
			for (const auto& entry : engines)
				if (owner.startsWith(entry.second.labelRoot))
					throw String("Missing portable FFT engine member: ") + owner;
	};

	auto scan = [&](auto& self, const ValueTree& node, bool local) -> void
	{
		if (node.hasType("ComplexTypeDefinition"))
		{
			const auto type = node["Type"].toString();
			const auto size = (int64)node["NumBytes"];
			if (auto session = sessions.find(type); session != sessions.end())
			{
				if (!local || size != (int64)session->second)
					throw String("Incompatible portable FFT session layout: ") + type;
				resolved.insert(type);
			}
			else if (!local && size > 0)
			{
				auto layout = layouts.find(type);
				if (layout != layouts.end())
				{
					for (auto id : StringArray::fromTokens(node["Ids"].toString(), ",", ""))
					{
						if (id.trim().isEmpty())
							continue;
						auto symbol = NamespacedIdentifier::fromString(id.trim());
						visit(visit, layout->second, mir::MirDescriptorHelpers::getMangledMirIdentifier(symbol),
						      0, (size_t)size);
					}
				}
			}
		}
		for (const auto& child : node)
			self(self, child, local || node.hasType("Function") || node.hasType("ClassStatement") || node.hasType("Class"));
	};
	scan(scan, input.ast, false);
	for (const auto& type : required)
		if (!resolved.count(type))
			throw String("Missing portable FFT storage: ") + type;
	return placements;
}
}} // namespace snex::mir_runtime
