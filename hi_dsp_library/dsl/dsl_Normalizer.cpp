namespace scriptnode
{
namespace dsl
{

struct IdAllocator
{
	String allocate(const String& stem)
	{
		auto& index = next[stem];
		for (;;)
		{
			const auto candidate = index == 0 ? stem : stem + String(index);
			++index;
			if (reserved.addIfNotAlreadyThere(candidate)) return candidate;
		}
	}

	String preferred(const String& name)
	{
		if (reserved.addIfNotAlreadyThere(name)) return name;
		return allocate(name);
	}

	StringArray reserved;
	std::map<String, int> next;
};

struct Normalizer : public PassBase
{
	using Expression = GraphAST::Expression;
	using Property = GraphAST::Property;
	using Properties = GraphAST::Properties;

	using Outputs = GraphAST::Outputs;
	using Row = GraphAST::Row;
	using Nodes = std::vector<Expression>;

	Normalizer(const GraphAST& source, const metadata::Catalogue& records) : ast(source), catalogue(records) {}

	using Trace = GraphAST::Trace;
	// Index by diagnostic, not source offset: two placements can fail at the same library token.
	std::map<size_t, Trace> origins;
	Trace activeTrace;
	ModelBuilder* analysis = nullptr;
	bool linked = false;
	int templateExpansions = 0;
	std::vector<std::pair<TokenLocation::Error, Trace>> recovered;

	std::vector<Linker::Tap> taps;

	void attachProbes(GraphAST& result, const Compiler::Input& input, Compiler::Output& output)
	{
		if (taps.empty()) return;
		const auto* record = catalogue.find("analyse.cable_probe");
		const auto* value = record ? record->findParameter("Value") : nullptr;
		if (!value || !value->unscaled)
			throw TokenLocation::Error{ taps.front().stage.offset, "Expected unscaled analyse.cable_probe.Value" };

		Expression offline;
		offline.path = "container.offline";
		for (auto& tap : taps)
		{
			auto& stage = tap.stage;
			const auto& probe = *stage.probe;
			auto& node = offline.children.emplace_back();
			node.path = "analyse.cable_probe";
			node.offset = probe.offset;
			node.id = ids.allocate("cable_probe");
			node.automated.add("Value");
			auto& row = node.parameters.emplace_back();
			NetworkHelpers::factoryInput(node, value->info, row);
			row.unscaled = true;
			stage.path = node.id;
			stage.parameter = "Value";
			output.probes.push_back({ node.id, probe.label, input.locationAt(probe.offset),
			                          probe.expected, probe.tolerance, tap.placementId });
			tap.slot->push_back(std::move(stage));
		}
		auto& children = result.graph.children;
		if (!children.empty() && children.front().path == offline.path)
		{
			for (auto& node : offline.children) children.front().children.push_back(std::move(node));
		}
		else
		{
			offline.id = ids.allocate("offline");
			children.insert(children.begin(), std::move(offline));
		}
	}

	GraphAST normalize()
	{
		GraphAST result;
		result.id = ast.id;
		result.offset = ast.offset;
		try
		{
			apply(ast.properties, result.properties, {}, true, &result.rows);
			for (auto& row : result.rows) stamp(row.outputs, 0);
			auto& root = result.graph;
			root.path = "container.chain";
			root.id = root.logicalId = ast.id;
			root.explicitId = true;
			root.offset = ast.offset;
			result.directExport = ast.directExport;
			auto exported = instantiate(ast.graph, 0, nullptr, false, {}, ast.directExport ? &result : nullptr);
			if (result.directExport && !exported.rows.empty())
			{
				result.rows = std::move(exported.rows);
				result.directExport = false;
			}
			if (!ast.cableTestRoot)
				append(root, std::move(exported));
			Nodes offline;
			for (const auto& entry : ast.declarations)
			{
				if (!entry.second.isInstance || placed.contains(entry.first)) continue;
				Expression ref;
				ref.offset = entry.second.offset;
				ref.path = entry.first;
				ref.instanceReference = true;
				auto node = instantiate(ref);
				if (!canInline(node)) throw TokenLocation::Error{ ref.offset, "Unplaced instance @" + entry.first };
				expand(node.outputs, offline);
				offline.push_back(std::move(node));
			}
			expandRows(result.rows, offline);
			place(root, offline, true);

			reserve(root);
			for (const auto& selector : ast.selectors)
				if (!ids.reserved.contains(selector.first))
					errors.push_back({ ast.offset, "Unknown explicit instance @" + selector.first });
			allocate(root);
			if (errors.empty())
			{
				Linker(catalogue, scopes, activeTrace).link(result, analysis, taps);
				linked = true;
			}
		}
		catch (const TokenLocation::Error& e)
		{
			if (!activeTrace.empty()) origins.emplace(errors.size(), activeTrace);
			errors.push_back(e);
		}
		for (auto& item : recovered)
		{
			origins.emplace(errors.size(), std::move(item.second));
			errors.push_back(std::move(item.first));
		}
		processed = true;
		return result;
	}

private:
	// A scalar and a record address the same parameter. Apply the cascade per field, so
	// specializing Value does not discard an inherited Range, Unit or DefaultValue.
	static void merge(Properties& dest, Property p, bool selector = false)
	{
		const auto* old = GraphAST::find(dest, p.key);
		if (!p.fields.empty())
			for (auto& field : p.fields) field.inlineOverride = p.inlineOverride;
		if (old && (!old->fields.empty() || !p.fields.empty()))
		{
			auto fields = [](const Property& item)
			{
				if (!item.fields.empty()) return item.fields;
				auto value = item;
				value.key = "Value";
				return Properties{ value };
			};
			auto combined = fields(*old);
			for (const auto& field : fields(p))
			{
				const auto* previous = GraphAST::find(combined, field.key);
				if (!selector || !previous || !previous->inlineOverride) GraphAST::set(combined, field);
			}
			p.fields = std::move(combined);
			p.value = var();
		}
		else if (selector && old && old->inlineOverride) return;
		GraphAST::set(dest, p);
	}

	// Merge class imports first, regardless of where they appear among direct assignments.
	void apply(const Properties& source, Properties& dest, const String& path, bool direct = true,
	           std::vector<Row>* rows = nullptr)
	{
		for (const auto& p : source)
		{
			if (p.kind != Property::Import) continue;
			if (active.contains(p.key)) throw TokenLocation::Error{ p.offset, "Cyclic class: " + p.key };
			active.add(p.key);
			apply(ast.classes.at(p.key.substring(1)), dest, path, false, rows);
			active.remove(active.size() - 1);
		}
		const auto* record = catalogue.find(path);
		const auto argument = record ? catalogue.getGraphArgumentName(*record) : String();
		bool argumentAssigned = false;
		const auto* value = GraphAST::find(source, "Value");
		for (auto p : source)
		{
			if (p.kind == Property::Import || p.key == "ID") continue;
			if (p.collection)
			{
				if (!rows) throw TokenLocation::Error{ p.offset, "Only network-level collections are supported" };
				rows->insert(rows->end(), p.collection->begin(), p.collection->end());
				continue;
			}
			if (p.kind == Property::Positional)
			{
				if (argument.isEmpty())
					throw TokenLocation::Error{ p.offset, "Unexpected positional argument" };
				p.key = argument;
				p.kind = Property::Literal;
			}
			if (p.key == argument && argumentAssigned) throw TokenLocation::Error{ p.offset, "Duplicate " + argument };
			argumentAssigned |= p.key == argument;
			if (!p.fields.empty() && path.isEmpty())
				throw TokenLocation::Error{ p.offset, "Parameter records require a node" };
			if (record && !record->findParameter(p.key) && !record->findProperty(p.key)
			    && (p.key == "Range" || p.key == "Interval" || p.key == "DefaultValue"
			        || p.key == "Unit" || p.key == "Inverted"))
			{
				if (!record->findParameter("Value"))
					throw TokenLocation::Error{ p.offset, path + " has no Value parameter for " + p.key };
				if (value && GraphAST::find(value->fields, p.key))
					throw TokenLocation::Error{ p.offset, "Duplicate Value field: " + p.key };
				Property wrapper{ "Value", {}, p.offset };
				wrapper.fields.push_back(std::move(p));
				p = std::move(wrapper);
			}
			p.inlineOverride = direct;
			merge(dest, p);
		}
	}

	static void append(Expression& parent, Expression child)
	{
		// A bare serial expression supplies the children of a serial context. Keep named chains intact.
		if (child.serialExpression && child.id.isEmpty() && child.properties.empty() && child.rows.empty()
		    && child.prototypeName.isEmpty() && child.outputs.empty())
			parent.children = std::move(child.children);
		else
			parent.children.push_back(std::move(child));
	}

	struct Binding
	{
		Expression argument;
		int caller;
	};

	const Binding* lookup(int scope, const String& name) const
	{
		while (scopes[scope].caller >= 0) scope = scopes[scope].caller;
		const auto it = bindings.find({ scope, name });
		return it == bindings.end() ? nullptr : &it->second;
	}

	static void continueCable(Outputs& outputs, Outputs next, int offset)
	{
		if (next.empty()) return;
		auto* tail = &outputs;
		while (!tail->empty())
		{
			if (tail->size() != 1 || tail->front().size() != 1)
				throw TokenLocation::Error{ offset, "Cannot continue a cable after fan-out" };
			tail = &tail->front().front().next;
		}
		*tail = std::move(next);
	}

	// Substitute a formal in cable position before placement. Keep references in the caller's
	// scope, even if a template declares a local endpoint with the same spelling.
	void stamp(Outputs& outputs, int scope, const Trace& trace = {})
	{
		for (auto& slot : outputs)
		{
			std::vector<GraphAST::Stage> resolved;
			for (auto& stage : slot)
			{
				stage.scope = scope;
				stage.trace = trace;
				if (stage.transform)
					for (const auto& frame : stage.transform->body.trace) stage.trace.push_back(frame);
				stamp(stage.next, scope, trace);
				activeTrace = stage.trace;
				const auto base = stage.path.upToFirstOccurrenceOf(".", false, false);
				const auto* binding = stage.reference ? nullptr : lookup(scope, base);
				if (!binding)
				{
					resolved.push_back(std::move(stage));
					continue;
				}
				const auto& arg = binding->argument;
				if (!stage.properties.empty() || !arg.children.empty() || catalogue.isContainer(arg.path))
					throw TokenLocation::Error{ stage.offset, "Expected cable argument for " + stage.path };
				Outputs replacement;
				if (arg.cableArgument) replacement = arg.outputs;
				else
				{
					auto& input = replacement.emplace_back().emplace_back();
					input.reference = false;
					input.path = arg.path;
					input.transform = arg.transform;
					input.offset = arg.offset;
					input.properties = arg.properties;
					input.arguments = arg.arguments;
					input.next = arg.outputs;
				}
				for (auto& group : replacement)
					for (auto& input : group)
					{
						input.matchInput = stage.matchInput;
						input.arrow = stage.arrow;
					}
				stamp(replacement, binding->caller, trace);
				if (stage.path != base)
				{
					activeTrace = trace;
					if (replacement.size() != 1 || replacement.front().size() != 1)
						throw TokenLocation::Error{ arg.offset, "Member access requires a node reference" };
					auto& input = replacement.front().front();
					if (!input.reference || !input.next.empty() || input.requiredNode.isNotEmpty())
						throw TokenLocation::Error{ input.offset, "Member access requires a node reference" };
					input.requiredNode = input.path;
					input.path += stage.path.substring(base.length());
				}
				continueCable(replacement, std::move(stage.next), stage.offset);
				if (replacement.size() != 1)
				{
					if (outputs.size() != 1 || slot.size() != 1)
						throw TokenLocation::Error{ stage.offset, "Cannot nest output partitions" };
					outputs = std::move(replacement);
					return;
				}
				for (auto& input : replacement.front()) resolved.push_back(std::move(input));
			}
			slot = std::move(resolved);
		}
	}

	void applyNode(const Properties& properties, Expression& node, int scope, const Trace& trace,
	               GraphAST* exported = nullptr)
	{
		auto& rows = exported ? exported->rows : node.rows;
		const auto start = rows.size();
		if (exported) apply(properties, exported->properties, {}, true, &rows);
		else apply(properties, node.properties, node.path, true, &rows);
		for (size_t i = start; i < rows.size(); ++i)
		{
			auto& row = rows[i];
			if (!exported && row.kind == Row::External)
				throw TokenLocation::Error{ row.offset, "ExternalData requires a public export" };
			if (!exported && !catalogue.isContainer(node.path) && !catalogue.isSerial(node.path))
				throw TokenLocation::Error{ row.offset, "Collections require a container" };
			row.scope = scope;
			row.trace = trace;
			if (row.formalSource)
			{
				Outputs source(1);
				auto& formal = source.front().emplace_back();
				formal.reference = false;
				formal.path = row.name;
				formal.offset = row.offset;
				stamp(source, scope, trace);
				if (source.size() != 1 || source.front().size() != 1 || !source.front().front().reference
				    || !source.front().front().next.empty())
					throw TokenLocation::Error{ row.offset, "Expected a source reference" };
				const auto& ref = source.front().front();
				row.name = ref.path;
				row.scope = ref.scope;
				row.offset = ref.offset;
			}
			stamp(row.outputs, scope, trace);
		}
	}

	void classifySite(GraphAST::Invocation& site, const Properties& authored, bool direct = true) const
	{
		for (const auto& p : authored)
		{
			if (p.key == "ID" || p.collection) continue;
			if (p.kind == Property::Import)
			{
				classifySite(site, ast.classes.at(p.key.substring(1)), false);
				continue;
			}
			if (direct) site.directKeys.add(p.key);
			if (NetworkHelpers::isPresentationEdit(p.key)) site.presentation = true;
			else site.dsp = true;
		}
	}

	Expression instantiate(const Expression& e, int scope = 0, Expression* operand = nullptr,
	                       bool cable = false, Trace trace = {}, GraphAST* exported = nullptr)
	{
		Expression node;
		if (e.transform && e.trace.empty())
			for (const auto& frame : e.transform->body.trace) trace.push_back(frame);
		activeTrace = node.trace = trace;
		node.offset = e.offset;
		node.path = e.path;
		node.scope = scope;
		const auto declaration = ast.declarations.find(e.path);
		if (e.transform)
		{
			if (operand || !e.children.empty()) throw TokenLocation::Error{ e.offset, "Expression is not a wrapper" };
			Evaluator(ast, *e.transform).lower(node, cable, catalogue);
			if (node.path != "$assertUnit" && !catalogue.find(node.path)) throw TokenLocation::Error{ e.offset, "Missing node: " + node.path };
		}
		else if (auto binding = e.instanceReference ? nullptr : lookup(scope, e.path))
		{
			const auto& arg = binding->argument;
			if (!e.children.empty()) throw TokenLocation::Error{ e.offset, "Expected audio expression for " + e.path };
			const auto occurrence = (int)scopes.size();
			scopes.push_back({ scope, {}, {}, binding->caller });
			if (arg.cableArgument)
			{
				// A lone @id template argument can name a cable endpoint or an audio placement.
				// Only the use of the formal determines which one is intended.
				if (arg.outputs.size() != 1 || arg.outputs.front().size() != 1)
					throw TokenLocation::Error{ e.offset, "Expected audio expression for " + e.path };
				const auto& stage = arg.outputs.front().front();
				auto it = ast.declarations.find(stage.path);
				if (!stage.reference || !stage.next.empty() || it == ast.declarations.end() || !it->second.isInstance)
					throw TokenLocation::Error{ e.offset, "Expected audio expression for " + e.path };
				Expression placement;
				placement.path = stage.path;
				placement.offset = stage.offset;
				placement.instanceReference = true;
				node = instantiate(placement, occurrence, operand, cable, trace, exported);
			}
			else node = instantiate(arg, occurrence, operand, cable, trace, exported);
			if (node.innerScope < 0) node.innerScope = occurrence;
		}
		else if (declaration != ast.declarations.end())
		{
			const auto& d = declaration->second;
			const auto& name = d.originalName.isEmpty() ? e.path : d.originalName;
			// Detect recursive expansion at the same authored call, not Twice<Twice<T>>.
			if (calls.contains(e.offset)) throw TokenLocation::Error{ e.offset, "Cyclic reference: " + name };
			if (d.isInstance && !placed.addIfNotAlreadyThere(e.path))
				throw TokenLocation::Error{ e.offset, "Duplicate placement of @" + e.path };
			if (!e.children.empty() && (operand != nullptr || d.isInstance))
				throw TokenLocation::Error{ e.offset, "Expected an unapplied wrapper prototype" };
			// The operand belongs to the caller, so HQ:HQ:x is not a recursive alias.
			Expression child;
			if (!e.children.empty())
			{
				child = instantiate(e.children.front(), scope, nullptr, false, trace);
				operand = &child;
			}
			calls.add(e.offset);
			const int inner = d.isInstance ? 0 : (int)scopes.size();
			if (!d.isInstance) scopes.push_back({ scope, {}, name });
			if ((int)e.arguments.size() != d.formals.size())
				throw TokenLocation::Error{ e.offset, "Wrong template arity for " + name };
			if (!d.formals.isEmpty())
				++templateExpansions;
			for (int i = 0; i < d.formals.size(); ++i)
				bindings.emplace(std::make_pair(inner, d.formals[i]), Binding{ e.arguments[i], scope });
			auto nested = trace;
			// A consumer definition invokes its prototype on the RHS, not at the declared name.
			int frameOffset = d.offset;
			if (d.originalName.isEmpty())
			{
				const auto target = ast.declarations.find(d.expression.path);
				if (target != ast.declarations.end() && target->second.originalName.isNotEmpty())
					frameOffset = d.expression.offset;
			}
			nested.emplace_back(name, frameOffset);
			// Capture inline names before descending. Imported bodies have no consumer invocation range.
			if (d.originalName.isNotEmpty() && !e.invocation.range.isEmpty())
				if (const auto* id = GraphAST::find(e.properties, "ID"))
					nested.emplace_back(id->value.toString(), e.offset);
			node = instantiate(d.expression, inner, operand, cable, nested, d.structured ? nullptr : exported);
			// The outermost structured declaration owns the public interface, not an extra nested chain.
			if (exported && d.structured)
			{
				exported->directExport = false;
				applyNode(d.properties, node, inner, nested, exported);
				calls.removeLast();
				return node;
			}
			if (d.structured)
			{
				if (!catalogue.isContainer(node.path) && !catalogue.isSerial(node.path))
				{
					Expression chain;
					chain.path = "container.chain";
					chain.scope = inner;
					chain.trace = nested;
					chain.children.push_back(std::move(node));
					node = std::move(chain);
				}
				applyNode(d.properties, node, inner, nested);
			}
			calls.removeLast();
			if (exported && !exported->directExport) return node;
			if (d.isInstance) identify(node, e.path, d.offset, 0);
			else
			{
				node.innerScope = inner;
				node.prototypeName = name;
				for (auto& p : node.properties)
				{
					p.inlineOverride = false;
					for (auto& field : p.fields) field.inlineOverride = false;
				}
			}
		}
		else if (catalogue.isContainer(e.path))
		{
			if (operand || e.children.empty()) throw TokenLocation::Error{ e.offset, "Invalid container operand" };
			node.serialExpression = e.serialExpression;
			for (const auto& child : e.children) node.children.push_back(instantiate(child, scope, nullptr, false, trace));
		}
		else if (e.path == "empty" && !operand && e.children.empty()) node.path = "container.chain";
		else if (auto wrapper = catalogue.findGraphWrapper(e.path))
		{
			if (operand && !e.children.empty()) throw TokenLocation::Error{ e.offset, "Wrapper already applied" };
			if (!operand && e.children.empty()) throw TokenLocation::Error{ e.offset, "Missing wrapper child" };
			node.path = wrapper->factoryPath;
			append(node, operand ? std::move(*operand) : instantiate(e.children.front(), scope, nullptr, false, trace));
		}
		else if (operand || !e.children.empty())
			throw TokenLocation::Error{ e.offset, "Not a wrapper: " + e.path };

		if (const auto* id = GraphAST::find(e.properties, "ID")) identify(node, id->value.toString(), id->offset, scope);
		activeTrace = trace;
		applyNode(e.properties, node, scope, trace);
		// Moves use the outer span. For insertions inspect only the original, unmerged fields
		// after applyNode has validated class imports (including cycles).
		if (!e.invocation.range.isEmpty())
		{
			node.invocation = e.invocation;
			auto& site = node.sites.emplace_back(e.invocation);
			classifySite(site, e.properties);
		}
		if (!e.outputs.empty())
		{
			if (!node.outputs.empty() && !e.transform) throw TokenLocation::Error{ e.offset, "Duplicate cable suffix" };
			auto suffix = e.outputs;
			stamp(suffix, scope, trace);
			continueCable(node.outputs, std::move(suffix), e.offset);
		}
		return node;
	}

	void identify(Expression& node, const String& id, int offset, int scope)
	{
		if (node.innerScope >= 0) scopes[node.innerScope].name = id;
		if (node.explicitId && (node.id != id || node.scope != scope))
		{
			Expression outer;
			outer.path = "container.chain";
			outer.children.push_back(std::move(node));
			node = std::move(outer);
		}
		node.offset = offset;
		node.scope = scope;
		node.id = node.logicalId = id;
		node.explicitId = true;
	}

	void reserve(Expression& node)
	{
		if (node.explicitId)
		{
			if (!localIds[node.scope].addIfNotAlreadyThere(node.id))
				errors.push_back({ node.offset, "Duplicate ID: " + node.id });
			if (node.scope == 0) ids.reserved.add(node.id);
		}
		for (auto& child : node.children) reserve(child);
	}

	void allocate(Expression& node)
	{
		if (!node.explicitId) node.id = ids.allocate(node.stem());
		else if (node.scope != 0)
		{
			auto stem = node.logicalId;
			for (int s = node.scope; s > 0; s = scopes[s].parent)
				if (scopes[s].name.isNotEmpty()) stem = scopes[s].name + "_" + stem;
			node.id = ids.preferred(stem);
		}
		else if (auto it = ast.selectors.find(node.id); it != ast.selectors.end())
		{
			Properties props;
			apply(it->second, props, node.path);
			for (const auto& p : props) merge(node.properties, p, true);
		}
		if (node.prototypeName.isNotEmpty() && !GraphAST::find(node.properties, "Name"))
			node.properties.push_back({ "Name", node.prototypeName, node.offset });
		if (!node.explicitId && node.operatorTitle.isNotEmpty())
		{
			if (!GraphAST::find(node.properties, "Name"))
				node.properties.push_back({ "Name", node.operatorTitle, node.offset });
			if (!GraphAST::find(node.properties, "Folded"))
				node.properties.push_back({ "Folded", true, node.offset });
		}
		for (auto& child : node.children) allocate(child);
	}

	bool canInline(const Expression& node) const
	{
		const auto* n = catalogue.find(node.path);
		return n && n->canAutoPlace();
	}

	void expand(Outputs& outputs, Nodes& offline)
	{
		for (auto& slot : outputs)
			for (size_t i = 0; i < slot.size(); ++i)
			{
				auto& stage = slot[i];
				if (stage.probe)
				{
					// A measurement is a sibling of the continuation, never its source.
					if (stage.next.size() > 1 || (stage.matchInput && stage.next.empty()))
						throw TokenLocation::Error{ stage.offset, "Expected a single continuing cable for probe" };
					stage.reference = true;
					if (!stage.next.empty())
					{
						auto targets = std::move(stage.next.front());
						stage.next.clear();
						for (auto& target : targets) target.matchInput |= stage.matchInput;
						slot.insert(slot.begin() + i + 1, targets.begin(), targets.end());
					}
					continue;
				}
				if (stage.reference)
				{
					expand(stage.next, offline);
					continue;
				}
				for (int s = stage.scope; s > 0; s = scopes[s].parent)
					if (scopes[s].prototype == stage.path)
						throw TokenLocation::Error{ stage.offset, "Cyclic cable: " + stage.path };
				if (auto it = ast.declarations.find(stage.path); it != ast.declarations.end() && it->second.isInstance)
					throw TokenLocation::Error{ stage.offset, "Use @" + stage.path + " for an existing instance" };
				Expression term;
				term.path = stage.path;
				term.properties = stage.properties;
				term.arguments = stage.arguments;
				term.offset = stage.offset;
				term.transform = stage.transform;
				term.invocation = stage.invocation;
				term.trace = stage.trace;
				auto node = instantiate(term, stage.scope, nullptr, true, stage.trace);
				if (node.path == "$assertUnit")
				{
					continueCable(node.outputs, std::move(stage.next), stage.offset);
					if (node.outputs.size() != 1 || node.outputs.front().empty() || !node.properties.empty())
						throw TokenLocation::Error{ stage.offset, "Unit assertion requires a following cable" };
					auto& targets = node.outputs.front();
					for (auto& target : targets)
					{
						target.assertions = stage.assertions;
						target.assertions.push_back({ {}, node.inputUnit, node.outputUnit });
						target.matchInput |= stage.matchInput;
					}
					expand(node.outputs, offline);
					slot.erase(slot.begin() + i);
					slot.insert(slot.begin() + i, targets.begin(), targets.end());
					i += targets.size() - 1;
					continue;
				}
				if (!canInline(node))
					throw TokenLocation::Error{ stage.offset, "Not an inline control node: " + stage.path };
				continueCable(node.outputs, std::move(stage.next), stage.offset);
				stage.transform.reset();
				stage.arguments.clear();
				stage.next.clear();
				stage.path = node.internalKey = "$" + String(++internalId);
				stage.reference = true;
				stage.properties.clear();
				const auto index = offline.size();
				offline.push_back(std::move(node));
				// Use a separate list while recursively growing the pipeline to keep references valid.
				Nodes following;
				expand(offline[index].outputs, following);
				for (auto& child : following) offline.push_back(std::move(child));
			}
	}

	void expandRows(std::vector<Row>& rows, Nodes& bucket)
	{
		for (auto& row : rows)
		{
			Properties fields;
			apply(row.properties, fields, {});
			row.properties = std::move(fields);
			const auto checkpoint = bucket.size();
			try { expand(row.outputs, bucket); }
			catch (const TokenLocation::Error& e)
			{
				// Only inspect unaffected rows. No invented signal may cross the broken cable.
				if (!analysis || row.kind != Row::Parameter || !calls.isEmpty()) throw;
				bucket.resize(checkpoint);
				row.outputs.clear();
				recovered.emplace_back(e, activeTrace);
			}
		}
	}

	void place(Expression& node, Nodes& inherited, bool root = false)
	{
		Nodes local;
		const bool serial = !root && catalogue.isSerial(node.path) && !catalogue.isOffline(node.path);
		auto& bucket = serial ? local : inherited;
		expandRows(node.rows, bucket);
		expand(node.outputs, bucket);
		for (auto& child : node.children)
		{
			if (catalogue.isOffline(node.path) && !canInline(child))
				throw TokenLocation::Error{ child.offset, "Not an offline control: " + child.path };
			place(child, bucket);
		}
		if ((serial || root) && !bucket.empty())
		{
			Expression container;
			auto offline = catalogue.findGraphWrapper("offline");
			if (!offline) throw TokenLocation::Error{ node.offset, "Missing offline container" };
			container.path = offline->factoryPath;
			container.children = std::move(bucket);
			node.children.insert(node.children.begin(), std::move(container));
		}
	}

	const GraphAST& ast;
	const metadata::Catalogue& catalogue;
	std::vector<GraphAST::Scope> scopes{ GraphAST::Scope{} };
	std::map<int, StringArray> localIds;
	int internalId = 0;
	IdAllocator ids;
	std::map<std::pair<int, String>, Binding> bindings;
	Array<int> calls;
	StringArray active, placed;
};

} // namespace dsl
} // namespace scriptnode
