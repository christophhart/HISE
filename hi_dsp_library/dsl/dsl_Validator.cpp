namespace scriptnode
{
namespace dsl
{

struct Validator : public PassBase
{
	Validator(const GraphAST& source, const metadata::Catalogue& records) : ast(source), catalogue(records) {}

	void validate()
	{
		for (const auto& entry : ast.classes) validateProperties(entry.second);
		for (const auto& entry : ast.selectors) validateProperties(entry.second);
		for (const auto& entry : ast.declarations)
		{
			formals = entry.second.formals;
			validateProperties(entry.second.properties);
			validateExpression(entry.second.expression);
		}
		formals.clear();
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
				if (!stage.reference) validateArguments(stage.path, stage.arguments, stage.offset);
				validateOutputs(stage.next);
			}
	}

	void validateArguments(const String& path, const std::vector<GraphAST::Expression>& args, int offset)
	{
		auto it = ast.declarations.find(path);
		const auto count = it == ast.declarations.end() || formals.contains(path) ? 0 : it->second.formals.size();
		if ((int)args.size() != count)
			errors.push_back({ offset, path + " expects " + String(count) + " expression arguments" });
		for (const auto& arg : args) validateExpression(arg);
	}

	void validateExpression(const GraphAST::Expression& e)
	{
		validateProperties(e.properties);
		validateOutputs(e.outputs);
		if (e.cableArgument) return;
		validateArguments(e.path, e.arguments, e.offset);
		if (!formals.contains(e.path) && !ast.declarations.count(e.path) && e.path != "chain"
		    && e.path != "container.chain"
		    && e.path != "frame" && e.path != "offline" && e.path != "empty"
		    && e.path != "fix_block" && e.path != "modchain" && e.path != "soft_bypass"
		    && e.path != "container.multi" && e.path != "container.split")
		{
			const auto path = e.path.containsChar('.') ? e.path : "wrap." + e.path;
			if (catalogue.find(path) == nullptr) errors.push_back({ e.offset, "Unknown node or reference: " + e.path });
			else if (path.startsWith("wrap.") && !catalogue.find(path)->oversampling.enabled())
				errors.push_back({ e.offset, "No network binding for " + path });
		}
		for (const auto& child : e.children) validateExpression(child);
	}

	StringArray formals;
	const GraphAST& ast;
	const metadata::Catalogue& catalogue;
};

} // namespace dsl
} // namespace scriptnode
