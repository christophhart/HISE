namespace scriptnode
{
namespace dsl
{

/** Only discard information reproducible by the pilot writer. Keep every container and its order. */
struct Simplifier : public PassBase
{
	explicit Simplifier(const metadata::Catalogue& records, bool snapshot = false)
		: catalogue(records), omitDefaults(snapshot) {}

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
		for (auto& entry : instances) simplifyControl(*entry.second);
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

	bool canMatch(const GraphAST::Row& row, const GraphAST::Outputs& outputs, bool allowOverrides) const
	{
		if (outputs.size() != 1 || outputs.front().empty()) return false;
		for (const auto& stage : outputs.front())
		{
			auto it = instances.find(stage.path);
			if (it == instances.end()) return false;
			const auto* target = it->second->parameter(stage.parameter);
			if (!target || !(target->range == row.range)) return false;
			if (row.unit != target->unit && (!allowOverrides || row.unit.isEmpty())) return false;
			const auto& r = target->range.rng;
			if (!allowOverrides && jlimit(r.start, r.end, target->defaultValue) != row.defaultValue) return false;
			if (stage.parameter == "Factor" && it->second->xmlFactory.isNotEmpty())
			{
				if (row.displayLabels.isEmpty()) return false;
			}
			else if (row.displayLabels != target->displayLabels) return false;
		}
		return true;
	}

	void simplifyParameter(GraphAST::Row& row) const
	{
		if (!canMatch(row, row.outputs, true)) return;
		const auto& slot = row.outputs.front();
		if (slot.size() == 1 && instances.at(slot.front().path)->path == "control.unscaler"
		    && RangeHelpers::isIdentity(row.range) && row.displayLabels.isEmpty()) return;
		row.matchRange = true;
		row.inheritDefault = omitDefaults && canMatch(row, row.outputs, false);
		for (auto& stage : row.outputs.front()) stage.matchInput = true;
	}

	// XML has no arrow provenance. Only infer a control match if it saves explicit metadata,
	// reproduces every inherited field and cannot turn an ordinary feedback loop into a matching cycle.
	void simplifyControl(GraphAST::Expression& node)
	{
		if (node.path == "control.normaliser" || node.outputs.empty()) return;
		auto* input = node.parameter("Value");
		const auto* record = catalogue.find(node.path);
		const auto* factory = record ? record->findParameter("Value") : nullptr;
		if (!input || !factory || (input->range == factory->info.toRange() && input->displayLabels.isEmpty())) return;
		if (!canMatch(*input, node.outputs, false)) return;
		StringArray visited;
		auto reachesSource = [&](auto& self, const GraphAST::Expression& current) -> bool
		{
			if (!visited.addIfNotAlreadyThere(current.id)) return false;
			for (const auto& slot : current.outputs)
				for (const auto& stage : slot)
					if (stage.parameter == "Value" && (&current == &node || stage.matchInput))
						if (stage.path == node.id || self(self, *instances.at(stage.path))) return true;
			return false;
		};
		if (reachesSource(reachesSource, node)) return;
		input->matchRange = true;
		for (auto& stage : node.outputs.front()) stage.matchInput = true;
	}

	// Reconstruct only single primitives. Keep all extra configuration in explicit node form.
	static String compact(const GraphAST::Expression& node)
	{
		if (node.path == "control.minmax2norm" && node.automated.size() == 1 && node.automated.contains("Value"))
		{
			const auto* low = node.parameter("Minimum");
			const auto* high = node.parameter("Maximum");
			const auto* step = node.parameter("Step");
			const auto* skew = node.parameter("Skew");
			const auto* polarity = node.parameter("Polarity");
			if (!low || !high || !step || !skew || !polarity || low->value >= high->value) return {};
			const double lo = low->value, hi = high->value;
			for (const auto& p : node.properties)
			{
				if (p.key == "Minimum" || p.key == "Maximum" || p.key == "Step")
				{
					const auto* param = node.parameter(p.key);
					const auto& r = param->range.rng;
					if (param->range.inv || r.skew != 1 || r.interval != 0 || param->unit.isNotEmpty()) return {};
					if (r.start != (param == step ? 0.0 : jmin(0.0, lo)) || r.end != jmax(1.0, param == step ? step->value : hi))
						return {};
					if (param->defaultValue != (param == high ? 1.0 : 0.0)) return {};
				}
				else if ((p.key != "Polarity" && p.key != "Skew") || !p.fields.empty()) return {};
			}
			if (!(low->range == high->range) || step->value < 0 || skew->value != 1.0) return {};
			if (polarity->value != 0 && polarity->value != 1) return {};
			auto text = JSON::toString(var(polarity->value ? hi : lo), true, 17) + " .. "
			          + JSON::toString(var(polarity->value ? lo : hi), true, 17);
			if (step->value > 0) text << ", Interval:" << JSON::toString(var(step->value), true, 17);
			return text;
		}
		// Reconstruct arithmetic shorthand only when its presentation survives re-expansion.
		const auto* name = GraphAST::find(node.properties, "Name");
		const auto* folded = GraphAST::find(node.properties, "Folded");
		const bool decorated = name && folded && node.properties.size() == 3;
		if (!decorated && node.properties.size() != 1) return {};
		const auto operand = std::find_if(node.properties.begin(), node.properties.end(),
			[](const auto& prop) { return prop.key != "Name" && prop.key != "Folded"; });
		if (operand == node.properties.end()) return {};
		const auto& p = *operand;
		auto literal = [](const var& v) { return JSON::toString(v, true, 17); };
		if (node.path == "math.expr" || node.path == "control.cable_expr")
		{
			auto text = p.value.toString();
			if (decorated || p.key != "Code" || text.trim() != text || text.containsAnyOf("{};\r\n")
			    || text.contains("..") || text.contains("//") || text.substring(0, 2).endsWithChar('=')) return {};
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
		if (!decorated || !(bool)folded->value || p.key != "Value" || !p.fields.empty() || !p.value.isDouble())
			return {};
		String symbol;
		if (node.path == "math.add") symbol = "+";
		else if (node.path == "math.sub") symbol = "-";
		else if (node.path == "math.mul") symbol = "*";
		else if (node.path == "math.div" && (double)p.value > 0) symbol = "/";
		else return {};
		if (name->value.toString() != symbol + String((double)p.value)) return {};
		return symbol + "= " + literal(p.value);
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
		IdAllocator adapters;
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
						// Inline controls keep their generated ID, so preserve the title and fold state explicitly.
						for (const auto& p : node.properties)
							if (p.key == "Name" || p.key == "Folded") stage.properties.push_back(p);
					}
					else stage.properties = node.properties;
					if (node.path != "control.unscaler" || adapters.allocate("unscaler") != node.id
					    || !node.properties.empty() || node.outputs.size() != 1 || node.outputs.front().empty())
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
			if (!fold(fold, row.outputs)) return;
		}
		for (size_t i = 1; i < children.size(); ++i)
			if (!fold(fold, candidate.graph.children[i].outputs)) return;
		if (next != nodes.size()) return;
		candidate.graph.children.erase(candidate.graph.children.begin());
		ast = std::move(candidate);
	}

	// XML can spell a float as either a short decimal or its expanded double representation.
	// Compare at factory precision only for float defaults, never with a fixed absolute tolerance.
	bool matchesDefault(double value, double baseline) const
	{
		if (value == baseline) return true;
		if (!omitDefaults || !std::isfinite(value) || !std::isfinite(baseline)) return false;
		if (baseline != 0.0 && (double)(float)baseline == baseline && (float)value == (float)baseline) return true;
		return std::abs(value - baseline) <= std::abs(baseline) * 8.0 * std::numeric_limits<double>::epsilon();
	}

	void simplifyTarget(GraphAST::Expression& node, const GraphAST::Row& row, const metadata::Parameter& parameter)
	{
		const auto& info = parameter.info;
		GraphAST::Row baseline;
		NetworkHelpers::factoryInput(node, info, baseline);
		const auto& original = row.matchRange ? row.range : baseline.range;
		const auto& r = row.range.rng;
		GraphAST::Property prop;
		prop.key = NetworkHelpers::spelling(row.name);
		if (!matchesDefault(r.start, original.rng.start) || !matchesDefault(r.end, original.rng.end)
		    || !matchesDefault(r.skew, original.rng.skew) || row.range.inv != original.inv)
		{
			Array<var> values;
			values.add(row.range.inv ? r.end : r.start);
			if (r.skew != 1) values.add(r.convertFrom0to1(0.5));
			values.add(row.range.inv ? r.start : r.end);
			prop.fields.push_back({ "Range", var(values) });
		}
		if (!matchesDefault(r.interval, original.rng.interval)) prop.fields.push_back({ "Interval", r.interval });
		if (!row.matchRange && row.unit.isNotEmpty() && row.unit != baseline.unit)
			prop.fields.push_back({ "Unit", row.unit, 0, GraphAST::Property::Symbol });
		const bool factoryDefault = !row.matchRange && matchesDefault(row.defaultValue, info.defaultValue);
		if (!row.matchRange && !factoryDefault) prop.fields.push_back({ "DefaultValue", row.defaultValue });
		const bool atDefault = factoryDefault ? matchesDefault(row.value, info.defaultValue) : row.value == row.defaultValue;
		if (row.hasValue && (!atDefault || node.automated.contains(row.name)))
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
			if (!record) return false;
			if (p.key == record->outputCountProperty && !node.outputs.empty())
				return (int)p.value == (int)node.outputs.size();
			const auto* property = omitDefaults ? record->findProperty(p.key) : nullptr;
			if (!property || property->defaultValue.isVoid()) return false;
			const auto& baseline = property->defaultValue;
			if (!baseline.isDouble()) return p.value.toString() == baseline.toString();
			if (!p.value.isString()) return matchesDefault(p.value, baseline);
			const auto text = p.value.toString();
			auto cursor = text.getCharPointer();
			const auto number = CharacterFunctions::readDoubleValue(cursor);
			return text.isNotEmpty() && cursor.isEmpty() && matchesDefault(number, baseline);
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
		node.instanceReference = true;
	}

	std::vector<GraphAST::Row*> nested;
	StringArray referenced;
	std::map<String, GraphAST::Expression*> instances;
	IdAllocator ids;
	const metadata::Catalogue& catalogue;
	const bool omitDefaults;
};

} // namespace dsl
} // namespace scriptnode
