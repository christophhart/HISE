namespace snex::cli
{
namespace
{
// Return ordinary editor tokens so hover and completion share lookup, docs and replacement ranges.
mcl::TokenCollection::List graphMatches(const scriptnode::dsl::Compiler::Cursor& cursor,
	LspDocument::CompletionSession& session, mcl::CompletionContext& context,
	const juce::String& line, int start, int index, bool exact, const scriptnode::dsl::Compiler::Model* model)
{
	using Cursor = scriptnode::dsl::Compiler::Cursor;
	using Token = mcl::TokenCollection::Token;
	using Kind = Token::CompletionItemKind;
	using Catalogue = scriptnode::metadata::Catalogue;
	mcl::TokenCollection::List matches;
	if (cursor.kind == Cursor::Suppressed || (exact && !cursor.word.contains(index))) return matches;
	context.replacementRange = cursor.word - start;
	context.input = line.substring(context.replacementRange.getStart(),
		exact ? context.replacementRange.getEnd() : index - start);
	auto add = [&](const juce::String& name, Kind kind, const juce::String& description = {})
	{
		if (exact ? name != context.input : !name.startsWithIgnoreCase(context.input)) return;
		auto token = new Token(name);
		token->kind = kind;
		token->markdownDescription = description;
		matches.add(token);
	};
	auto keyword = [&](const juce::String& name)
	{
		add(name, Kind::Keyword, scriptnode::docs::graphKeyword(name));
	};
	if (cursor.kind == Cursor::Directive)
	{
		keyword(cursor.key);
		return matches;
	}
	if (cursor.importing)
	{
		if (model) for (const auto& name : model->availableImports) add(name, Kind::Class);
		return matches;
	}
	if (cursor.statementStart && cursor.parameters)
	{
		if (cursor.braceDepth == 0) for (auto name : { "using", "const", "export" }) keyword(name);
		return matches;
	}
	if (cursor.statementStart)
	{
		if (cursor.braceDepth == 0)
			for (auto name : { "using", "define", "template", "import", "export", "const" }) keyword(name);
		else if (cursor.braceDepth == 1)
			for (auto name : { "Graph", "Parameters", "Connections", "ExternalData" }) keyword(name);
	}
	if (!session.graphCatalogue)
	{
		auto records = std::make_unique<Catalogue>();
		if (Catalogue::createBuiltin(*records).failed()) return matches;
		session.graphCatalogue = std::move(records);
	}
	const auto& catalogue = *session.graphCatalogue;
	auto findNode = [&](const juce::String& name) -> const scriptnode::metadata::Node*
	{
		if (model)
			for (const auto& entry : model->imports)
				if (entry.first == name || entry.second.factoryPath == name) return &entry.second;
		return catalogue.find(name);
	};
	if (cursor.kind == Cursor::Member)
	{
		if (!model) return matches;
		const auto* target = model->symbolAt(cursor.word.getStart() - cursor.owner.length() - 1);
		if (!target || target->kind != "node") return matches;
		if (auto* node = findNode(target->factory))
			for (const auto& p : node->parameters)
			{
				const auto id = p.info.getId();
				add(id.removeCharacters(" \t\r\n"), Kind::Field, scriptnode::docs::markdown(*node, id));
			}
		return matches;
	}
	if (cursor.kind == Cursor::UnitLiteral || cursor.kind == Cursor::Conversion || cursor.kind == Cursor::FormulaOutput)
	{
		using namespace scriptnode::metadata;
		if (cursor.kind != Cursor::Conversion)
		{
			for (auto name : unitNames()) if (name != "none") add("$" + name, Kind::Value);
			add("$any", Kind::Value);
			return matches;
		}
		auto from = parseUnit(cursor.owner);
		const auto* converter = catalogue.find("control.converter");
		if (model)
			for (const auto& symbol : model->symbols)
				if (symbol.kind == "range" && symbol.name == cursor.owner)
				{
					from = symbol.unit;
					add("$norm", Kind::Value);
					add("$midiNorm", Kind::Value);
				}
		if (converter)
			for (const auto& mode : converter->conversions)
				if (mode.input == from) add("$" + unitName(mode.output), Kind::Value, mode.mode);
		if (model && converter)
			for (const auto& s : model->symbols)
				if (s.kind == "range" && (from == Unit::Norm || from == Unit::MidiNorm || converter->conversion(from, s.unit)))
					add(s.name, Kind::Value);
		return matches;
	}
	if (cursor.kind == Cursor::Expression || cursor.kind == Cursor::Factory)
	{
		if (cursor.parameters) return matches;
		if (cursor.kind == Cursor::Expression && model)
			for (const auto& entry : model->imports)
				add(entry.first, Kind::Class, scriptnode::docs::markdown(entry.second));
		juce::String last;
		for (const auto& entry : catalogue.entries())
		{
			const auto& node = entry.second;
			if (node.kind != scriptnode::metadata::Node::Leaf) continue;
			const auto family = entry.first.upToFirstOccurrenceOf(".", false, false);
			if (cursor.kind == Cursor::Expression && family != last)
			{
				add(family, Kind::Namespace);
				last = family;
			}
			else if (cursor.kind == Cursor::Factory && family == cursor.owner)
				add(entry.first.fromFirstOccurrenceOf(".", false, false), Kind::Class,
					scriptnode::docs::markdown(node));
		}
		if (cursor.kind == Cursor::Expression)
			for (auto name : { "chain", "empty", "frame", "fix_block", "modchain", "offline", "oversample", "soft_bypass" })
				keyword(name);
	}
	else if (cursor.kind == Cursor::Property || (cursor.kind == Cursor::Field && findNode(cursor.owner)))
	{
		if (auto node = findNode(cursor.owner))
		{
			for (const auto& p : node->parameters)
			{
				const auto id = p.info.getId();
				add(id.removeCharacters(" \t\r\n"), Kind::Field, scriptnode::docs::markdown(*node, id));
			}
			if (node->oversampling.enabled()) add("Dynamic", Kind::Property, scriptnode::docs::markdown(*node, "Dynamic"));
			for (const auto& id : node->propertyIds()) add(id, Kind::Property, scriptnode::docs::markdown(*node, id));
		}
		for (auto id : { "Name", "Comment", "Folded", "Locked", "NodeColour", "ShowParameters", "Bypassed" }) add(id, Kind::Property);
	}
	else if (cursor.kind == Cursor::Field)
	{
		for (auto id : { "Range", "Interval", "DefaultValue", "Unit", "Inverted" }) add(id, Kind::Field);
		add(cursor.parameters ? "ID" : "Value", Kind::Field);
	}
	else if (cursor.key == "Unit")
	{
		for (auto id : scriptnode::metadata::unitNames()) if (id != "none") add(id, Kind::Value);
	}
	else if (auto node = findNode(cursor.owner))
	{
		if (node->oversampling.enabled() && (cursor.key == "Factor" || cursor.key == "Dynamic"))
		{
			auto help = scriptnode::docs::markdown(*node, cursor.key);
			if (cursor.key == "Factor")
				for (int i = 1; i <= node->oversampling.fixedFactories.size(); ++i)
					add(juce::String(1 << i), Kind::Value, help);
			else
				add("true", Kind::Value, help);
			return matches;
		}
		auto names = node->propertyValues(cursor.key);
		for (const auto& p : node->parameters)
			if (p.info.getId().removeCharacters(" \t\r\n") == cursor.key && p.hasIndexedChoices()) names = p.names;
		for (int i = 0; i < names.size(); ++i)
		{
			auto symbol = scriptnode::metadata::Choices::symbol(names, i);
			add(symbol.isEmpty() ? juce::JSON::toString(juce::var(names[i]), true) : symbol, Kind::Value,
			    scriptnode::docs::markdown(*node, cursor.key));
		}
	}
	return matches;
}
}
}
