namespace scriptnode
{
namespace dsl
{

// Run after placement and ID allocation. No structural mutations while endpoint pointers are live.
struct Linker
{
	using Node = GraphAST::Expression;
	using Outputs = GraphAST::Outputs;
	using Stage = GraphAST::Stage;
	using Row = GraphAST::Row;
	using Data = NetworkHelpers::Data;

	Linker(const metadata::Catalogue& records, const std::vector<GraphAST::Scope>& namespaces,
	       GraphAST::Trace& trace) : catalogue(records), scopes(namespaces), activeTrace(trace) {}

	GraphAST::Trace& activeTrace;

	struct Tap
	{
		std::vector<Stage>* slot;
		Stage stage;
		String placementId;
	};

	String placementId(int scope, const Node& source) const
	{
		// Inline controls may be relocated to an offline chain. Follow the authored scope,
		// not the physical parent, and use the allocated ID (including any collision suffix).
		for (int s = scope; s > 0; s = scopes[s].parent)
		{
			const auto& owner = scopes[s];
			if (owner.name.isEmpty()) continue;
			auto it = symbols.find({ owner.parent, owner.name });
			if (it != symbols.end() && it->second.size() == 1) return it->second.front()->id;
		}
		return source.id;
	}

	// Slot addresses remain stable after binding. Keep taps out of scaling and unit inference.
	void detach(Outputs& outputs, const Node& source, std::vector<Tap>& taps) const
	{
		for (auto& slot : outputs)
			for (auto it = slot.begin(); it != slot.end();)
			{
				if (!it->probe) { ++it; continue; }
				const auto id = placementId(it->scope, source);
				taps.push_back({ &slot, std::move(*it), id });
				it = slot.erase(it);
			}
	}

	void detach(Node& node, std::vector<Tap>& taps) const
	{
		detach(node.outputs, node, taps);
		for (auto& row : node.rows) detach(row.outputs, node, taps);
		for (auto& child : node.children) detach(child, taps);
	}

	void link(GraphAST& ast, ModelBuilder* analysis, std::vector<Tap>& taps)
	{
		bypass.unscaled = true;
		Data::forEachType([&](auto type)
		{
			if (auto count = GraphAST::find(ast.properties, Data::getNumIdentifier(type).toString()))
			{
				const auto& v = count->value;
				if (!(v.isInt() || v.isInt64()) || (int64)v < 0 || (int64)v > 0x7fffffff)
					fail(count->offset, "Expected non-negative integer " + count->key);
			}
		});
		index(ast.graph);
		// Resolve help against placed nodes before a partially typed cable can abort binding.
		if (analysis)
			analysis->interfaces(ast, catalogue, [&](const Stage& stage, String& parameter) -> const Node*
			{
				String name;
				try { return &lookupInput(stage, name, parameter); }
				catch (const TokenLocation::Error&) { return nullptr; } // bindInput owns diagnostics.
			});
		for (auto& source : pending) connect(*source.first, std::move(source.second));
		// Bind every declaration before following matching edges, including cross-scope connections.
		bindChildren(ast.graph, ast);
		bindRows(ast.rows, ast, ast.graph);
		for (auto* row : parameters) resolveMatch(*row);
		// A directly exported leaf exposes its actual, resolved inputs. Audio chains have no implicit inputs.
		if (ast.directExport && ast.graph.children.size() == 1)
		{
			auto& leaf = ast.graph.children.front();
			for (const auto& input : leaf.parameters)
			{
				if (!leaf.automated.addIfNotAlreadyThere(input.name)) continue;
				auto& row = ast.rows.emplace_back(input);
				row.outputs.clear();
				auto& target = row.outputs.emplace_back().emplace_back();
				target.path = leaf.id;
				target.parameter = input.name;
				target.offset = input.offset;
			}
		}
		detach(ast.graph, taps);
		for (auto& row : ast.rows) detach(row.outputs, ast.graph, taps);
		if (hasArithmetic) OperatorScaling(catalogue).resolve(ast);
		specialize(ast.graph);
	}

	void bindChildren(Node& node, const GraphAST& ast)
	{
		for (auto& child : node.children) bindChildren(child, ast);
		bindRows(node.rows, ast, node);
	}

	void bindRows(std::vector<Row>& rows, const GraphAST& ast, const Node& owner)
	{
		StringArray names;
		for (const auto& param : owner.parameters) names.add(param.name);
		for (auto& row : rows)
		{
			activeTrace = row.trace;
			if (row.kind == Row::Connection)
				wire(row, row.scope);
			else if (row.kind == Row::External)
				bindData(ast, row);
			else
			{
				if (!names.addIfNotAlreadyThere(NetworkHelpers::spelling(row.name)))
					fail(row.offset, "Duplicate parameter: " + row.name);
				registerParameter(row, owner.id, false);
				bindParameter(row);
			}
		}
	}

private:
	[[noreturn]] static void fail(int offset, const String& message)
	{
		throw TokenLocation::Error{ offset, message };
	}

	String parameterId(const metadata::Node* record, const String& key, int offset) const
	{
		if (!record || record->findParameter(key)) return key;
		String found;
		for (const auto& p : record->parameters)
		{
			const auto id = p.info.getId();
			if (NetworkHelpers::spelling(id) != key) continue;
			if (found.isNotEmpty()) fail(offset, "Ambiguous parameter: " + key);
			found = id;
		}
		return found.isEmpty() ? key : found;
	}

	// Select the physical factory only after every cable, including outer-scope automation, is bound.
	void specialize(Node& node) const
	{
		for (auto& child : node.children) specialize(child);
		const auto* record = catalogue.find(node.path);
		if (!record || !record->oversampling.enabled()) return;
		const auto& os = record->oversampling;
		const auto* flag = GraphAST::find(node.properties, "Dynamic");
		const auto* factor = node.parameter("Factor");
		const bool automated = node.automated.contains("Factor");
		if (flag && !flag->value.isBool()) fail(flag->offset, "Dynamic expects a boolean");
		if (flag && !(bool)flag->value && automated) fail(flag->offset, "Automated Factor requires dynamic oversampling");
		const bool dynamic = automated || (flag && (bool)flag->value);
		if (!dynamic && factor->value == 0) fail(factor->offset, "Factor 1 requires dynamic oversampling");
		const int argument = dynamic ? 0 : os.multiplier(factor->value);
		if (auto r = catalogue.resolveGraphFactory(*record, argument, node.xmlFactory); r.failed())
			fail(node.offset, r.getErrorMessage());
	}

	void resolveParameters(Node& node) const
	{
		const auto* record = catalogue.find(node.path);
		for (auto& p : node.properties)
		{
			p.key = parameterId(record, p.key, p.offset);
			if (record)
			{
				if (record->oversampling.enabled() && p.key == "Factor")
				{
					const auto& v = p.value;
					int exponent = v.isInt() || v.isInt64() ? record->oversampling.exponent((int64)v) : -1;
					if (exponent < 0) fail(p.offset, "Expected oversampling Factor 2, 4, 8 or 16 (1 if dynamic)");
					p.value = exponent;
					continue;
				}
				if (auto property = record->findProperty(p.key))
					if (auto r = catalogue.resolveGraphProperty(*record, *property, p.value); r.failed())
						fail(p.offset, r.getErrorMessage());
				if (auto parameter = record->findParameter(p.key); parameter && parameter->hasIndexedChoices())
				{
					auto resolveLabel = [&](GraphAST::Property& field)
					{
						if (!field.value.isString()) return;
						auto i = metadata::Choices::index(parameter->names, field.value.toString());
						if (i < 0) fail(field.offset, "Invalid choice for " + p.key + ": " + field.value.toString());
						field.value = i;
					};
					if (p.fields.empty()) resolveLabel(p);
					for (auto& f : p.fields) if (f.key == "Value" || f.key == "DefaultValue") resolveLabel(f);
				}
			}
			if (!p.fields.empty() && (!record || !record->findParameter(p.key)))
				fail(p.offset, "Unknown parameter " + node.path + "." + p.key);
			if (NetworkHelpers::propertyTarget(catalogue, record, p.key) == NetworkHelpers::PropertyTarget::Unsupported)
				fail(p.offset, "Unsupported property " + p.key + " on " + node.path);
		}
		if (!record) return;
		if (record->kind == metadata::Node::Wrapper && !record->oversampling.enabled())
		{
			const auto key = catalogue.getGraphArgumentName(*record);
			const auto* p = GraphAST::find(node.properties, key);
			if (auto r = catalogue.resolveGraphFactory(*record, p ? p->value : var(), node.xmlFactory); r.failed())
				fail(node.offset, r.getErrorMessage());
		}
		if (!record->conversions.empty())
		{
			const auto* mode = GraphAST::find(node.properties, "Mode");
			const auto name = mode ? mode->value.toString() : record->findProperty("Mode")->defaultValue.toString();
			if (auto* conversion = record->conversion(name))
			{
				node.inputUnit = conversion->input;
				node.outputUnit = conversion->output;
			}
		}
		for (const auto& parameter : record->parameters)
		{
			const auto& info = parameter.info;
			auto& row = node.parameters.emplace_back();
			row.trace = node.trace;
			NetworkHelpers::factoryInput(node, info, row);
			row.nativeUnit = parameter.unit;
			if (row.name == "Value" && node.inputUnit != metadata::Unit::None) row.nativeUnit = node.inputUnit;
			if (record->oversampling.enabled() && row.name == "Factor")
				row.displayLabels = parameter.names;
			row.unscaled = parameter.unscaled;
			row.defaultValue = row.value = info.defaultValue;
			if (const auto* p = GraphAST::find(node.properties, row.name))
			{
				row.offset = p->offset;
				if (p->fields.empty())
				{
					row.hasValue = true;
					row.value = number(p->value, p->offset);
				}
				else row.properties = p->fields;
			}
		}
	}

	void index(Node& node)
	{
		activeTrace = node.trace;
		hasArithmetic |= node.inferScaling;
		resolveParameters(node);
		for (auto& row : node.parameters) registerParameter(row, node.id, true);
		if (node.internalKey.isNotEmpty()) internal[node.internalKey] = &node;
		if (node.explicitId)
		{
			String name = node.logicalId;
			for (int scope = node.scope; scope >= 0; scope = scopes[scope].parent)
			{
				symbols[{ scope, name }].push_back(&node);
				if (scopes[scope].name.isNotEmpty()) name = scopes[scope].name + "." + name;
			}
		}
		if (!node.outputs.empty())
		{
			pending.emplace_back(&node, std::move(node.outputs));
			node.outputs.clear();
		}
		for (auto& child : node.children) index(child);
	}

	auto findSymbol(int scope, const String& name) const
	{
		auto it = symbols.find({ scope, name });
		while (it == symbols.end() && scopes[scope].caller >= 0)
		{
			scope = scopes[scope].caller;
			it = symbols.find({ scope, name });
		}
		return it;
	}

	Node& resolve(int scope, const String& name, int offset) const
	{
		if (auto it = internal.find(name); it != internal.end()) return *it->second;
		auto it = findSymbol(scope, name);
		if (it == symbols.end()) fail(offset, "Unknown instance @" + name);
		if (it->second.size() != 1) fail(offset, "Ambiguous @" + name + "; name the prototype instances");
		return *it->second.front();
	}

	void wire(Row& row, int scope)
	{
		if (symbols.count({ scope, row.name }) || !row.name.containsChar('.'))
			return connect(resolve(scope, row.name, row.offset), std::move(row.outputs));
		auto& source = resolve(scope, row.name.upToLastOccurrenceOf(".", false, false), row.offset);
		const auto label = row.name.fromLastOccurrenceOf(".", false, false);
		const auto* record = catalogue.find(source.path);
		const auto index = record ? record->outputNames.indexOf(label) : -1;
		if (index < 0) fail(row.offset, "Unknown modulation output @" + row.name);
		if (row.outputs.size() != 1 || row.outputs.front().empty()) fail(row.offset, "Expected one named output");
		Outputs slots(record->outputNames.size());
		slots[index] = std::move(row.outputs.front());
		connect(source, std::move(slots));
	}

	void connect(Node& source, Outputs outputs)
	{
		activeTrace = source.trace;
		const auto* record = catalogue.find(source.path);
		const bool send = source.path == "routing.send";
		if (!send && !(record && record->modulationOutput))
			fail(source.offset, source.path + " has no cable output");
		if (record && record->outputCountProperty.isNotEmpty())
		{
			const auto& key = record->outputCountProperty;
			if (!source.outputs.empty()) fail(source.offset, "Duplicate output group on " + source.path);
			var count = (int)outputs.size();
			if (auto r = record->findProperty(key)->resolve(count); r.failed()) fail(source.offset, r.getErrorMessage());
			if (auto p = GraphAST::find(source.properties, key))
				if ((int64)p->value != (int64)outputs.size()) fail(p->offset, key + " does not match the output group");
			GraphAST::set(source.properties, { key, count });
		}
		else if (record && !record->outputNames.isEmpty())
		{
			if ((int)outputs.size() != record->outputNames.size())
				fail(source.offset, "Wrong number of outputs on " + source.path);
		}
		else if (outputs.size() != 1 || outputs.front().empty())
			fail(source.offset, source.path + " requires one non-empty output");

		for (auto& slot : outputs)
			for (auto& stage : slot)
			{
				if (stage.probe) continue;
				if (stage.matchInput)
				{
					if (source.path == "control.normaliser")
						fail(stage.offset, "A normaliser cannot have an outgoing <=>");
					auto* input = source.parameter("Value");
					if (send || !input) fail(stage.offset, "<=> requires a Value input on " + source.path);
					addMatch(*input, bindInput(stage), stage.offset);
				}
				else if (send)
				{
					auto& receiver = resolve(stage.scope, stage.path, stage.offset);
					if (receiver.path != "routing.receive" || !stage.next.empty())
						fail(stage.offset, "Expected a routing.receive endpoint");
					if (!receivers.addIfNotAlreadyThere(receiver.id)) fail(stage.offset, "Receiver already connected");
					stage.path = receiver.id;
				}
				else bindInput(stage);
			}
		if (source.outputs.empty()) source.outputs = std::move(outputs);
		else for (size_t i = 0; i < outputs.size(); ++i)
			for (auto& stage : outputs[i]) source.outputs[i].push_back(std::move(stage));
	}

	Node& lookupInput(const Stage& stage, String& name, String& parameter) const
	{
		if (stage.requiredNode.isNotEmpty() && findSymbol(stage.scope, stage.requiredNode) == symbols.end())
			fail(stage.offset, "Member access requires a node reference: @" + stage.requiredNode);
		name = stage.path;
		parameter = "Value";
		if (stage.requiredNode.isNotEmpty() || (name.containsChar('.') && findSymbol(stage.scope, name) == symbols.end()))
		{
			parameter = name.fromLastOccurrenceOf(".", false, false);
			name = name.upToLastOccurrenceOf(".", false, false);
		}
		auto& target = resolve(stage.scope, name, stage.offset);
		if (!target.parameter(parameter))
			for (const auto& row : target.rows)
				if (row.kind == Row::Parameter && NetworkHelpers::spelling(row.name) == parameter)
					parameter = row.name;
		parameter = parameterId(catalogue.find(target.path), parameter, stage.offset);
		return target;
	}

	Row& bindInput(Stage& stage)
	{
		activeTrace = stage.trace;
		String name;
		auto& target = lookupInput(stage, name, stage.parameter);
		auto* param = target.parameter(stage.parameter);
		if (!param && stage.parameter == "Bypassed")
		{
			if (!stage.next.empty()) fail(stage.offset, "Bypassed is a terminal target");
			param = &bypass;
		}
		const auto endpoint = "@" + name + "." + stage.parameter;
		if (!param) fail(stage.offset, "Unknown parameter " + endpoint);
		if (!target.automated.addIfNotAlreadyThere(stage.parameter)) fail(stage.offset, "Already connected: " + endpoint);
		stage.path = target.id;
		if (!stage.next.empty()) connect(target, std::move(stage.next));
		return *param;
	}

	static double number(const var& v, int offset)
	{
		if (!(v.isInt() || v.isInt64() || v.isDouble()) || !std::isfinite((double)v))
			fail(offset, "Expected a finite number");
		return (double)v;
	}

	void bindParameter(Row& row)
	{
		row.range = InvertableParameterRange(0, 1);
		if (!row.outputs.empty())
		{
			if (row.outputs.size() != 1 || row.outputs.front().empty())
				fail(row.offset, "A public parameter has one output");
			for (auto& stage : row.outputs.front())
			{
				if (stage.probe) continue;
				auto& target = bindInput(stage);
				if (stage.matchInput) addMatch(row, target, stage.offset);
			}
		}
	}

	struct Binding
	{
		String path;
		bool factory = false, resolved = false;
		std::vector<std::pair<Row*, int>> targets;
	};

	std::map<Row*, Binding> bindings;
	std::vector<Row*> parameters, visiting;

	void registerParameter(Row& row, const String& owner, bool factory)
	{
		auto& binding = bindings[&row];
		binding.path = "@" + owner + "." + row.name;
		binding.factory = factory;
		parameters.push_back(&row);
	}

	void addMatch(Row& source, Row& target, int offset)
	{
		if (&target == &bypass) fail(offset, "Cannot match virtual Bypassed input");
		bindings[&source].targets.emplace_back(&target, offset);
	}

	void resolveMatch(Row& row)
	{
		activeTrace = row.trace;
		auto& binding = bindings.at(&row);
		if (binding.resolved) return;
		visiting.push_back(&row);
		for (const auto& edge : binding.targets)
		{
			auto& target = *edge.first;
			const int offset = edge.second;
			auto cycle = std::find(visiting.begin(), visiting.end(), &target);
			if (cycle != visiting.end())
			{
				StringArray path;
				for (; cycle != visiting.end(); ++cycle) path.add(bindings.at(*cycle).path);
				path.add(bindings.at(&target).path);
				fail(offset, "Matching cycle: " + path.joinIntoString(" <=> "));
			}
			resolveMatch(target);
			const auto& r = target.range.rng;
			const auto value = jlimit(r.start, r.end, target.defaultValue);
			if (!row.matchRange)
			{
				row.matchRange = true;
				row.range = target.range;
				row.defaultValue = value;
				row.displayLabels = target.displayLabels;
				row.unit = target.unit;
				if (binding.factory && row.nativeUnit == metadata::Unit::None) row.nativeUnit = target.nativeUnit;
			}
			else if (!RangeHelpers::equalsWithError(row.range, target.range, 1.0e-7))
				fail(offset, "Incompatible target ranges");
			else if (row.displayLabels != target.displayLabels)
				fail(offset, "Incompatible target display labels");
			else if (row.defaultValue != value && !GraphAST::find(row.properties, "DefaultValue"))
				fail(offset, "Specify DefaultValue for different target defaults");
			else if (row.unit != target.unit && !GraphAST::find(row.properties, "Unit"))
				fail(offset, "Specify Unit for different target units");
		}
		if (!binding.factory || !row.properties.empty() || row.matchRange) applyFields(row, binding.factory);
		visiting.pop_back();
		binding.resolved = true;
	}

public:
	static void applyFields(Row& row, bool existing)
	{
		const auto* defaults = GraphAST::find(row.properties, "DefaultValue");
		const auto inherited = row.range;
		const auto inheritedDisplay = row.unit;
		auto& rng = row.range.rng;
		for (const auto& p : row.properties)
		{
			if (p.key == "DefaultValue" || p.key == "Value") continue;
			if (p.key == "Unit")
			{
				if (!row.displayLabels.isEmpty()) fail(p.offset, "Cannot override matched display labels");
				row.unit = p.value.toString();
				const auto unit = metadata::parseUnit(row.unit);
				if ((int)unit <= 0) fail(p.offset, "Unknown unit: " + row.unit);
				if (!existing || row.nativeUnit == metadata::Unit::None) row.nativeUnit = unit;
				if (NetworkHelpers::converter(row.unit).isEmpty())
					row.unit = inheritedDisplay;
				continue;
			}
			if (p.key == "Range")
			{
				auto values = p.value.getArray();
				if (!values || (values->size() != 2 && values->size() != 3)) fail(p.offset, "Expected two or three bounds");
				rng.start = number(values->getFirst(), p.offset);
				rng.end = number(values->getLast(), p.offset);
				if (rng.start == rng.end) fail(p.offset, "Expected distinct range bounds");
				rng.skew = 1.0;
				if (rng.start > rng.end)
				{
					if (GraphAST::find(row.properties, "Inverted"))
						fail(p.offset, "Descending Range already specifies inversion");
					std::swap(rng.start, rng.end);
					row.range.inv = true;
				}
				else if (!GraphAST::find(row.properties, "Inverted")) row.range.inv = false;
				if (values->size() == 3)
				{
					const auto mid = number((*values)[1], p.offset);
					if (mid <= rng.start || mid >= rng.end) fail(p.offset, "Midpoint outside range");
					rng.setSkewForCentre(mid);
				}
			}
			else if (p.key == "Inverted")
			{
				if (!p.value.isBool()) fail(p.offset, "Expected boolean Inverted");
				row.range.inv = (bool)p.value;
			}
			else if (p.key == "Interval")
			{
				rng.interval = number(p.value, p.offset);
				if (rng.interval < 0 || (!existing && !row.matchRange && rng.interval == 0))
					fail(p.offset, existing ? "Interval cannot be negative" : "Interval must be positive");
			}
			else fail(p.offset, "Unsupported parameter property: " + p.key);
			if (row.matchRange && !RangeHelpers::equalsWithError(inherited, row.range, 1.0e-7))
				fail(p.offset, "Conflicting matched range field: " + p.key);
		}
		if (row.matchRange) row.range = inherited;
		row.range.checkIfIdentity();
		if (!existing && !row.matchRange) row.defaultValue = rng.start;
		if (defaults) row.defaultValue = number(defaults->value, defaults->offset);
		const auto* value = GraphAST::find(row.properties, "Value");
		if (value)
		{
			row.hasValue = true;
			row.value = number(value->value, value->offset);
		}
		else if (!row.hasValue) row.value = row.defaultValue;
		// Narrowing a target range need not rewrite its factory default or locked scalar value.
		if ((!existing || defaults) && (row.defaultValue < rng.start || row.defaultValue > rng.end))
			fail(row.offset, "Parameter default outside range: " + row.name);
		if (!existing && (row.value < rng.start || row.value > rng.end))
			fail(row.offset, "Parameter value outside range: " + row.name);
	}

private:
	void bindData(const GraphAST& ast, Row& row)
	{
		const auto type = NetworkHelpers::dataType(row.name);
		if (type == Data::DataType::numDataTypes) fail(row.offset, "Unknown external type: " + row.name);
		const auto countKey = Data::getNumIdentifier(type).toString();
		const auto* count = GraphAST::find(ast.properties, countKey);
		if (!count || !(count->value.isInt() || count->value.isInt64()) || row.publicIndex >= (int64)count->value)
			fail(row.offset, "Public slot outside declared " + countKey);
		for (auto& target : row.outputs.front())
		{
			auto& node = resolve(row.scope, target.path, target.offset);
			const auto* record = catalogue.find(node.path);
			if (!record || !record->externalSlots.count(row.name)) fail(target.offset, node.path + " has no " + row.name);
			const int slots = record->externalSlots.at(row.name);
			if (target.localIndex < 0 && slots == 1) target.localIndex = 0;
			if (!isPositiveAndBelow(target.localIndex, slots)) fail(target.offset, "Expected a valid local slot index");
			target.path = node.id;
			const auto key = node.id + "." + row.name + "[" + String(target.localIndex) + "]";
			if (!owners.addIfNotAlreadyThere(key)) fail(target.offset, "External slot already bound: " + key);
		}
	}

	Row bypass; // Virtual target: no parameter record in the serialized node.
	const metadata::Catalogue& catalogue;
	const std::vector<GraphAST::Scope>& scopes;
	std::map<std::pair<int, String>, std::vector<Node*>> symbols;
	bool hasArithmetic = false;
	std::map<String, Node*> internal;
	std::vector<std::pair<Node*, Outputs>> pending;
	StringArray receivers, owners;
};

} // namespace dsl
} // namespace scriptnode
