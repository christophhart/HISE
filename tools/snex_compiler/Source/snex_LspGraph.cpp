namespace snex::cli
{
namespace
{
// Return ordinary editor tokens so hover and completion share lookup, docs and replacement ranges.
mcl::TokenCollection::List graphMatches(const scriptnode::dsl::Compiler::Cursor& cursor,
	LspDocument::CompletionSession& session, mcl::CompletionContext& context,
	const juce::String& line, int start, int index, bool exact)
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
	if (cursor.statementStart)
	{
		if (cursor.braceDepth == 0)
			for (auto name : { "using", "define", "template", "network" }) keyword(name);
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
	if (cursor.kind == Cursor::Expression || cursor.kind == Cursor::Factory)
	{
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
	else if (cursor.kind == Cursor::Property)
	{
		if (auto node = catalogue.find(cursor.owner))
		{
			for (const auto& p : node->parameters)
			{
				const auto id = p.info.getId();
				add(id.removeCharacters(" \t\r\n"), Kind::Field, scriptnode::docs::markdown(*node, id));
			}
			if (node->oversampling.enabled()) add("Dynamic", Kind::Property, scriptnode::docs::markdown(*node, "Dynamic"));
			for (const auto& id : node->propertyIds()) add(id, Kind::Property, scriptnode::docs::markdown(*node, id));
		}
		for (auto id : { "Name", "Comment", "Folded", "NodeColour", "ShowParameters", "Bypassed" }) add(id, Kind::Property);
	}
	else if (cursor.kind == Cursor::Field)
	{
		for (auto id : { "Range", "Interval", "DefaultValue", "Value", "Unit", "Inverted" }) add(id, Kind::Field);
	}
	else if (cursor.key == "Unit")
	{
		for (auto id : { "hz", "ms", "tempo", "pan", "percent", "db" }) add(id, Kind::Value);
	}
	else if (auto node = catalogue.find(cursor.owner))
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
