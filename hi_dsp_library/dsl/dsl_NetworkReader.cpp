namespace scriptnode
{
namespace dsl
{

struct NetworkReader : public PassBase
{
	using Row = GraphAST::Row;
	using Stage = GraphAST::Stage;

	explicit NetworkReader(const metadata::Catalogue& catalogue)
	{
		for (const auto& entry : catalogue.entries())
		{
			const auto& n = entry.second;
			if (!n.oversampling.enabled()) continue;
			factories[n.oversampling.dynamicFactory] = &n;
			for (const auto& path : n.oversampling.fixedFactories) factories[path] = &n;
		}
	}

	GraphAST read(const ValueTree& network)
	{
		GraphAST ast;
		ast.id = network[PropertyIds::ID].toString();
		readAttributes(network, ast.properties);
		auto root = network.getChildWithName(PropertyIds::Node);
		if (root[PropertyIds::FactoryPath].toString() != "container.chain" || root[PropertyIds::ID].toString() != ast.id)
			errors.push_back({ 0, "Expected a matching network root chain" });
		else
		{
			indexBindings(root);
			ast.graph = readNode(root, ast, true);
		}
		processed = true;
		return ast;
	}

private:
	static void readAttributes(const ValueTree& tree, GraphAST::Properties& properties)
	{
		for (int i = 0; i < tree.getNumProperties(); ++i)
		{
			const auto key = tree.getPropertyName(i);
			if (key != PropertyIds::ID && key != PropertyIds::FactoryPath)
				properties.push_back({ key.toString(), tree[key] });
		}
	}

	std::map<String, const metadata::Node*> factories;
	std::map<String, String> factorIds;
	std::map<String, StringArray> optionConverters;

	void indexBindings(const ValueTree& tree)
	{
		auto it = factories.find(tree[PropertyIds::FactoryPath].toString());
		if (it != factories.end())
		{
			const auto& os = it->second->oversampling;
			factorIds[tree[PropertyIds::ID].toString()] = os.xmlParameter;
			if (it->first == os.dynamicFactory)
			{
				const auto& labels = it->second->findParameter("Factor")->names;
				auto key = NetworkHelpers::optionConverter(labels);
				if (key.isNotEmpty()) optionConverters[key] = labels;
			}
		}
		for (auto child : tree.getChildWithName(PropertyIds::Nodes)) indexBindings(child);
	}

	std::vector<Stage> targets(const ValueTree& tree)
	{
		std::vector<Stage> slot;
		for (auto c : tree)
		{
			auto& stage = slot.emplace_back();
			stage.path = c[PropertyIds::NodeId].toString();
			stage.parameter = c[PropertyIds::ParameterId].toString();
			auto it = factorIds.find(stage.path);
			if (it != factorIds.end() && stage.parameter == it->second) stage.parameter = "Factor";
		}
		return slot;
	}

	static void readData(const ValueTree& tree, GraphAST& ast, const String& id)
	{
		for (auto list : tree.getChildWithName(PropertyIds::ComplexData))
		{
			for (int i = 0; i < list.getNumChildren(); ++i)
			{
				const int index = list.getChild(i).getProperty(PropertyIds::Index, -1);
				if (index < 0) continue; // An embedded slot is not a public mapping.
				auto name = list.getType().toString();
				auto it = std::find_if(ast.rows.begin(), ast.rows.end(), [&](const Row& row)
				{
					return row.kind == Row::External && row.name == name && row.publicIndex == index;
				});
				if (it == ast.rows.end())
				{
					auto& row = ast.rows.emplace_back();
					row.kind = Row::External;
					row.name = name;
					row.publicIndex = index;
					row.outputs.emplace_back();
					it = ast.rows.end() - 1;
				}
				auto& stage = it->outputs.front().emplace_back();
				stage.path = id;
				stage.localIndex = i;
			}
		}
	}

	GraphAST::Expression readNode(const ValueTree& tree, GraphAST& ast, bool root = false)
	{
		GraphAST::Expression node;
		node.id = tree[PropertyIds::ID].toString();
		node.explicitId = true;
		const auto path = tree[PropertyIds::FactoryPath].toString();
		const auto binding = factories.find(path);
		if (binding != factories.end())
		{
			node.path = binding->second->factoryPath;
			node.xmlFactory = path;
			const auto index = binding->second->oversampling.fixedFactories.indexOf(path);
			if (index >= 0) node.properties.push_back({ "Factor", 1 << (index + 1) });
		}
		else if (!NetworkHelpers::readFactory(node, path)) errors.push_back({ 0, "Unsupported factory: " + path });
		readAttributes(tree, node.properties);
		for (auto p : tree.getChildWithName(PropertyIds::Properties))
		{
			const auto key = p[PropertyIds::ID].toString();
			if (path == "routing.send" && key == "Connection")
			{
				auto ids = StringArray::fromTokens(p[PropertyIds::Value].toString(), ";", "");
				ids.removeEmptyStrings();
				if (!ids.isEmpty()) node.outputs.emplace_back();
				for (const auto& id : ids) node.outputs.front().emplace_back().path = id;
			}
			else node.properties.push_back({ key, p[PropertyIds::Value] });
		}
		for (auto slot : tree.getChildWithName(PropertyIds::SwitchTargets))
			node.outputs.push_back(targets(slot.getChildWithName(PropertyIds::Connections)));
		auto modulation = tree.getChildWithName(PropertyIds::ModulationTargets);
		if (modulation.getNumChildren()) node.outputs.push_back(targets(modulation));
		for (auto p : tree.getChildWithName(PropertyIds::Parameters))
		{
			const bool owned = root || p.getChildWithName(PropertyIds::Connections).isValid();
			auto& rows = root ? ast.rows : owned ? node.rows : node.parameters;
			auto& row = rows.emplace_back();
			row.name = p[PropertyIds::ID].toString();
			if (!owned && binding != factories.end() && row.name == binding->second->oversampling.xmlParameter)
				row.name = "Factor";
			row.range = RangeHelpers::getDoubleRange(p);
			// The runtime reader clamps intervals to 1. Preserve the editable XML value here.
			row.range.rng.interval = p.getProperty(PropertyIds::StepSize, row.range.rng.interval);
			row.range.checkIfIdentity();
			const auto converter = p[PropertyIds::TextToValueConverter].toString();
			row.unit = NetworkHelpers::converter(converter, true);
			if (auto it = optionConverters.find(converter); owned && it != optionConverters.end())
				row.displayLabels = it->second;
			else if (root && converter.isNotEmpty() && converter != "Undefined" && row.unit.isEmpty())
				errors.push_back({ 0, "Unsupported converter: " + converter });
			row.defaultValue = p.getProperty(PropertyIds::DefaultValue, row.range.rng.start);
			row.hasValue = p.hasProperty(PropertyIds::Value);
			row.value = p.getProperty(PropertyIds::Value, row.defaultValue);
			if (owned)
			{
				auto cables = p.getChildWithName(PropertyIds::Connections);
				if (cables.getNumChildren()) row.outputs.push_back(targets(cables));
			}
			else if ((bool)p[PropertyIds::Automated]) node.automated.add(row.name);
		}
		readData(tree, ast, node.id);
		for (auto child : tree.getChildWithName(PropertyIds::Nodes)) node.children.push_back(readNode(child, ast));
		return node;
	}
};

} // namespace dsl
} // namespace scriptnode
