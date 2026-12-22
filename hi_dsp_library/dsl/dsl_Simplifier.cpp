namespace scriptnode
{
namespace dsl
{

/** Only discard information reproducible by the pilot writer. Keep every container and its order. */
struct Simplifier : public PassBase
{
	explicit Simplifier(const metadata::Catalogue& records) : catalogue(records) {}

	void simplify(GraphAST& ast)
	{
		ids.reserved.add(ast.id);
		collect(ast.graph);
		for (auto& row : ast.rows)
		{
			mark(row.outputs);
			if (row.kind == GraphAST::Row::Parameter) simplifyParameter(row);
		}
		for (auto& row : nested) simplifyParameter(*row);
		instances.clear();
		simplifyNode(ast.graph, true);
		inlineControls(ast);
		for (auto& child : ast.graph.children) extractInstances(ast, child);
		for (const auto& p : ast.graph.properties) GraphAST::set(ast.properties, p);
		ast.graph.properties.clear();
		processed = true;
	}

private:
	void mark(const GraphAST::Outputs& outputs)
	{
		for (const auto& slot : outputs)
			for (const auto& target : slot) referenced.addIfNotAlreadyThere(target.path);
	}

	void collect(GraphAST::Expression& node)
	{
		instances[node.id] = &node;
		for (auto& row : node.rows)
		{
			mark(row.outputs);
			nested.push_back(&row);
		}
		if (const auto* record = catalogue.find(node.path))
			for (auto& row : node.parameters)
				if (auto p = record->findParameter(row.name)) row.unscaled = p->unscaled;
		mark(node.outputs);
		for (auto& child : node.children) collect(child);
	}

	void simplifyParameter(GraphAST::Row& row) const
	{
		if (row.outputs.empty()) return;
		for (const auto& stage : row.outputs.front())
		{
			auto it = instances.find(stage.path);
			if (it == instances.end()) return;
			const auto* target = it->second->parameter(stage.parameter);
			if (!target || target->unscaled || !(target->range == row.range)) return;
			if (stage.parameter == "Factor" && it->second->xmlFactory.isNotEmpty() && row.displayLabels.isEmpty())
				return;
		}
		row.matchRange = true;
	}

	// Reconstruct only single primitives. Keep all extra configuration in explicit node form.
	static String compact(const GraphAST::Expression& node)
	{
		if (node.properties.size() != 1) return {};
		const auto& p = node.properties.front();
		auto literal = [](const var& v) { return JSON::toString(v, true, 17); };
		if (node.path == "math.expr" || node.path == "control.cable_expr")
		{
			auto text = p.value.toString();
			if (p.key != "Code" || text.trim() != text || text.containsAnyOf("{};\r\n")
			    || text.contains("..") || text.contains("//") || text.substring(0, 2).endsWithChar('=')) return {};
			return text;
		}
		if (node.path == "control.normaliser" && p.key == "Value")
		{
			const auto* range = GraphAST::find(p.fields, "Range");
			const auto* step = GraphAST::find(p.fields, "Interval");
			if (!range || p.fields.size() != (step ? 2 : 1)) return {};
			StringArray bounds;
			for (const auto& v : *range->value.getArray()) bounds.add(literal(v));
			auto text = bounds.joinIntoString(" .. ");
			if (step) text << ", Interval:" << literal(step->value);
			return text;
		}
		if (node.path == "control.pma" || node.path == "control.pma_unscaled")
		{
			if (p.key != "Add" && p.key != "Multiply") return {};
			const auto* row = node.parameter(p.key);
			if (!row || !row->hasValue || node.automated.contains(p.key)) return {};
			const auto v = row->value;
			if (row->range.rng.start != jmin(-1.0, v) || row->range.rng.end != jmax(1.0, v)) return {};
			if (!p.fields.empty() && (p.fields.size() != 2 || !GraphAST::find(p.fields, "Range")
			    || !GraphAST::find(p.fields, "Value") || row->range.inv || row->range.rng.skew != 1)) return {};
			return String(p.key == "Add" ? "+= " : "*= ") + literal(v);
		}
		if (p.key != "Value" || !p.fields.empty() || !p.value.isDouble()) return {};
		if (node.path == "math.add") return "+= " + literal(p.value);
		if (node.path == "math.sub") return "-= " + literal(p.value);
		if (node.path == "math.mul") return "*= " + literal(p.value);
		if (node.path == "math.div" && (double)p.value > 0) return "/= " + literal(p.value);
		return {};
	}

	// A PMA can only be abbreviated if re-inferring the entire chain preserves its clipping behaviour.
	bool canCompactOperators(const GraphAST& ast) const
	{
		auto trial = ast;
		auto& group = trial.graph.children.front();
		bool any = false;
		for (auto& node : group.children)
		{
			if (node.path != "control.pma" && node.path != "control.pma_unscaled") continue;
			if (compact(node).isEmpty()) continue;
			any = node.inferScaling = true;
			node.path = "control.pma";
		}
		if (!any) return false;
		try { OperatorScaling(catalogue).resolve(trial); }
		catch (const TokenLocation::Error&) { return false; }
		const auto& original = ast.graph.children.front().children;
		for (size_t i = 0; i < original.size(); ++i)
			if (group.children[i].path != original[i].path) return false;
		return true;
	}

	// Only fold a generated offline prefix when all stages are reached once in placement order.
	void inlineControls(GraphAST& ast) const
	{
		const auto& children = ast.graph.children;
		if (children.size() < 2 || children.front().path != "container.offline") return;
		const auto& group = children.front();
		if (group.explicitId || !group.properties.empty()) return;
		const auto& nodes = group.children;
		const bool compactPma = canCompactOperators(ast);
		size_t next = 0;
		auto fold = [&](auto& self, GraphAST::Outputs& outputs) -> bool
		{
			for (auto& slot : outputs)
				for (auto& stage : slot)
				{
					if (next == nodes.size() || nodes[next].id != stage.path) continue;
					const auto& node = nodes[next++];
					const auto* record = catalogue.find(node.path);
					if (!record || !record->canAutoPlace() || !node.children.empty() || stage.parameter != "Value")
						return false;
					stage.reference = false;
					const auto text = compact(node);
					if (text.isNotEmpty() && (compactPma || !node.path.startsWith("control.pma")))
					{
						stage.transform = std::make_shared<GraphAST::Transform>();
						stage.transform->body.content = text;
					}
					else stage.properties = node.properties;
					stage.properties.push_back({ "ID", node.id });
					stage.path = node.path;
					stage.parameter.clear();
					stage.next = node.outputs;
					if (!self(self, stage.next)) return false;
				}
			return true;
		};
		auto candidate = ast;
		for (auto& row : candidate.rows)
		{
			if (row.kind != GraphAST::Row::Parameter) continue;
			const auto before = next;
			if (!fold(fold, row.outputs)) return;
			if (before != next) row.matchRange = false;
		}
		for (size_t i = 1; i < children.size(); ++i)
			if (!fold(fold, candidate.graph.children[i].outputs)) return;
		if (next != nodes.size()) return;
		candidate.graph.children.erase(candidate.graph.children.begin());
		ast = std::move(candidate);
	}

	void simplifyTarget(GraphAST::Expression& node, const GraphAST::Row& row, const metadata::Parameter& parameter)
	{
		const auto& info = parameter.info;
		const auto original = info.toRange();
		const auto& r = row.range.rng;
		GraphAST::Property prop;
		prop.key = NetworkHelpers::spelling(row.name);
		if (r.start != original.rng.start || r.end != original.rng.end || r.skew != original.rng.skew
		    || row.range.inv != original.inv)
		{
			Array<var> values;
			values.add(row.range.inv ? r.end : r.start);
			if (r.skew != 1) values.add(r.convertFrom0to1(0.5));
			values.add(row.range.inv ? r.start : r.end);
			prop.fields.push_back({ "Range", var(values) });
		}
		if (r.interval != original.rng.interval) prop.fields.push_back({ "Interval", r.interval });
		if (row.unit.isNotEmpty() && NetworkHelpers::converter(row.unit)
		    != parameter::pod::getTextValueConverterNames()[(int)info.textConverter])
			prop.fields.push_back({ "Unit", row.unit, 0, GraphAST::Property::Symbol });
		if (row.defaultValue != info.defaultValue) prop.fields.push_back({ "DefaultValue", row.defaultValue });
		if (row.hasValue && (row.value != row.defaultValue || node.automated.contains(row.name)))
		{
			if (prop.fields.empty()) prop.value = row.value;
			else prop.fields.push_back({ "Value", row.value });
		}
		if (parameter.hasIndexedChoices())
		{
			auto preferLabel = [&](GraphAST::Property& field)
			{
				if (field.value.isVoid()) return;
				const double value = field.value;
				if (!(value >= 0 && value < parameter.names.size()) || value != (int)value) return;
				auto symbol = metadata::Choices::symbol(parameter.names, (int)value);
				if (symbol.isEmpty()) return;
				field.kind = GraphAST::Property::Symbol;
				field.value = symbol;
			};
			preferLabel(prop);
			for (auto& f : prop.fields) if (f.key == "Value" || f.key == "DefaultValue") preferLabel(f);
		}
		if (!prop.fields.empty() || !prop.value.isVoid()) node.properties.push_back(std::move(prop));
	}

	void simplifyNode(GraphAST::Expression& node, bool root)
	{
		if (!root)
		{
			// Network-only input has no authoring provenance. Keep any non-reproducible identity.
			auto trial = ids;
			if (!referenced.contains(node.id) && trial.allocate(node.stem()) == node.id)
			{
				ids = std::move(trial);
				node.explicitId = false;
			}
			else ids.reserved.add(node.id);
		}

		const auto* record = catalogue.find(node.path);
		auto redundant = [&](const GraphAST::Property& p)
		{
			if (p.key == "Name") return node.id == p.value.toString();
			if (record && record->outputCountProperty.isNotEmpty() && p.key == record->outputCountProperty)
				return !node.outputs.empty() && (int)p.value == (int)node.outputs.size();
			return false;
		};
		auto& list = node.properties;
		list.erase(std::remove_if(list.begin(), list.end(), redundant), list.end());
		if (record)
			for (auto& p : list)
				if (auto property = record->findProperty(p.key))
				{
					const auto& choices = property->choices;
					auto symbol = metadata::Choices::symbol(choices, choices.indexOf(p.value.toString()));
					if (symbol.isEmpty()) continue;
					p.kind = GraphAST::Property::Symbol;
					p.value = symbol;
				}
		for (const auto& row : node.parameters)
		{
			if (record && record->oversampling.enabled() && row.name == "Factor")
			{
				const bool automated = node.automated.contains(row.name);
				if (row.value < 0 || row.value > record->oversampling.fixedFactories.size() || row.value != (int)row.value)
					errors.push_back({ 0, "Invalid oversampling exponent" });
				else if (row.hasValue) list.push_back({ "Factor", 1 << (int)row.value });
				if (!automated) list.push_back({ "Dynamic", true });
			}
			else if (auto p = record ? record->findParameter(row.name) : nullptr) simplifyTarget(node, row, *p);
			else errors.push_back({ 0, "Unknown parameter " + node.path + "." + row.name });
		}
		if (!node.explicitId && node.path.startsWith("math."))
		{
			auto text = compact(node);
			if (text.isNotEmpty())
			{
				node.transform = std::make_shared<GraphAST::Transform>();
				node.transform->body.content = text;
				list.clear();
			}
		}
		for (auto& child : node.children) simplifyNode(child, false);
	}

	// Keep distinct, addressable compositions readable without guessing prototype reuse.
	static void extractInstances(GraphAST& ast, GraphAST::Expression& node)
	{
		for (auto& child : node.children) extractInstances(ast, child);
		if (node.children.empty() || !node.explicitId) return;
		const auto id = node.id;
		if (NetworkHelpers::serial("container." + id) || id == "oversample" || id == "frame"
		    || id == "fix_block" || id == "empty") return;

		node.explicitId = false;
		ast.declarations.emplace(id, GraphAST::Declaration{ true, 0, std::move(node) });
		node = GraphAST::Expression{};
		node.path = id;
	}

	std::vector<GraphAST::Row*> nested;
	StringArray referenced;
	std::map<String, const GraphAST::Expression*> instances;
	IdAllocator ids;
	const metadata::Catalogue& catalogue;
};

} // namespace dsl
} // namespace scriptnode
