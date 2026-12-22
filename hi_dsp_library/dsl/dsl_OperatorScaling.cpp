namespace scriptnode
{
namespace dsl
{

// Work on linked IDs so a template boundary or a separately declared connection is not a scaling boundary.
struct OperatorScaling
{
	using Node = GraphAST::Expression;
	using Support = metadata::Node::Support;
	using Outputs = GraphAST::Outputs;

	explicit OperatorScaling(const metadata::Catalogue& records) : catalogue(records) {}

	void collect(Node& node)
	{
		nodes[node.id] = &node;
		for (auto& child : node.children) collect(child);
	}

	void resolve(GraphAST& ast)
	{
		collect(ast.graph);
		for (auto& row : ast.rows) if (row.kind == GraphAST::Row::Parameter) sources(row.outputs, Support::Yes);
		for (auto& entry : nodes)
		{
			auto& node = *entry.second;
			for (auto& row : node.rows) if (row.kind == GraphAST::Row::Parameter) sources(row.outputs, Support::Yes);
			if (node.inferScaling || node.outputs.empty()) continue;
			auto record = catalogue.find(node.path);
			sources(node.outputs, record ? record->normalizedOutput : Support::Unknown);
		}
	}

	void sources(const Outputs& outputs, Support source)
	{
		for (const auto& slot : outputs)
			for (const auto& stage : slot)
			{
				auto it = nodes.find(stage.path);
				if (it == nodes.end() || !it->second->inferScaling || stage.parameter != "Value") continue;
				auto& first = *it->second;
				if (source == Support::Unknown)
					throw TokenLocation::Error{ first.offset, "Unknown source scaling; specify the PMA node explicitly" };
				std::vector<Node*> sequence{ &first };
				bool scaled = false, raw = false;
				for (size_t i = 0; i < sequence.size(); ++i)
				{
					for (const auto& group : sequence[i]->outputs)
						for (const auto& output : group)
						{
							auto& target = *nodes.at(output.path);
							if (target.inferScaling && output.parameter == "Value") sequence.push_back(&target);
							else if (auto p = target.parameter(output.parameter))
							{
								raw |= p->unscaled;
								scaled |= !p->unscaled;
							}
							else if (output.parameter == "Bypassed") raw = true;
							else throw TokenLocation::Error{ output.offset, "Unknown arithmetic target scaling" };
						}
				}
				if (raw && scaled)
					throw TokenLocation::Error{ first.offset, "Mixed arithmetic target scaling; split the pipeline" };
				if (!raw && source == Support::Yes) continue;
				if (!catalogue.find("control.pma_unscaled"))
					throw TokenLocation::Error{ first.offset, "Missing node: control.pma_unscaled" };
				for (auto* op : sequence)
				{
					op->path = "control.pma_unscaled";
					for (auto& row : op->parameters) row.unscaled = row.name != "Multiply";
				}
			}
	}

	const metadata::Catalogue& catalogue;
	std::map<String, Node*> nodes;
};

} // namespace dsl
} // namespace scriptnode
