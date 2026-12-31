#include "../../hi_dsp_library/dsl/dsl_Tokens.h"

namespace snex::debug
{
mcl::CompletionContext GraphCompletion::parse(const String& code, const String& line, int start, int index, bool exactMatch)
{
	cursor = Graph::cursorAt(code, index);
	if (!active())
	{
		auto begin = code.getCharPointer();
		return mcl::CompletionContext::parse(line, index - start, mcl::CompletionContext::inComment(begin, begin + start));
	}

	source = code;
	exact = exactMatch;
	mcl::CompletionContext context;
	if (cursor.kind == Graph::Cursor::Suppressed || (exact && !cursor.word.contains(index)))
	{
		cursor.kind = Graph::Cursor::Suppressed;
		context.isComment = true;
		return context;
	}
	context.replacementRange = cursor.word - start;
	input = line.substring(context.replacementRange.getStart(), exact ? context.replacementRange.getEnd() : index - start);
	context.input = input;
	context.triggerCompletion = (index > start && String(".[:$>@<").containsChar(line[index - start - 1])) ||
	                            (cursor.kind == Graph::Cursor::ConstantType && input.isEmpty());
	return context;
}

mcl::TokenCollection::List GraphCompletion::matches(const jit::Diagnostics::Report* report) const
{
	using Cursor = Graph::Cursor;
	using Token = mcl::TokenCollection::Token;
	using Kind = Token::CompletionItemKind;
	using Catalogue = scriptnode::metadata::Catalogue;
	mcl::TokenCollection::List matches;
	if (!active() || cursor.kind == Cursor::Suppressed) return matches;
	// MCL defers diagnostics while the popup is open. Editing only the current word leaves
	// the receiver offsets and declarations used by this query intact.
	auto compatible = [&](const String& previous)
	{
		if (previous == source) return true;
		const int start = cursor.word.getStart();
		const int oldEnd = previous.length() - (source.length() - cursor.word.getEnd());
		if (oldEnd < start || !previous.startsWith(source.substring(0, start)) ||
		    !previous.endsWith(source.substring(cursor.word.getEnd()))) return false;
		int first = start;
		if (start < oldEnd && previous[start] == source[start] && String("$#@.").containsChar(previous[start]))
			++first;
		for (auto c : previous.substring(first, oldEnd))
			if (!CharacterFunctions::isLetterOrDigit(c) && c != '_') return false;
		return true;
	};
	const Graph::Model* model = nullptr;
	if (report != nullptr && compatible(report->source.code))
		for (const auto& candidate : report->graphs)
			if (candidate.block.contains(cursor.word.getStart())) model = &candidate;
	auto add = [&](const juce::String& name, Kind kind, const juce::String& description = {})
	{
		if (exact ? name != input : !name.startsWithIgnoreCase(input)) return;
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
	if (cursor.kind == Cursor::ConstantType)
	{
		for (auto type : scriptnode::dsl::GraphToken::constantTypes)
			if (!cursor.parameters || String(type) == "value" || String(type) == "range") keyword(type);
		return matches;
	}
	if (cursor.kind == Cursor::Instance || cursor.kind == Cursor::PropertyClass)
	{
		if (!model) return matches;
		for (const auto& symbol : model->symbols)
		{
			if (symbol.declaration.intersects(cursor.word)) continue;
			if (cursor.kind == Cursor::Instance && symbol.definedInstance)
				add("@" + symbol.name, Kind::Variable, symbol.description);
			if (cursor.kind == Cursor::PropertyClass && symbol.kind == "class")
				add("." + symbol.name, Kind::Class, symbol.description);
		}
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
	// Keep named values out of empty choice lists. A typed prefix can still select a constant.
	if (model && (cursor.kind == Cursor::Expression || (cursor.kind == Cursor::Value && input.isNotEmpty())))
	{
		const int at = cursor.word.getStart();
		for (const auto& symbol : model->symbols)
		{
			if (symbol.declaration.contains(at)) continue;
			if (symbol.kind == "formal" && symbol.formalScope.contains(at) && symbol.declaration.getEnd() <= at)
				add(symbol.name, Kind::TypeParameter);
			else if (symbol.kind == "prototype" && cursor.kind == Cursor::Expression)
				add(symbol.name, Kind::TypeDefinition, symbol.description);
			else if ((symbol.kind == "constant" || symbol.kind == "range") && symbol.declaration.getEnd() <= at)
				add(symbol.name, Kind::Constant, symbol.description);
		}
	}
	if (!catalogue)
	{
		auto records = std::make_unique<Catalogue>();
		if (Catalogue::createBuiltin(*records).failed()) return matches;
		catalogue = std::move(records);
	}
	auto findNode = [&](const juce::String& name) -> const scriptnode::metadata::Node*
	{
		if (model)
			for (const auto& entry : model->imports)
				if (entry.first == name || entry.second.factoryPath == name) return &entry.second;
		if (!cursor.parameters)
			if (auto node = catalogue->findGraphWrapper(name)) return node;
		auto node = catalogue->find(name);
		return node && node->kind != scriptnode::metadata::Node::Wrapper ? node : nullptr;
	};
	if (cursor.kind == Cursor::Member)
	{
		if (!model) return matches;
		const auto* target = model->symbolAt(cursor.word.getStart() - cursor.owner.length() - 1);
		if (!target || target->kind != "node") return matches;
		if (!target->publicParameters.empty())
		{
			for (const auto& parameter : target->publicParameters)
				add(parameter.spelling, Kind::Field, parameter.description);
			return matches;
		}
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
		const auto* converter = catalogue->find("control.converter");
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
					add(s.name, Kind::Value, s.description);
		return matches;
	}
	auto addGraphValues = [&](const scriptnode::metadata::Node& node, const String& key)
	{
		const auto values = catalogue->getGraphArgumentValues(node, key);
		if (values.isEmpty()) return false;
		const auto help = scriptnode::docs::markdown(node, key);
		for (const auto& value : values) add(value, Kind::Value, help);
		return true;
	};
	if (cursor.kind == Cursor::Expression || cursor.kind == Cursor::Factory)
	{
		if (cursor.parameters) return matches;
		if (cursor.kind == Cursor::Expression && cursor.owner.isNotEmpty())
			if (auto node = catalogue->findGraphWrapper(cursor.owner))
				if (addGraphValues(*node, catalogue->getGraphArgumentName(*node))) return matches;
		if (cursor.kind == Cursor::Expression && model)
			for (const auto& entry : model->imports)
				add(entry.first, Kind::Class, scriptnode::docs::markdown(entry.second));
		juce::String last;
		for (const auto& entry : catalogue->entries())
		{
			const auto& node = entry.second;
			const auto family = entry.first.upToFirstOccurrenceOf(".", false, false);
			if (node.kind != scriptnode::metadata::Node::Leaf)
			{
				if (cursor.kind == Cursor::Factory && family == cursor.owner
				    && node.kind == scriptnode::metadata::Node::Wrapper && catalogue->findGraphWrapper(entry.first))
					keyword(entry.first.fromFirstOccurrenceOf(".", false, false));
				continue;
			}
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
		{
			keyword("empty");
			for (const auto& name : catalogue->getGraphWrappers()) keyword(name);
		}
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
			const auto argument = catalogue->getGraphArgumentName(*node);
			if (argument.isNotEmpty() && !node->findParameter(argument) && !node->findProperty(argument))
				add(argument, Kind::Property, scriptnode::docs::markdown(*node, argument));
			if (!catalogue->getGraphArgumentValues(*node, "Dynamic").isEmpty() && !node->findProperty("Dynamic"))
				add("Dynamic", Kind::Property, scriptnode::docs::markdown(*node, "Dynamic"));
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
		for (auto id : scriptnode::metadata::unitNames()) if (id != "none") add(id, Kind::Unit);
	}
	else if (auto node = findNode(cursor.owner))
	{
		if (addGraphValues(*node, cursor.key)) return matches;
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
