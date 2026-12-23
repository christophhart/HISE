namespace scriptnode
{
namespace dsl
{

struct NetworkWriter : public PassBase
{
	explicit NetworkWriter(const metadata::Catalogue& records) : catalogue(records) {}

#if HISE_DSL_EXPERIMENTAL
	const Compiler::Input* input = nullptr;
	Compiler::SourceMap* sourceMap = nullptr;

	void bindLiteral(ValueTree target, const Identifier& key, const GraphAST::Property* p,
	                 const GraphAST::Trace& trace)
	{
		if (!sourceMap || !p || p->literalRange.isEmpty()) return;
		const int start = p->literalRange.getStart();
		auto location = input->locationAt(start);
		const auto literal = input->source.substring(start, p->literalRange.getEnd());
		// Never edit expanded macros, symbolic choices, or comments within a signed literal.
		if (!p->formulaBody && (literal.containsAnyOf("/\r\n") ||
		    (literal.startsWithChar('"') && !p->value.isString()))) return;
		for (int i = 1; i < p->literalRange.getLength(); ++i)
			if (input->locationAt(start + i).charIndex != location.charIndex + i) return;
		auto& b = sourceMap->bindings.emplace_back();
		b.target = target;
		b.property = key;
		b.literal = literal;
		b.formulaBody = p->formulaBody;
		b.range = Range<int>::withStartAndLength(location.charIndex, p->literalRange.getLength());
		for (const auto& frame : trace)
			b.definitionStack.emplace_back(frame.first, input->locationAt(frame.second));
		b.definitionStack.emplace_back(p->key, location);
	}

	void bindChain(ValueTree nodes, const GraphAST::Expression& parent)
	{
		if (parent.children.size() < 2 || !NetworkHelpers::serial(parent.path)) return;
		Compiler::SourceMap::Chain chain;
		chain.nodes = nodes;
		// Inline modulation can add a synthetic offline prefix. It must remain in place.
		const auto& first = parent.children.front();
		const int prefix = first.path == "container.offline" && first.invocation.range.isEmpty() ? 1 : 0;
		if (prefix && parent.children.size() < 3) return;
		if (prefix) chain.offlinePrefix = nodes.getChild(0);
		for (int i = prefix; i < (int)parent.children.size(); ++i)
		{
			const auto range = parent.children[i].invocation.range;
			if (range.isEmpty()) return;
			const auto start = input->locationAt(range.getStart()).charIndex;
			const auto text = input->source.substring(range.getStart(), range.getEnd());
			if (text.contains("//") || text.contains("/*")) return;
			const int index = (int)chain.terms.size();
			chain.terms.push_back({ nodes.getChild(i), Range<int>::withStartAndLength(start, range.getLength()), text });
			chain.order.push_back(index);
		}
		sourceMap->chains.push_back(std::move(chain));
	}

	std::map<int, int> siteUses, literalUses;

	void bindAnnotation(ValueTree node, const GraphAST::Expression& e, const metadata::Node* record)
	{
		using Site = GraphAST::Invocation;
		const Site *fallback = nullptr, *dsp = nullptr, *presentation = nullptr;
		for (const auto& site : e.sites)
		{
			if (site.insert <= 0 || siteUses[site.insert] != 1) continue;
			fallback = &site;
			if (site.dsp) dsp = &site;
			if (site.presentation) presentation = &site;
		}
		if (!fallback) return;
		if (!dsp) dsp = fallback;
		if (!presentation) presentation = fallback;

		for (const auto& site : e.sites)
		{
			if (&site != dsp && &site != presentation && &site != fallback) continue;
			auto accepts = [&](const String& key)
			{
				if (auto p = GraphAST::find(e.properties, key))
				{
					// Only shadow shared literals at the outer call. A direct field here would
					// be a duplicate; an imported class field can safely be overridden.
					if (&site != fallback || &site != &e.sites.back() || site.directKeys.contains(key)) return false;
					if (!p->fields.empty()) p = GraphAST::find(p->fields, "Value");
					return p && !p->literalRange.isEmpty() && literalUses[p->literalRange.getStart()] > 1;
				}
				return &site == (NetworkHelpers::isPresentationEdit(key) ? presentation : dsp);
			};
			bindSite(node, site, e, record, accepts);
		}
	}

	template <typename Accepts>
	void bindSite(ValueTree node, const GraphAST::Invocation& site, const GraphAST::Expression& e,
	              const metadata::Node* record, Accepts accepts)
	{
		const auto previous = input->locationAt(site.insert - 1).charIndex;
		const auto offset = site.bracket ? input->locationAt(site.insert).charIndex : previous + 1;
		if (!site.bracket && input->locationAt(site.insert).charIndex != offset) return;
		auto& a = sourceMap->annotations.emplace_back();
		a.node = node;
		a.offset = offset;
		a.bracket = site.bracket;
		for (auto key : { "Name", "Comment", "Folded", "NodeColour", "Bypassed", "ShowParameters", "Locked" })
			if (accepts(key)) a.fields.push_back({ node, Identifier(key), key });
		if (accepts("IsVertical")) a.nested.add("IsVertical");
		if (!record) return;
		for (const auto& prop : record->properties)
			if (prop.id != record->outputCountProperty && accepts(prop.id))
				a.nested.addIfNotAlreadyThere(prop.id);
		const auto parameters = node.getChildWithName(PropertyIds::Parameters);
		for (const auto& param : record->parameters)
		{
			const auto id = param.info.getId();
			if (param.hasIndexedChoices() || e.automated.contains(id) || !accepts(id)) continue;
			if (record->oversampling.enabled() && id == "Factor") continue;
			auto target = parameters.getChildWithProperty(PropertyIds::ID, id);
			const auto name = NetworkHelpers::spelling(id);
			if (target.isValid() && Identifier::isValidIdentifier(name))
				a.fields.push_back({ target, PropertyIds::Value, name });
		}
	}
#endif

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
	void writeDisplay(ValueTree item, const GraphAST::Row& row)
	{
		if (!row.displayLabels.isEmpty())
		{
			auto converter = NetworkHelpers::optionConverter(row.displayLabels);
			if (converter.isEmpty()) errors.push_back({ row.offset, "Matched display labels require hi_zstd" });
			else item.setProperty(PropertyIds::TextToValueConverter, converter, nullptr);
		}
		else if (row.unit.isNotEmpty())
			item.setProperty(PropertyIds::TextToValueConverter, NetworkHelpers::converter(row.unit), nullptr);
	}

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
#if HISE_DSL_EXPERIMENTAL
			for (auto key : { PropertyIds::Value, PropertyIds::DefaultValue })
				bindLiteral(parameter, key, GraphAST::find(row.properties, key.toString()), row.trace);
#endif
			writeDisplay(parameter, row);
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
#if HISE_DSL_EXPERIMENTAL
		if (sourceMap)
		{
			// Count every expansion, even when a local override hides every inherited field.
			for (const auto& site : node.sites) ++siteUses[site.insert];
			for (const auto& p : node.properties)
			{
				const auto* value = p.fields.empty() ? &p : GraphAST::find(p.fields, "Value");
				if (value && !value->literalRange.isEmpty()) ++literalUses[value->literalRange.getStart()];
			}
		}
#endif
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

	void writeProperty(ValueTree& tree, const GraphAST::Property& p, bool nested = false,
	                   const GraphAST::Trace& trace = {})
	{
		if (nested || p.key == "IsVertical")
		{
			auto properties = tree.getOrCreateChildWithName(PropertyIds::Properties, nullptr);
			ValueTree item(PropertyIds::Property);
			item.setProperty(PropertyIds::ID, p.key, nullptr);
			item.setProperty(PropertyIds::Value, p.value, nullptr);
			properties.addChild(item, -1, nullptr);
#if HISE_DSL_EXPERIMENTAL
			bindLiteral(item, PropertyIds::Value, &p, trace);
#endif
		}
		else
		{
			tree.setProperty(Identifier(p.key), p.value, nullptr);
#if HISE_DSL_EXPERIMENTAL
			bindLiteral(tree, Identifier(p.key), &p, trace);
#endif
		}
	}

	ValueTree createNode(const GraphAST::Expression& e)
	{
		ValueTree node(PropertyIds::Node);
		const auto factory = NetworkHelpers::factoryPath(e);
		nodesById[e.id] = node;
		jassert(factory.isNotEmpty());
		node.setProperty(PropertyIds::ID, e.id, nullptr);
		node.setProperty(PropertyIds::Name, e.id, nullptr);
		node.setProperty(PropertyIds::FactoryPath, factory, nullptr);
		const auto* record = catalogue.find(e.path);
		for (const auto& p : e.properties)
		{
			using Target = NetworkHelpers::PropertyTarget;
			const auto target = NetworkHelpers::propertyTarget(e.path, record, p.key);
			jassert(target != Target::Unsupported);
			if (target == Target::Nested || target == Target::Attribute)
				writeProperty(node, p, target == Target::Nested, e.trace);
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
#if HISE_DSL_EXPERIMENTAL
			if (sourceMap) bindChain(nodes, e);
#endif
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
#if HISE_DSL_EXPERIMENTAL
				if (sourceMap && !factor && !parameter.hasIndexedChoices())
				{
					if (auto p = GraphAST::find(e.properties, info.getId()))
					{
						const auto* value = p->fields.empty() ? p : GraphAST::find(p->fields, "Value");
						bindLiteral(item, PropertyIds::Value, value, e.trace);
						bindLiteral(item, PropertyIds::DefaultValue, GraphAST::find(p->fields, "DefaultValue"), e.trace);
					}
				}
#endif
				if (!factor) writeDisplay(item, resolved);
				RangeHelpers::storeDoubleRange(item, resolved.range, nullptr);
				parameters.addChild(item, -1, nullptr);
			}
		}
		writeRows(parameters, e.rows, e);
		node.addChild(parameters, -1, nullptr);
#if HISE_DSL_EXPERIMENTAL
		if (sourceMap) bindAnnotation(node, e, record);
#endif
		return node;
	}

	std::map<String, ValueTree> nodesById;
	const metadata::Catalogue& catalogue;
};

} // namespace dsl
} // namespace scriptnode
