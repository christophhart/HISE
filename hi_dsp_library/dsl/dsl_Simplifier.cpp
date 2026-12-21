namespace scriptnode
{
namespace dsl
{

/** Only discard information reproducible by the pilot writer. Keep every container and its order. */
struct Simplifier : public PassBase
{
	explicit Simplifier(const docs::Catalogue& records) : catalogue(records) {}

	void simplify(GraphAST& ast)
	{
		ids.reserved.add(ast.id);
		collect(ast.graph);
		for (auto& row : ast.rows)
		{
			mark(row.outputs);
			if (row.kind == GraphAST::Row::Parameter) simplifyParameter(row);
		}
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

	void collect(const GraphAST::Expression& node)
	{
		paths[node.id] = node.path;
		mark(node.outputs);
		for (const auto& child : node.children) collect(child);
	}

	void simplifyParameter(GraphAST::Row& row) const
	{
		if (row.outputs.empty()) return;
		for (const auto& stage : row.outputs.front())
		{
			auto it = paths.find(stage.path);
			const auto* record = it == paths.end() ? nullptr : catalogue.find(it->second);
			const auto* p = record ? record->findParameter(stage.parameter) : nullptr;
			if (!p || p->unscaled || !(p->info.toRange() == row.range)) return;
		}
		row.matchRange = true;
	}

	// Only fold a generated offline prefix when all stages are reached once in placement order.
	void inlineControls(GraphAST& ast) const
	{
		const auto& children = ast.graph.children;
		if (children.size() < 2 || children.front().path != "container.offline") return;
		const auto& group = children.front();
		if (group.explicitId || !group.properties.empty()) return;
		const auto& nodes = group.children;
		size_t next = 0;
		auto fold = [&](auto& self, GraphAST::Outputs& outputs) -> bool
		{
			for (auto& slot : outputs)
				for (auto& stage : slot)
				{
					if (next == nodes.size() || nodes[next].id != stage.path) continue;
					const auto& node = nodes[next++];
					const auto* record = catalogue.find(node.path);
					if (!record || !record->outsideSignalPath || !node.children.empty() || stage.parameter != "Value")
						return false;
					stage.reference = false;
					stage.properties = node.properties;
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
			if (node.path == "control.xfader" && p.key == "NumParameters")
				return !node.outputs.empty() && (int)p.value == (int)node.outputs.size();
			if (record)
				if (const auto* parameter = record->findParameter(p.key))
					return (double)p.value == (double)parameter->info.defaultValue;
			return false;
		};
		auto& list = node.properties;
		list.erase(std::remove_if(list.begin(), list.end(), redundant), list.end());
		for (auto& child : node.children) simplifyNode(child, false);
	}

	// Keep distinct, addressable compositions readable without guessing prototype reuse.
	static void extractInstances(GraphAST& ast, GraphAST::Expression& node)
	{
		for (auto& child : node.children) extractInstances(ast, child);
		if (node.children.empty() || !node.explicitId) return;
		const auto id = node.id;
		if (id == "chain" || id == "oversample" || id == "frame" || id == "offline") return;

		node.explicitId = false;
		ast.declarations.emplace(id, GraphAST::Declaration{ true, 0, std::move(node) });
		node = GraphAST::Expression{};
		node.path = id;
	}

	StringArray referenced;
	std::map<String, String> paths;
	IdAllocator ids;
	const docs::Catalogue& catalogue;
};

} // namespace dsl
} // namespace scriptnode
