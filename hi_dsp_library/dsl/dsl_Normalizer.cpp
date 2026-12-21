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

	Normalizer(const GraphAST& source, const docs::Catalogue& records) : ast(source), catalogue(records) {}

	GraphAST normalize()
	{
		GraphAST result;
		result.id = ast.id;
		result.offset = ast.offset;
		try
		{
			apply(ast.properties, result.properties, {}, true, &result.rows);
			auto& root = result.graph;
			root.path = "container.chain";
			root.id = root.logicalId = ast.id;
			root.explicitId = true;
			root.offset = ast.offset;
			append(root, instantiate(ast.graph));
			Nodes offline;
			for (const auto& entry : ast.declarations)
			{
				if (!entry.second.isInstance || placed.contains(entry.first)) continue;
				Expression ref;
				ref.offset = entry.second.offset;
				ref.path = entry.first;
				auto node = instantiate(ref);
				if (!canInline(node)) throw TokenLocation::Error{ ref.offset, "Unplaced instance @" + entry.first };
				expand(node.outputs, offline);
				offline.push_back(std::move(node));
			}
			for (auto& row : result.rows)
			{
				Properties fields;
				apply(row.properties, fields, {});
				row.properties = std::move(fields);
				expand(row.outputs, offline);
			}
			place(root, offline, true);

			reserve(root);
			for (const auto& selector : ast.selectors)
				if (!ids.reserved.contains(selector.first))
					errors.push_back({ ast.offset, "Unknown explicit instance @" + selector.first });
			allocate(root);
			if (errors.empty()) Linker(catalogue, scopes).link(result);
		}
		catch (const TokenLocation::Error& e)
		{
			errors.push_back(e);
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
		const String argument = path == "wrap.frame" ? "Channels" : "Factor";
		bool factorAssigned = false;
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
				if (path != "wrap.oversample" && path != "wrap.frame")
					throw TokenLocation::Error{ p.offset, "Unexpected positional argument" };
				p.key = argument;
				p.kind = Property::Literal;
			}
			if (p.key == argument && factorAssigned) throw TokenLocation::Error{ p.offset, "Duplicate " + argument };
			factorAssigned |= p.key == argument;
			if (!p.fields.empty() && path.isEmpty())
				throw TokenLocation::Error{ p.offset, "Parameter records require a node" };
			p.inlineOverride = direct;
			merge(dest, p);
		}
	}

	static void append(Expression& parent, Expression child)
	{
		// A bare serial expression supplies the children of a serial context. Keep named chains intact.
		if (child.serialExpression && child.id.isEmpty() && child.properties.empty()
		    && child.prototypeName.isEmpty() && child.outputs.empty())
			parent.children = std::move(child.children);
		else
			parent.children.push_back(std::move(child));
	}

	static void stamp(Outputs& outputs, int scope)
	{
		for (auto& slot : outputs)
			for (auto& stage : slot)
			{
				stage.scope = scope;
				stamp(stage.next, scope);
			}
	}

	Expression instantiate(const Expression& e, int scope = 0, Expression* operand = nullptr)
	{
		Expression node;
		node.offset = e.offset;
		node.path = e.path;
		node.scope = scope;
		const auto declaration = ast.declarations.find(e.path);
		if (declaration != ast.declarations.end())
		{
			const auto& d = declaration->second;
			if (active.contains(e.path)) throw TokenLocation::Error{ e.offset, "Cyclic reference: " + e.path };
			if (d.isInstance && !placed.addIfNotAlreadyThere(e.path))
				throw TokenLocation::Error{ e.offset, "Duplicate placement of @" + e.path };
			if (!e.children.empty() && (operand != nullptr || d.isInstance))
				throw TokenLocation::Error{ e.offset, "Expected an unapplied wrapper prototype" };
			// The operand belongs to the caller, so HQ:HQ:x is not a recursive alias.
			Expression child;
			if (!e.children.empty())
			{
				child = instantiate(e.children.front(), scope);
				operand = &child;
			}
			active.add(e.path);
			const int inner = d.isInstance ? 0 : (int)scopes.size();
			if (!d.isInstance) scopes.push_back({ scope, {}, e.path });
			node = instantiate(d.expression, inner, operand);
			active.remove(active.size() - 1);
			if (d.isInstance) identify(node, e.path, d.offset, 0);
			else
			{
				node.innerScope = inner;
				node.prototypeName = e.path;
				for (auto& p : node.properties)
				{
					p.inlineOverride = false;
					for (auto& field : p.fields) field.inlineOverride = false;
				}
			}
		}
		else if (e.isContainer())
		{
			if (operand || e.children.empty()) throw TokenLocation::Error{ e.offset, "Invalid container operand" };
			node.serialExpression = e.serialExpression;
			for (const auto& child : e.children) node.children.push_back(instantiate(child, scope));
		}
		else if (e.path == "oversample" || e.path == "wrap.oversample" || e.path == "chain"
		         || e.path == "frame" || e.path == "offline")
		{
			if (operand && !e.children.empty()) throw TokenLocation::Error{ e.offset, "Wrapper already applied" };
			if (!operand && e.children.empty()) throw TokenLocation::Error{ e.offset, "Missing wrapper child" };
			if (e.path == "frame") node.path = "wrap.frame";
			else if (e.path == "offline") node.path = "container.offline";
			else node.path = e.path == "chain" ? "container.chain" : "wrap.oversample";
			append(node, operand ? std::move(*operand) : instantiate(e.children.front(), scope));
		}
		else if (operand || !e.children.empty())
			throw TokenLocation::Error{ e.offset, "Not a wrapper: " + e.path };

		if (const auto* id = GraphAST::find(e.properties, "ID")) identify(node, id->value.toString(), id->offset, scope);
		apply(e.properties, node.properties, node.path);
		if (!e.outputs.empty())
		{
			if (!node.outputs.empty()) throw TokenLocation::Error{ e.offset, "Duplicate cable suffix" };
			node.outputs = e.outputs;
			stamp(node.outputs, scope);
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
		for (auto& child : node.children) allocate(child);
	}

	bool canInline(const Expression& node) const
	{
		const auto* n = catalogue.find(node.path);
		return n && n->outsideSignalPath;
	}

	void expand(Outputs& outputs, Nodes& offline)
	{
		for (auto& slot : outputs)
			for (auto& stage : slot)
			{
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
				term.offset = stage.offset;
				auto node = instantiate(term, stage.scope);
				if (!canInline(node))
					throw TokenLocation::Error{ stage.offset, "Not an inline control node: " + stage.path };
				auto* tail = &node.outputs;
				while (!tail->empty())
				{
					if (tail->size() != 1 || tail->front().size() != 1)
						throw TokenLocation::Error{ stage.offset, "Expected a single-output cable prototype" };
					tail = &tail->front().front().next;
				}
				*tail = std::move(stage.next);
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

	void place(Expression& node, Nodes& inherited, bool root = false)
	{
		Nodes local;
		const bool serial = !root && (node.path == "container.chain" || node.path.startsWith("wrap."));
		auto& bucket = serial ? local : inherited;
		expand(node.outputs, bucket);
		for (auto& child : node.children)
		{
			if (node.path == "container.offline" && !canInline(child))
				throw TokenLocation::Error{ child.offset, "Not an offline control: " + child.path };
			place(child, bucket);
		}
		if ((serial || root) && !bucket.empty())
		{
			Expression container;
			container.path = "container.offline";
			container.children = std::move(bucket);
			node.children.insert(node.children.begin(), std::move(container));
		}
	}

	const GraphAST& ast;
	const docs::Catalogue& catalogue;
	std::vector<GraphAST::Scope> scopes{ GraphAST::Scope{} };
	std::map<int, StringArray> localIds;
	int internalId = 0;
	IdAllocator ids;
	StringArray active, placed;
};

} // namespace dsl
} // namespace scriptnode
