namespace scriptnode
{
namespace dsl
{
// Only the parser supplies name occurrences. Do not search comments, strings or inactive blocks.
struct ModelBuilder
{
	using Model = Compiler::Model;
	const Compiler::Input& input;
	Model& model;
	const GraphAST& ast;

	Range<int> span(int start, int end) const
	{
		if (start < 0 || end <= start) return {};
		const auto first = input.locationAt(start).charIndex;
		return { first, jmax(first, input.locationAt(end - 1).charIndex + 1) };
	}

	const GraphAST::Definition* owner(int at) const
	{
		for (const auto& d : ast.definitions)
			if (at >= d.offset && (!d.end || at < d.end)) return &d;
		return nullptr;
	}

	void document(Model::Symbol& symbol, const GraphAST::Comment& comment) const
	{
		// TokenIterator retains the opening delimiter but not the closing one.
		const auto& raw = comment.raw;
		symbol.comment = span(comment.offset, comment.offset + raw.length() + 2);

		using Parser = hise::JavadocParser;
		auto report = Parser::parse(raw + "*/", [&](int i) { return input.locationAt(comment.offset + i); });
		symbol.description = report.data[hise::javadoc::Keys::description].toString();
		symbol.documentation = std::make_shared<const Parser::Report>(std::move(report));
	}

	// Keep local offsets while collecting: macro expansion can map distinct declarations to one span.
	std::map<int, size_t> declarations;

	Model::Symbol* declaration(int at)
	{
		auto it = declarations.find(at);
		return it == declarations.end() ? nullptr : &model.symbols[it->second];
	}

	static String parameterText(const Model::Symbol* symbol, const String& id)
	{
		if (!symbol || !symbol->documentation) return {};
		using Keys = hise::javadoc::Keys;
		const auto members = symbol->documentation->data[Keys::members];
		if (auto* list = members.getArray())
			for (const auto& member : *list)
				if (member[Keys::kind].toString() == "param" && member[Keys::id].toString() == id)
				{
					auto text = member[Keys::description].toString();
					const auto details = member[Keys::details].toString();
					if (details.isNotEmpty()) text << "\n\n" << details;
					return text.trim();
				}
		return {};
	}

	String explicitHelp(const Model::Symbol* receiver, const GraphAST::Row& row)
	{
		auto text = parameterText(receiver, row.name);
		// Expansion frames can also contain unrelated enclosing components with the same input name.
		if (text.isEmpty())
			if (auto* definition = owner(row.offset)) text = parameterText(declaration(definition->offset), row.name);
		if (text.isEmpty())
			if (auto* symbol = declaration(row.offset)) text = symbol->description;
		return text;
	}

	template <class Lookup>
	void interfaces(const GraphAST& linked, const metadata::Catalogue& catalogue, Lookup lookup)
	{
		using Row = GraphAST::Row;
		using Node = GraphAST::Expression;
		auto help = [&](const Model::Symbol* receiver, const Row* row) -> String
		{
			std::set<const Row*> seen;
			while (row && seen.insert(row).second)
			{
				auto text = explicitHelp(receiver, *row);
				if (text.isNotEmpty()) return text;
				if (row->outputs.size() != 1 || row->outputs.front().empty()) break;
				const auto& first = row->outputs.front().front();
				if (!first.matchInput || !first.reference || !first.next.empty() || !first.assertions.empty()) break;
				String id;
				const auto* target = lookup(first, id);
				if (!target || target->internalKey.isNotEmpty()) break;
				row = target->parameter(id);
				if (!row) break;
				receiver = declaration(target->offset);
				if (auto* factory = catalogue.find(target->path); factory && factory->findParameter(id))
				{
					text = parameterText(receiver, id);
					return text.isNotEmpty() ? text : docs::markdown(*factory, id);
				}
			}
			return {};
		};
		auto publish = [&](Model::Symbol* receiver, const std::vector<Row>& rows)
		{
			if (!receiver || receiver->kind != "node") return;
			receiver->publicParameters.clear();
			for (const auto& row : rows)
				if (row.kind == Row::Parameter)
				{
					const auto name = NetworkHelpers::spelling(row.name);
					receiver->parameterIds.addIfNotAlreadyThere(row.name);
					receiver->publicParameters.push_back({ name, help(receiver, &row) });
				}
		};
		auto visit = [&](auto& self, const Node& node) -> void
		{
			if (node.explicitId && !node.rows.empty()) publish(declaration(node.offset), node.rows);
			for (const auto& child : node.children) self(self, child);
		};
		visit(visit, linked.graph);
		// A directly exported structured instance moves its public rows to the graph root.
		for (const auto& row : linked.rows)
			if (!row.trace.empty())
			{
				publish(declaration(row.trace.front().second), linked.rows);
				break;
			}
	}

	void collect()
	{
		model.block = { input.locationAt(0).charIndex, input.locationAt(input.source.length()).charIndex };
		for (const auto& test : ast.tests)
		{
			// Use the parser's run / using documentation without building a disposable test network.
			const auto label = test.description.isEmpty() && test.suiteName.isEmpty()
				? input.source.substring(test.offset, test.end) : test.description;
			auto range = span(test.offset, test.end);
			if (test.suiteName.isEmpty()) range.setEnd(range.getStart() + 3);
			model.testHelp.push_back({ range, label, test.suiteName });
			auto collectProbes = [&](auto& self, const GraphAST::Outputs& outputs) -> void
			{
				for (const auto& slot : outputs)
					for (const auto& stage : slot)
					{
						if (stage.probe)
						{
							auto text = label + ": " + stage.probe->label;
							model.testHelp.push_back({ span(stage.offset, stage.end), text, {} });
						}
						self(self, stage.next);
					}
			};
			collectProbes(collectProbes, test.input.outputs);
		}
		using Key = std::pair<int, String>;
		std::map<Key, size_t> bindings;
		auto add = [&](int scope, String name, String kind, int at, String prefix = {}) -> Model::Symbol&
		{
			declarations[at] = model.symbols.size();
			bindings[{ scope, prefix + name }] = model.symbols.size();
			auto& s = model.symbols.emplace_back();
			s.name = name;
			s.kind = kind;
			s.declaration = span(at, at + name.length());
			if (auto it = ast.declarationComments.find(at); it != ast.declarationComments.end())
				document(s, it->second);
			return s;
		};
		for (const auto& entry : ast.imports)
			add(-1, entry.first, "import", entry.second).factory = entry.first;
		for (const auto& d : ast.definitions)
		{
			auto& s = add(-1, d.name, "prototype", d.offset);
			if (auto it = ast.constants.find(d.name); it != ast.constants.end())
			{
				s.kind = "constant";
				if (it->second.kind == GraphAST::Constant::Range)
				{
					s.kind = "range";
					s.unit = it->second.rangeUnit;
					if (it->second.trace.size() > 1)
						s.unit = ast.constants.at(it->second.trace.back().first).rangeUnit;
				}
			}
			else if (auto decl = ast.declarations.find(d.name); decl != ast.declarations.end())
			{
				if (!decl->second.structured) s.factory = decl->second.expression.path;
				if (decl->second.isInstance)
				{
					s.kind = "node";
					s.definedInstance = true;
					bindings[{ -1, "@" + d.name }] = model.symbols.size() - 1;
				}
			}
			if (s.documentation)
			{
				for (const auto& formal : d.formals) s.parameterIds.add(formal.first);
				if (auto it = ast.declarations.find(d.name); it != ast.declarations.end())
					for (const auto& p : it->second.properties)
						if (p.key == "Parameters" && p.collection)
							for (const auto& row : *p.collection)
							{
								const auto* id = GraphAST::find(row.properties, "ID");
								s.parameterIds.add(id ? id->value.toString() : row.name);
							}
			}
			for (const auto& formal : d.formals)
				add(d.offset, formal.first, "formal", formal.second).formalScope = span(d.offset, d.end);
		}
		for (const auto& n : ast.names)
		{
			const auto* d = owner(n.offset);
			if (n.kind == "node" || n.kind == "parameter" || n.kind == "class")
			{
				if (n.placement >= 0) declarations[n.placement] = model.symbols.size();
				add(d ? d->offset : -1, n.name, n.kind, n.offset, n.kind == "class" ? "." : "@").factory = n.factory;
			}
		}
		for (const auto& n : ast.names)
		{
			if (n.kind.isNotEmpty() && n.kind != "@" && n.kind != "." && n.kind != "member") continue;
			const auto* d = owner(n.offset);
			const bool member = n.kind == "member";
			const auto key = member ? "@" + n.factory : n.kind + n.name;
			auto found = bindings.find({ d ? d->offset : -1, key });
			if (found == bindings.end()) found = bindings.find({ -1, key });
			if (member && found != bindings.end())
			{
				const auto& receiver = model.symbols[found->second];
				auto proto = ast.declarations.find(receiver.definedInstance ? receiver.name : receiver.factory);
				std::set<int> seen;
				while (proto != ast.declarations.end() && !proto->second.structured)
				{
					if (!seen.insert(proto->second.offset).second) break;
					proto = ast.declarations.find(proto->second.expression.path);
				}
				if (proto == ast.declarations.end() || !proto->second.structured) continue;
				found = bindings.find({ proto->second.offset, "@" + n.name });
			}
			if (found != bindings.end())
				model.symbols[found->second].uses.push_back(span(n.offset, n.offset + n.name.length()));
		}
	}
};

Compiler::Model Compiler::authorModel(Bindings& bound)
{
	Model model;
	model.graphId = bound.definition.graphId;
	model.libraryScope = std::move(bound.scope);
	model.libraryUses = std::move(bound.uses);
	if (bound.syntax) ModelBuilder { bound.definition, model, *bound.syntax }.collect();
	return model;
}
} // namespace dsl
} // namespace scriptnode
