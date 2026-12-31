namespace scriptnode
{
namespace dsl
{

struct Validator : public PassBase
{
	Validator(GraphAST& source, const metadata::Catalogue& records) : ast(source), catalogue(records) {}
	const Compiler::Definitions* imports = nullptr;

	void validate()
	{
		for (auto& entry : ast.constants)
		{
			auto& body = entry.second;
			if (body.kind == GraphAST::Constant::Value || body.declaredAt > body.offset) continue;
			try
			{
				GraphAST::Transform use{ body };
				Evaluator evaluator(ast, use);
				if (body.kind == GraphAST::Constant::Convert)
				{
					GraphAST::Expression temporary;
					evaluator.convert(temporary, catalogue);
				}
				else if (body.kind == GraphAST::Constant::Formula) evaluator.formula();
				else if (body.kind == GraphAST::Constant::Range)
				{
					GraphAST::Property range;
					var step;
					evaluator.range(range, step, &body.rangeUnit);
				}
				else
				{
					GraphAST::Expression temporary;
					evaluator.arithmetic(temporary, true);
				}
			}
			catch (const TokenLocation::Error& e) { errors.push_back(e); }
		}
		for (auto& entry : ast.classes) validateProperties(entry.second);
		for (auto& entry : ast.selectors) validateProperties(entry.second);
		for (auto& entry : ast.declarations)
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
	void validateProperties(GraphAST::Properties& properties)
	{
		var inheritedInterval;
		auto inheritedUnit = metadata::Unit::None;
		for (auto& p : properties)
		{
			if (p.rangeUse)
			{
				try { Evaluator(ast, *p.rangeUse).range(p, inheritedInterval, &inheritedUnit); }
				catch (const TokenLocation::Error& e) { errors.push_back(e); }
			}
			if (!p.fields.empty()) validateProperties(p.fields);
			if (p.kind == GraphAST::Property::Import && !ast.classes.count(p.key.substring(1)))
				errors.push_back({ p.offset, "Unknown property class: " + p.key });
			for (const auto& field : p.fields)
				if (!field.fields.empty() || field.collection || field.kind == GraphAST::Property::Import)
					errors.push_back({ field.offset, "Expected a scalar parameter field" });
			if (p.collection)
				for (auto& row : *p.collection)
				{
					validateProperties(row.properties);
					validateOutputs(row.outputs);
				}
		}
		if (inheritedUnit != metadata::Unit::None && !GraphAST::find(properties, "Unit"))
			properties.push_back({ "Unit", unitName(inheritedUnit), GraphAST::find(properties, "Range")->offset,
			                       GraphAST::Property::Symbol });
		if (!inheritedInterval.isVoid() && !GraphAST::find(properties, "Interval"))
			properties.push_back({ "Interval", inheritedInterval, GraphAST::find(properties, "Range")->offset });
	}

	void resolveImport(String& name, int offset)
	{
		if (!imports || formals.contains(name)) return;
		if (auto it = imports->find(name); it != imports->end()) name = it->second.factoryPath;
		else if (name.startsWith("project."))
			errors.push_back({ offset, "Use import " + name.substring(8) + "; and its unqualified name" });
	}

	void validateOutputs(GraphAST::Outputs& outputs)
	{
		for (auto& slot : outputs)
			for (auto& stage : slot)
			{
				validateProperties(stage.properties);
				if (!stage.reference)
				{
					resolveImport(stage.path, stage.offset);
					validateArguments(stage.path, stage.arguments, stage.offset);
				}
				validateOutputs(stage.next);
			}
	}

	void validateArguments(const String& path, std::vector<GraphAST::Expression>& args, int offset)
	{
		auto it = ast.declarations.find(path);
		const auto count = it == ast.declarations.end() || formals.contains(path) ? 0 : it->second.formals.size();
		if ((int)args.size() != count)
			errors.push_back({ offset, path + " expects " + String(count) + " expression arguments" });
		for (auto& arg : args) validateExpression(arg);
	}

	void validateExpression(GraphAST::Expression& e)
	{
		validateProperties(e.properties);
		validateOutputs(e.outputs);
		if (e.cableArgument || e.transform) return;
		const auto declaration = ast.declarations.find(e.path);
		const bool instance = declaration != ast.declarations.end() && declaration->second.isInstance;
		if (e.instanceReference && !instance)
		{
			errors.push_back({ e.offset, "Expected a defined instance: @" + e.path });
			return;
		}
		if (instance && !e.instanceReference && !formals.contains(e.path))
			errors.push_back({ e.offset, "Use @" + e.path + " for an existing instance" });
		resolveImport(e.path, e.offset);
		validateArguments(e.path, e.arguments, e.offset);
		if (!formals.contains(e.path) && !ast.declarations.count(e.path) && e.path != "chain"
		    && e.path != "container.chain"
		    && e.path != "frame" && e.path != "offline" && e.path != "empty"
		    && e.path != "fix_block" && e.path != "modchain" && e.path != "soft_bypass"
		    && e.path != "container.multi" && e.path != "container.split")
		{
			const auto path = e.path.containsChar('.') ? e.path : "wrap." + e.path;
			const auto* record = catalogue.find(path);
			// Physical composition does not introduce new qualified graph expressions.
			if (!record || (record->kind == metadata::Node::Container && record->composition.wrapper.isNotEmpty()))
				errors.push_back({ e.offset, "Unknown node or reference: " + e.path });
			else if (record->kind == metadata::Node::Wrapper && !record->oversampling.enabled())
				errors.push_back({ e.offset, "No network binding for " + path });
		}
		for (auto& child : e.children) validateExpression(child);
	}

	StringArray formals;
	GraphAST& ast;
	const metadata::Catalogue& catalogue;
};

} // namespace dsl
} // namespace scriptnode
