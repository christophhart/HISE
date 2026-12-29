namespace scriptnode
{
namespace dsl
{

// Type facts are local to the linked graph. Never change slider formatting or DSP wiring here.
struct CableTypeResolver
{
	using Unit = metadata::Unit;
	using Node = GraphAST::Expression;
	using Stage = GraphAST::Stage;
	using Row = GraphAST::Row;
	using Support = metadata::Node::Support;
	using Finding = Compiler::Finding;
	struct Signal
	{
		Unit unit = Unit::None;
		bool normalised = false;
	};
	struct Edge
	{
		const Node* source;
		const Row* macro;
		const Stage* stage;
	};

	const metadata::Catalogue& catalogue;
	std::vector<Finding>& findings;
	std::map<String, const Node*> nodes;
	std::vector<Edge> edges;
	std::map<const Row*, Edge> incoming;
	std::map<const Node*, Signal> signals;
	std::map<const Row*, Unit> units;
	std::map<const Node*, Unit> groups;

	void collect(const GraphAST::Outputs& outputs, const Node* node, const Row* row)
	{
		for (const auto& slot : outputs)
			for (const auto& stage : slot)
				if (stage.parameter.isNotEmpty()) edges.push_back({ node, row, &stage });
	}

	void index(const Node& node, bool midi, bool blocked, bool mono, bool compile)
	{
		nodes[node.id] = &node;
		collect(node.outputs, &node, nullptr);
		for (const auto& row : node.rows)
			if (row.kind == Row::Parameter) collect(row.outputs, &node, &row);
		midi |= node.path == "container.midichain";
		blocked |= node.path == "container.no_midi";
		if (const auto* record = catalogue.find(node.path))
		{
			if (record->needsMidiParent && (blocked || (!midi && mono)))
			{
				Finding f{ Finding::MissingMidiParent, Finding::WrapMidiChain, node.offset };
				f.target = node.id;
				f.trace = node.trace;
				f.message = node.path + " needs a MIDI processing context.";
				if (!blocked) f.suggestion = "Wrap the node in container.midichain.";
				else f.action = Finding::NoAction;
				findings.push_back(f);
			}
			const bool required = record->compilation == Support::Yes;
			const auto* frozen = GraphAST::find(node.properties, "Frozen");
			const bool expression = node.path == "control.cable_expr" || node.path == "math.expr";
			const auto* code = GraphAST::find(node.properties, "Code");
			const bool live = !expression || (code && code->value.toString().isNotEmpty() && !(frozen && (bool)frozen->value));
			if (live && record->compilation != Support::Unknown && required != compile)
			{
				Finding f{ required ? Finding::CompilationRequired : Finding::CompilationForbidden,
				           Finding::SetCompilation, node.offset };
				f.target = node.id;
				f.trace = node.trace;
				f.argument = required ? "true" : "false";
				f.message = node.path + (required ? " requires compilation." : " forbids compilation.");
				f.suggestion = "Set AllowCompilation:" + f.argument + ".";
				findings.push_back(f);
			}
		}
		for (const auto& child : node.children) index(child, midi, blocked, mono, compile);
	}

	const Row* target(const Stage& s) const { return nodes.at(s.path)->parameter(s.parameter); }

	Unit unit(const Row& row)
	{
		if (row.nativeUnit != Unit::None) return row.nativeUnit;
		if (!row.matchRange) return Unit::None;
		if (auto it = units.find(&row); it != units.end()) return it->second;
		auto& result = units[&row];
		for (const auto& slot : row.outputs)
			for (const auto& s : slot)
				if (s.matchInput && target(s))
				{
					const auto u = unit(*target(s));
					if (!Evaluator::compatible(result, u))
					{
						Finding f{ Finding::ConflictingUnits, Finding::NoAction, row.offset };
						f.trace = row.trace;
						f.source = row.name;
						f.message = "Incompatible inferred units $" + unitName(result) + " and $" + unitName(u) + ".";
						findings.push_back(f);
						return result = Unit::None;
					}
					if (result == Unit::None || (result == Unit::Percent && u != Unit::None)) result = u;
				}
		return result;
	}

	Signal signal(const Edge& edge)
	{
		Signal result;
		if (edge.macro) result.unit = unit(*edge.macro);
		else result = output(*edge.source);
		for (const auto& c : edge.stage->assertions) result.unit = c.output;
		return result;
	}

	Unit group(const Node& node, const metadata::Node& record)
	{
		if (auto it = groups.find(&node); it != groups.end()) return it->second;
		auto& result = groups[&node];
		if (node.path == "control.minmax") result = node.outputUnit;
		for (const auto& id : record.unitGroup)
		{
			const auto* p = node.parameter(id);
			if (!p || result != Unit::None) continue;
			result = unit(*p);
			if (auto it = incoming.find(p); result == Unit::None && it != incoming.end())
				result = signal(it->second).unit;
		}
		return result;
	}

	Signal output(const Node& node)
	{
		if (auto it = signals.find(&node); it != signals.end()) return it->second;
		// Cache unknown before following dependencies so ordinary feedback is not recursion.
		auto& result = signals[&node];
		if (const auto* record = catalogue.find(node.path))
		{
			result.normalised = record->normalizedOutput == Support::Yes;
			result.unit = record->outputUnit;
			if (node.typedFormula || node.outputUnit != Unit::None) result.unit = node.outputUnit;
			else if (record->forwardUnit) result.unit = group(node, *record);
		}
		return result;
	}

	void mismatch(const Edge& edge, Unit actual, Unit expected)
	{
		if (Evaluator::compatible(actual, expected) || Evaluator::normalised(actual)) return;
		const auto& s = *edge.stage;
		const auto& node = *nodes.at(s.path);
		Finding f{ Finding::UnitMismatch, Finding::NoAction, s.offset };
		f.source = edge.macro ? edge.macro->name : edge.source->id;
		f.target = node.id;
		f.parameter = s.parameter;
		f.trace = s.trace;
		f.expected = expected;
		f.actual = actual;
		f.message = node.path + "." + s.parameter + " expects $" + unitName(expected)
		          + ", received $" + unitName(actual) + ".";
		if (auto* converter = catalogue.find("control.converter"))
			if (auto* mode = converter->conversion(actual, expected))
			{
				f.action = Finding::InsertConverter;
				f.argument = mode->mode;
				f.suggestion = "Insert { $" + unitName(actual) + " -> $" + unitName(expected) + " }.";
			}
		findings.push_back(f);
	}

	void check(const Edge& edge)
	{
		const auto& s = *edge.stage;
		const auto& node = *nodes.at(s.path);
		const auto* p = target(s);
		if (!p) return;
		auto source = edge.macro ? Signal{ unit(*edge.macro) } : output(*edge.source);
		for (const auto& c : s.assertions)
		{
			if (!source.normalised) mismatch(edge, source.unit, c.input);
			source.unit = c.output;
		}
		if (source.normalised || Evaluator::normalised(source.unit))
		{
			if (node.path == "control.minmax2norm" && s.parameter == "Value"
			    && !node.automated.contains("Minimum") && !node.automated.contains("Maximum"))
			{
				const double a = node.parameter("Minimum")->value, b = node.parameter("Maximum")->value;
				if (jmin(a, b) < 0 || jmax(a, b) > 1)
				{
					Finding f{ Finding::RedundantNormalisation, Finding::NoAction, s.offset };
					f.target = node.id;
					f.trace = s.trace;
					f.message = "Possible redundant normalisation: input is already normalised and bounds extend outside 0..1.";
					findings.push_back(f);
				}
			}
			return;
		}
		if (node.path == "control.normaliser") return;
		if (node.path == "control.pma" && s.parameter == "Value" && !node.inferScaling
		    && source.unit != Unit::Percent && source.unit != Unit::Pitch && source.unit != Unit::Gain)
		{
			mismatch(edge, source.unit, Unit::Norm);
			return;
		}
		auto expected = unit(*p);
		if (const auto* record = catalogue.find(node.path))
			if (record->unitGroup.contains(s.parameter) && !node.typedFormula)
				expected = group(node, *record);
		if (Evaluator::normalised(expected) && (source.unit == Unit::Percent || source.unit == Unit::Gain
		    || source.unit == Unit::Pitch)) return;
		mismatch(edge, source.unit, expected);
	}

	String provenance(const Edge& edge, std::set<const Row*>& seen)
	{
		if (edge.macro)
		{
			if (!seen.insert(edge.macro).second) return {};
			String label = edge.macro->name;
			if (edge.macro->matchRange)
				for (const auto& slot : edge.macro->outputs)
					for (const auto& s : slot)
						if (s.matchInput && target(s) && unit(*target(s)) == unit(*edge.macro))
							return label + " <- @" + s.path + "." + s.parameter;
			return label;
		}
		const auto& n = *edge.source;
		String label = "@" + n.id;
		if (auto* record = catalogue.find(n.path); record && record->forwardUnit && !n.typedFormula)
			for (const auto& name : record->unitGroup)
			{
				auto* p = n.parameter(name);
				if (!p || !seen.insert(p).second) continue;
				if (unit(*p) != Unit::None) return label + "." + name;
				if (auto it = incoming.find(p); it != incoming.end() && signal(it->second).unit != Unit::None)
					return label + "." + name + " <- " + provenance(it->second, seen);
			}
		return label;
	}

	void inspect(const Edge& edge, ModelBuilder& builder, size_t before)
	{
		const auto& s = *edge.stage;
		const auto* p = target(s);
		if (!p) return;
		const auto& node = *nodes.at(s.path);
		if (node.path == "control.unscaler" && s.arrow == s.offset) return;
		auto& c = builder.model.cables.emplace_back();
		if (s.arrow >= 0 && !builder.owner(s.arrow)) c.arrow = builder.span(s.arrow, s.arrow + (s.matchInput ? 3 : 2));
		if (s.end > s.offset)
		{
			const auto text = builder.input.source.substring(s.offset, s.end).trimEnd();
			const auto range = builder.span(s.offset, s.offset + text.length());
			if (text.startsWithChar('@')) c.endpoint = range;
			else if (text.startsWithChar('{') || node.inputUnit != Unit::None) c.conversion = range;
		}
		const Edge* authored = &edge;
		c.raw = !edge.macro && edge.source->path == "control.unscaler" && edge.source->offset == s.arrow;
		if (c.raw)
			if (auto it = incoming.find(edge.source->parameter("Value")); it != incoming.end()) authored = &it->second;
		const auto src = signal(*authored);
		c.input = src.unit;
		c.normalised = authored->macro ? Evaluator::normalised(src.unit) : src.normalised;
		c.unscaled = p->unscaled;
		c.expected = unit(*p);
		if (auto* record = catalogue.find(node.path); record && record->unitGroup.contains(s.parameter)
		    && !node.typedFormula) c.expected = group(node, *record);
		c.output = output(node).unit;
		c.matching = s.matchInput;
		if (c.raw && !c.arrow.isEmpty()) c.arrow = builder.span(s.arrow, s.arrow + 3);
		c.source = authored->macro ? authored->macro->name : "@" + authored->source->id;
		c.target = "@" + node.id + "." + s.parameter;
		if (auto* receiver = builder.declaration(node.offset))
		{
			const auto spelling = NetworkHelpers::spelling(s.parameter);
			for (const auto& member : receiver->publicParameters)
				if (member.spelling == spelling) c.parameterHelp = member.description;
		}
		std::set<const Row*> seen;
		c.origin = provenance(*authored, seen);
		auto bounds = [](const Row& row)
		{
			const auto& r = row.range;
			return String(r.inv ? r.rng.end : r.rng.start) + " .. " + String(r.inv ? r.rng.start : r.rng.end);
		};
		if (authored->macro) c.sourceRange = bounds(*authored->macro);
		c.targetRange = bounds(*p);
		c.defaultValue = p->defaultValue;
		c.mode = node.path;
		if (const auto* mode = GraphAST::find(node.properties, "Mode")) c.mode << ": " << mode->value.toString();
		for (auto i = before; i < findings.size(); ++i) c.warning << findings[i].message << " " << findings[i].suggestion;
	}

	void resolve(const GraphAST& ast, ModelBuilder* builder)
	{
		const auto* compilation = GraphAST::find(ast.properties, "AllowCompilation");
		const auto* poly = GraphAST::find(ast.properties, "AllowPolyphonic");
		index(ast.graph, false, false, poly && !(bool)poly->value, compilation && (bool)compilation->value);
		for (const auto& row : ast.rows)
			if (row.kind == Row::Parameter) collect(row.outputs, &ast.graph, &row);
		for (const auto& e : edges) if (auto* p = target(*e.stage)) incoming.emplace(p, e);
		for (const auto& e : edges)
		{
			const auto before = findings.size();
			check(e);
			if (builder && !builder->owner(e.stage->offset)) inspect(e, *builder, before);
		}
	}
};

/** Diagnostic only. Preserve every instance's proposal even when presentation groups warnings. */
struct Autofixer
{
	static void report(const Compiler::Input& input, Compiler::Output& output)
	{
		for (const auto& f : output.findings)
		{
			auto text = f.message;
			if (f.suggestion.isNotEmpty()) text << " " << f.suggestion;

			auto warning = hise::UriError::warn(text);
			warning.fillLocation(input.locationAt(f.offset));
			for (const auto& frame : f.trace)
				warning.callstack.emplace_back(frame.first, input.locationAt(frame.second));
			output.warnings.add(warning);
		}
	}
};

} // namespace dsl
} // namespace scriptnode
