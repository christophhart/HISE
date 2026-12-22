namespace scriptnode
{
namespace dsl
{

struct NetworkWriter : public PassBase
{
	explicit NetworkWriter(const metadata::Catalogue& records) : catalogue(records) {}

	ValueTree createDspNetwork(const GraphAST& ast)
	{
		ValueTree network(PropertyIds::Network);
		network.setProperty(PropertyIds::ID, ast.id, nullptr);
		indexBindings(ast.graph);
		auto root = createNode(ast.graph);
		for (const auto& p : ast.properties)
		{
			if (NetworkHelpers::isPresentation(p.key)) writeProperty(root, p);
			else network.setProperty(Identifier(p.key), p.value, nullptr);
		}
		writeRows(root.getChildWithName(PropertyIds::Parameters), ast.rows, ast.graph);
		network.addChild(root, -1, nullptr);
		processed = true;
		return network;
	}

private:
	void writeRows(ValueTree parameters, const std::vector<GraphAST::Row>& rows, const GraphAST::Expression& owner)
	{
		for (const auto& row : rows)
		{
			if (row.kind == GraphAST::Row::External) writeData(row);
			if (row.kind != GraphAST::Row::Parameter) continue;
			ValueTree parameter(PropertyIds::Parameter);
			parameter.setProperty(PropertyIds::ID, row.name, nullptr);
			RangeHelpers::storeDoubleRange(parameter, row.range, nullptr);
			parameter.setProperty(PropertyIds::DefaultValue, row.defaultValue, nullptr);
			parameter.setProperty(PropertyIds::Value, row.value, nullptr);
			if (!row.displayLabels.isEmpty())
			{
				auto converter = NetworkHelpers::optionConverter(row.displayLabels);
				if (converter.isEmpty()) errors.push_back({ row.offset, "Matched display labels require hi_zstd" });
				else parameter.setProperty(PropertyIds::TextToValueConverter, converter, nullptr);
			}
			else if (row.unit.isNotEmpty())
				parameter.setProperty(PropertyIds::TextToValueConverter, NetworkHelpers::converter(row.unit), nullptr);
			ValueTree cables(PropertyIds::Connections);
			if (!row.outputs.empty()) writeTargets(cables, row.outputs.front());
			parameter.addChild(cables, -1, nullptr);
			if (owner.automated.contains(row.name)) parameter.setProperty(PropertyIds::Automated, true, nullptr);
			parameters.addChild(parameter, -1, nullptr);
		}
	}

	std::map<String, String> factorIds;

	void indexBindings(const GraphAST::Expression& node)
	{
		if (auto n = catalogue.find(node.path); n && n->oversampling.enabled())
			factorIds[node.id] = n->oversampling.xmlParameter;
		for (const auto& child : node.children) indexBindings(child);
	}

	void writeTargets(ValueTree& tree, const std::vector<GraphAST::Stage>& slot)
	{
		for (const auto& stage : slot)
		{
			ValueTree connection(PropertyIds::Connection);
			connection.setProperty(PropertyIds::NodeId, stage.path, nullptr);
			auto it = factorIds.find(stage.path);
			const bool factor = it != factorIds.end() && stage.parameter == "Factor";
			connection.setProperty(PropertyIds::ParameterId, factor ? it->second : stage.parameter, nullptr);
			tree.addChild(connection, -1, nullptr);
		}
	}

	void writeData(const GraphAST::Row& row)
	{
		const auto type = NetworkHelpers::dataType(row.name);
		const Identifier single(snex::ExternalData::getDataTypeName(type));
		for (const auto& stage : row.outputs.front())
		{
			auto data = nodesById.at(stage.path).getOrCreateChildWithName(PropertyIds::ComplexData, nullptr);
			auto list = data.getOrCreateChildWithName(Identifier(row.name), nullptr);
			while (list.getNumChildren() <= stage.localIndex)
			{
				ValueTree slot(single);
				slot.setProperty(PropertyIds::Index, -1, nullptr);
				list.addChild(slot, -1, nullptr);
			}
			list.getChild(stage.localIndex).setProperty(PropertyIds::Index, row.publicIndex, nullptr);
		}
	}

	static void writeProperty(ValueTree& tree, const GraphAST::Property& p, bool nested = false)
	{
		if (nested || p.key == "IsVertical")
		{
			auto properties = tree.getOrCreateChildWithName(PropertyIds::Properties, nullptr);
			ValueTree item(PropertyIds::Property);
			item.setProperty(PropertyIds::ID, p.key, nullptr);
			item.setProperty(PropertyIds::Value, p.value, nullptr);
			properties.addChild(item, -1, nullptr);
		}
		else tree.setProperty(Identifier(p.key), p.value, nullptr);
	}

	ValueTree createNode(const GraphAST::Expression& e)
	{
		ValueTree node(PropertyIds::Node);
		const auto factory = NetworkHelpers::factoryPath(e);
		nodesById[e.id] = node;
		if (factory.isEmpty() && e.path == "wrap.fix_block")
			errors.push_back({ e.offset, "Expected fixed BlockSize 8, 16, 32, 64, 128 or 256" });
		else if (factory.isEmpty() && e.path == "wrap.frame")
			errors.push_back({ e.offset, "Expected frame<1> or frame<2>" });
		node.setProperty(PropertyIds::ID, e.id, nullptr);
		node.setProperty(PropertyIds::Name, e.id, nullptr);
		node.setProperty(PropertyIds::FactoryPath, factory, nullptr);
		const auto* record = catalogue.find(e.path);
		for (const auto& p : e.properties)
		{
			if (p.key == "Dynamic" && record && record->oversampling.enabled()) continue;
			if (p.key == "Channels" && e.path == "wrap.frame") continue;
			if (p.key == "BlockSize" && e.path == "wrap.fix_block") continue;
			if (record && record->findParameter(p.key)) continue;
			if ((record && record->findProperty(p.key)) || NetworkHelpers::isNodeProperty(e.path, p.key))
				writeProperty(node, p, true);
			else if (NetworkHelpers::isPresentation(p.key)) writeProperty(node, p);
			else errors.push_back({ p.offset, "Unsupported property " + p.key + " on " + e.path });
		}

		if (!e.outputs.empty())
		{
			if (e.path == "routing.send")
			{
				StringArray receivers;
				for (auto& target : e.outputs.front()) receivers.add(target.path);
				writeProperty(node, { "Connection", receivers.joinIntoString(";") }, true);
			}
			else if (record && record->hasSwitchOutputs())
			{
				ValueTree switches(PropertyIds::SwitchTargets);
				for (const auto& slot : e.outputs)
				{
					ValueTree output(PropertyIds::SwitchTarget), cables(PropertyIds::Connections);
					writeTargets(cables, slot);
					output.addChild(cables, -1, nullptr);
					switches.addChild(output, -1, nullptr);
				}
				node.addChild(switches, -1, nullptr);
			}
			else
			{
				ValueTree targets(PropertyIds::ModulationTargets);
				writeTargets(targets, e.outputs.front());
				node.addChild(targets, -1, nullptr);
			}
		}

		if (!e.children.empty() || e.path == "container.chain")
		{
			ValueTree nodes(PropertyIds::Nodes);
			for (const auto& child : e.children) nodes.addChild(createNode(child), -1, nullptr);
			node.addChild(nodes, -1, nullptr);
		}

		ValueTree parameters(PropertyIds::Parameters);
		if (record)
		{
			for (const auto& parameter : record->parameters)
			{
				const auto& info = parameter.info;
				const auto& resolved = *e.parameter(info.getId());
				ValueTree item(PropertyIds::Parameter);
				const auto& os = record->oversampling;
				const bool factor = os.enabled() && info.getId() == "Factor";
				if (factor && factory != os.dynamicFactory) continue;
				item.setProperty(PropertyIds::ID, factor ? os.xmlParameter : info.getId(), nullptr);
				item.setProperty(PropertyIds::DefaultValue, resolved.defaultValue, nullptr);
				if (e.automated.contains(info.getId())) item.setProperty(PropertyIds::Automated, true, nullptr);
				if (resolved.hasValue || !e.automated.contains(info.getId()))
					item.setProperty(PropertyIds::Value, resolved.value, nullptr);
				if (resolved.unit.isNotEmpty())
					item.setProperty(PropertyIds::TextToValueConverter, NetworkHelpers::converter(resolved.unit), nullptr);
				else if (info.textConverter != parameter::pod::Undefined)
					item.setProperty(PropertyIds::TextToValueConverter,
						parameter::pod::getTextValueConverterNames()[(int)info.textConverter], nullptr);
				RangeHelpers::storeDoubleRange(item, resolved.range, nullptr);
				parameters.addChild(item, -1, nullptr);
			}
		}
		writeRows(parameters, e.rows, e);
		node.addChild(parameters, -1, nullptr);
		return node;
	}

	std::map<String, ValueTree> nodesById;
	const metadata::Catalogue& catalogue;
};

} // namespace dsl
} // namespace scriptnode
