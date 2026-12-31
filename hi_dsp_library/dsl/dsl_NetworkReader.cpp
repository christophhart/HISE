namespace scriptnode
{
namespace dsl
{

struct NetworkReader : public PassBase
{
	using Row = GraphAST::Row;
	using Stage = GraphAST::Stage;

	explicit NetworkReader(const metadata::Catalogue& records) : catalogue(records) {}

	// Unlike writer output, editor snapshots can contain state this structural reader cannot represent.
	Result checkSnapshot(const ValueTree& network) const
	{
		int roots = 0;
		for (auto child : network)
		{
			if (child.hasType(PropertyIds::Bookmarks)) continue; // Editor navigation, not graph state.
			if (!child.hasType(PropertyIds::Node))
				return Result::fail("Unsupported network section: " + child.getType().toString());
			++roots;
		}
		if (roots != 1) return Result::fail("Expected one root Node");
		StringArray ids;
		auto check = [&](auto& self, const ValueTree& node) -> Result
		{
			const auto id = node[PropertyIds::ID].toString();
			if (!node.hasType(PropertyIds::Node) || id.isEmpty() || !ids.addIfNotAlreadyThere(id))
				return Result::fail("Missing or duplicate Node ID: " + id);
			StringArray sections;
			for (auto section : node)
			{
				auto key = section.getType().toString();
				if (!sections.addIfNotAlreadyThere(key)) return Result::fail(id + ": duplicate " + key);
				if (section.hasType(PropertyIds::Nodes))
				{
					for (auto child : section)
						if (auto r = self(self, child); r.failed()) return r;
				}
				else if (section.hasType(PropertyIds::ComplexData))
				{
					for (auto list : section)
						for (auto slot : list)
							if (slot.getNumChildren() || !slot.hasProperty(PropertyIds::Index)
							    || slot.getNumProperties() != 1 || (int)slot[PropertyIds::Index] < -1)
								return Result::fail(id + ": unsupported embedded " + list.getType().toString());
				}
				else if (section.hasType(PropertyIds::Parameters))
				{
					StringArray names;
					for (auto p : section)
					{
						auto name = p[PropertyIds::ID].toString();
						if (!p.hasType(PropertyIds::Parameter) || name.isEmpty() || !names.addIfNotAlreadyThere(name)
						    || (bool)p[PropertyIds::AutomatedExternal] || p[PropertyIds::Expression].toString().isNotEmpty()
						    || p.getNumChildren() > int(p.getChildWithName(PropertyIds::Connections).isValid()))
							return Result::fail(id + ": unsupported or duplicate parameter " + name);
					}
				}
				else if (section.hasType(PropertyIds::SwitchTargets))
				{
					for (auto slot : section)
						if (!slot.hasType(PropertyIds::SwitchTarget)
						    || slot.getNumChildren() > int(slot.getChildWithName(PropertyIds::Connections).isValid()))
							return Result::fail(id + ": unsupported switch target");
				}
				else if (!section.hasType(PropertyIds::Properties) && !section.hasType(PropertyIds::ModulationTargets))
					return Result::fail(id + ": unsupported section " + key);
			}
			return Result::ok();
		};
		return check(check, network.getChildWithName(PropertyIds::Node));
	}

	GraphAST read(const ValueTree& network, bool snapshot = false)
	{
		GraphAST ast;
		if (snapshot)
		{
			if (auto r = checkSnapshot(network); r.failed())
			{
				errors.push_back({ 0, r.getErrorMessage() });
				return ast;
			}
			readingSnapshot = true;
		}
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
	bool readingSnapshot = false;

	void readAttributes(const ValueTree& tree, GraphAST::Properties& properties)
	{
		for (int i = 0; i < tree.getNumProperties(); ++i)
		{
			const auto key = tree.getPropertyName(i);
			if (key == PropertyIds::ID || key == PropertyIds::FactoryPath) continue;
			// XML attributes arrive as strings, whereas live editor properties are typed.
			auto value = tree[key];
			if (!readingSnapshot)
			{
				properties.push_back({ key.toString(), value });
				continue;
			}
			auto baseline = PropertyIds::Helpers::getDefaultValue(key);
			if (baseline.isBool() || key == PropertyIds::Bypassed || key == PropertyIds::ShowParameters
			    || key == PropertyIds::Locked || key == PropertyIds::IsVertical) value = (bool)value;
			// Decimal ARGB can exceed INT_MAX. Parse before narrowing to the 32-bit colour bits.
			else if (key == PropertyIds::NodeColour) value = (int64)value;
			else if (baseline.isInt()) value = (int)value;
			else if (tree.hasType(PropertyIds::Network) && value.isString())
			{
				NetworkHelpers::Data::forEachType([&](auto type)
				{
					if (key != NetworkHelpers::Data::getNumIdentifier(type)) return;
					const auto text = value.toString();
					if (String(text.getLargeIntValue()) == text) value = text.getLargeIntValue();
				});
			}
			// Omitted polyphony inherits the host, not the static false used by the XML stripper.
			if (tree.hasType(PropertyIds::Network) && key != PropertyIds::AllowPolyphonic
			    && !baseline.isVoid() && value == baseline) continue;
			// Live editor nodes materialize these defaults even when the XML omits them.
			if (((key == PropertyIds::Bypassed || key == PropertyIds::ShowParameters || key == PropertyIds::Locked)
			     && !(bool)value)
			    || ((key == PropertyIds::Comment || key == PropertyIds::Folded || key == PropertyIds::NodeColour)
			        && value == baseline)) continue;
			properties.push_back({ key.toString(), value });
		}
	}

	const metadata::Catalogue& catalogue;
	std::map<String, String> factorIds;
	std::map<String, StringArray> optionConverters;

	void indexBindings(const ValueTree& tree)
	{
		var argument;
		auto physical = catalogue.find(tree[PropertyIds::FactoryPath].toString());
		auto record = physical ? catalogue.getGraphProjection(*physical, argument) : nullptr;
		if (record && record->oversampling.enabled())
		{
			const auto& os = record->oversampling;
			factorIds[tree[PropertyIds::ID].toString()] = os.xmlParameter;
			if (catalogue.isDynamicOversampling(physical->factoryPath))
			{
				const auto& labels = record->findParameter("Factor")->names;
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
			if ((!c.hasType(PropertyIds::Connection) && !c.hasType(PropertyIds::ModulationTarget))
			    || c[PropertyIds::NodeId].toString().isEmpty() || c[PropertyIds::ParameterId].toString().isEmpty()
			    || c[PropertyIds::Expression].toString().isNotEmpty()
			    || c.getProperty("Converter", "Identity").toString() != "Identity"
			    || c.getProperty("OpType", "SetValue").toString() != "SetValue" || c.getNumChildren())
				errors.push_back({ 0, "Unsupported connection to " + c[PropertyIds::NodeId].toString() });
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
		node.path = path;
		var argument;
		auto physical = catalogue.find(path);
		auto binding = physical ? catalogue.getGraphProjection(*physical, argument) : nullptr;
		if (binding && binding != physical)
		{
			node.path = binding->factoryPath;
			node.xmlFactory = path;
			if (!catalogue.isDynamicOversampling(path))
				node.properties.push_back({ catalogue.getGraphArgumentName(*binding), argument });
		}
		else if (!binding && (!physical || physical->kind != metadata::Node::Leaf))
			errors.push_back({ 0, "Unsupported factory: " + path });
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
			else if (readingSnapshot && key == "IsVertical" && catalogue.isContainer(path))
			{
				// NodeContainer and the visual XML saver both default to vertical layout.
				if (!(bool)p[PropertyIds::Value]) node.properties.push_back({ key, false });
			}
			else
			{
				auto value = p[PropertyIds::Value];
				// XML attributes are strings. Restore only canonical integers, never truncate malformed input.
				if (auto property = physical ? physical->findProperty(key) : nullptr)
					if (property->kind == metadata::Node::Property::Integer && value.isString()
					    && String((int64)value) == value.toString()) value = (int64)value;
				node.properties.push_back({ key, value });
			}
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
			if (!owned && binding && binding->oversampling.enabled() && row.name == binding->oversampling.xmlParameter)
				row.name = "Factor";
			row.range = RangeHelpers::getDoubleRange(p);
			// The runtime reader clamps intervals to 1. Preserve the editable XML value here.
			row.range.rng.interval = p.getProperty(PropertyIds::StepSize, row.range.rng.interval);
			row.range.checkIfIdentity();
			const auto converter = p[PropertyIds::TextToValueConverter].toString();
			row.unit = NetworkHelpers::converter(converter, true);
			if (auto it = optionConverters.find(converter); it != optionConverters.end())
				row.displayLabels = it->second;
			else if (root && converter.isNotEmpty() && converter != "Undefined" && row.unit.isEmpty())
				errors.push_back({ 0, "Unsupported converter: " + converter });
			// PatchAutosaver strips DefaultValue when equal to Value. Mirror ParameterSlider on reload.
			row.hasValue = p.hasProperty(PropertyIds::Value);
			const auto fallback = readingSnapshot && row.hasValue ? (double)p[PropertyIds::Value] : row.range.rng.start;
			row.defaultValue = p.getProperty(PropertyIds::DefaultValue, fallback);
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
