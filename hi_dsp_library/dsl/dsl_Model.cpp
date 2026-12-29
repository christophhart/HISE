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

	void collect()
	{
		model.block = { input.locationAt(0).charIndex, input.locationAt(input.source.length()).charIndex };
		using Key = std::pair<int, String>;
		std::map<Key, size_t> bindings;
		auto add = [&](int scope, String name, String kind, int at, String prefix = {}) -> Model::Symbol&
		{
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
				s.factory = decl->second.expression.path;
				if (decl->second.isInstance)
				{
					s.kind = "node";
					s.definedInstance = true;
					bindings[{ -1, "@" + d.name }] = model.symbols.size() - 1;
				}
			}
			for (const auto& formal : d.formals)
				add(d.offset, formal.first, "formal", formal.second).formalScope = span(d.offset, d.end);
		}
		for (const auto& n : ast.names)
		{
			const auto* d = owner(n.offset);
			if (n.kind == "node" || n.kind == "parameter" || n.kind == "class")
				add(d ? d->offset : -1, n.name, n.kind, n.offset, n.kind == "class" ? "." : "@").factory = n.factory;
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
				const auto& factory = model.symbols[found->second].factory;
				auto proto = ast.declarations.find(factory);
				if (proto == ast.declarations.end()) continue;
				found = bindings.find({ proto->second.offset, "@" + n.name });
			}
			if (found != bindings.end())
				model.symbols[found->second].uses.push_back(span(n.offset, n.offset + n.name.length()));
		}
	}
};
} // namespace dsl
} // namespace scriptnode
