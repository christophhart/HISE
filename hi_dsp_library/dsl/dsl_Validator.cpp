namespace scriptnode
{
namespace dsl
{

struct Validator : public PassBase
{
	Validator(const GraphAST& source, const docs::Catalogue& records) : ast(source), catalogue(records) {}

	void validate()
	{
		for (const auto& entry : ast.classes) validateProperties(entry.second);
		for (const auto& entry : ast.selectors) validateProperties(entry.second);
		for (const auto& entry : ast.declarations) validateExpression(entry.second.expression);
		validateProperties(ast.properties);
		validateExpression(ast.graph);
		processed = true;
	}

private:
	void validateProperties(const GraphAST::Properties& properties)
	{
		for (const auto& p : properties)
		{
			if (p.kind == GraphAST::Property::Import && !ast.classes.count(p.key.substring(1)))
				errors.push_back({ p.offset, "Unknown property class: " + p.key });
			for (const auto& field : p.fields)
				if (!field.fields.empty() || field.collection || field.kind == GraphAST::Property::Import)
					errors.push_back({ field.offset, "Expected a scalar parameter field" });
			if (p.collection)
				for (const auto& row : *p.collection)
				{
					validateProperties(row.properties);
					validateOutputs(row.outputs);
				}
		}
	}

	void validateOutputs(const GraphAST::Outputs& outputs)
	{
		for (const auto& slot : outputs)
			for (const auto& stage : slot)
			{
				validateProperties(stage.properties);
				validateOutputs(stage.next);
			}
	}

	void validateExpression(const GraphAST::Expression& e)
	{
		validateProperties(e.properties);
		validateOutputs(e.outputs);
		if (!ast.declarations.count(e.path) && e.path != "chain" && e.path != "container.chain"
		    && e.path != "frame" && e.path != "offline"
		    && e.path != "container.multi" && e.path != "container.split")
		{
			const auto path = e.path.containsChar('.') ? e.path : "wrap." + e.path;
			if (catalogue.find(path) == nullptr) errors.push_back({ e.offset, "Unknown node or reference: " + e.path });
			else if (path.startsWith("wrap.") && path != "wrap.oversample")
				errors.push_back({ e.offset, "No network binding for " + path });
		}
		for (const auto& child : e.children) validateExpression(child);
	}

	const GraphAST& ast;
	const docs::Catalogue& catalogue;
};

} // namespace dsl
} // namespace scriptnode
