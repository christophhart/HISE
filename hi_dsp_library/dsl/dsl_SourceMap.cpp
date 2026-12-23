namespace scriptnode
{
namespace dsl
{

void Compiler::SourceMap::initialise(const String& source)
{
	compiled = previous = source;
	std::map<int, int> uses;
	for (const auto& b : bindings) ++uses[b.range.getStart()];

	// A single edit must not change another instance or replace a macro in the original file.
	bindings.erase(std::remove_if(bindings.begin(), bindings.end(), [&](const Binding& b)
	{
		return uses[b.range.getStart()] != 1 || !b.target.hasProperty(b.property) ||
		       (b.property == PropertyIds::Value && (bool)b.target[PropertyIds::Automated]) ||
		       compiled.substring(b.range.getStart(), b.range.getEnd()) != b.literal;
	}), bindings.end());

	std::sort(bindings.begin(), bindings.end(), [](const Binding& a, const Binding& b)
	{
		return a.range.getStart() > b.range.getStart();
	});
	for (auto& b : bindings)
	{
		// Use the initialized node's actual value, including any runtime snapping.
		b.initial = b.target[b.property];
		b.replacement = b.literal;
	}

	uses.clear();
	for (const auto& a : annotations) ++uses[a.offset];
	annotations.erase(std::remove_if(annotations.begin(), annotations.end(), [&](const Annotation& a)
	{
		return uses[a.offset] != 1 || a.offset <= 0 || a.offset > compiled.length() ||
		       (a.bracket && compiled[a.offset] != ']');
	}), annotations.end());
	for (auto& a : annotations)
	{
		// Native properties are materialised by the node constructor, after NetworkWriter.
		auto properties = a.node.getChildWithName(PropertyIds::Properties);
		for (const auto& name : a.nested)
		{
			auto property = properties.getChildWithProperty(PropertyIds::ID, name);
			if (property.isValid()) a.fields.push_back({ property, PropertyIds::Value, name });
		}
		for (auto& f : a.fields) f.initial = f.target[f.property];
	}

	// Only move unique, contiguous authored terms. Reject macro expansions and generated topology.
	uses.clear();
	for (const auto& chain : chains)
		for (const auto& term : chain.terms) ++uses[term.range.getStart()];
	chains.erase(std::remove_if(chains.begin(), chains.end(), [&](const Chain& chain)
	{
		int end = -1;
		for (const auto& term : chain.terms)
		{
			const auto start = term.range.getStart();
			if (uses[start] != 1 || compiled.substring(start, term.range.getEnd()) != term.text) return true;
			if (end >= 0 && (start <= end || compiled.substring(end, start).trim() != "->")) return true;
			end = term.range.getEnd();
		}
		return false;
	}), chains.end());
}

bool Compiler::SourceMap::recordOrder(const ValueTree& nodes)
{
	for (auto& chain : chains)
	{
		if (chain.nodes != nodes) continue;
		const int prefix = chain.offlinePrefix.isValid() ? 1 : 0;
		if (prefix && nodes.getChild(0) != chain.offlinePrefix) return false;
		if (nodes.getNumChildren() != (int)chain.terms.size() + prefix) return false;
		std::vector<int> order(chain.terms.size());
		for (int i = 0; i < (int)chain.terms.size(); ++i)
		{
			const int index = nodes.indexOf(chain.terms[i].node) - prefix;
			if (index < 0) return false; // A removal, cross-parent move or unfinished drag.
			order[(size_t)index] = i;
		}
		if (order == chain.order) return false;
		chain.order = std::move(order);
		return true;
	}
	return false;
}

static String graphEditValue(const var& value, const Identifier& property, const String& literal)
{
	if (value.isVoid()) return {};
	if (literal == "true" || literal == "false" || value.isBool()) return (bool)value ? "true" : "false";
	if (literal.startsWithIgnoreCase("0x") || property == PropertyIds::NodeColour)
		return "0x" + String::toHexString((int)(int64)value).paddedLeft('0', 8).toUpperCase();
	if (literal.startsWithChar('"') || value.isString()) return JSON::toString(value.toString(), true);
	if (value.isInt() || value.isInt64()) return value.toString();
	if (value.isDouble() && std::isfinite((double)value)) return String((double)value);
	return {};
}

static bool isGraphFormula(const String& text)
{
	if (text.isEmpty() || text.containsAnyOf("{};\r\n") || text.contains("//") || text.contains("/*")) return false;
	try
	{
		GraphAST ast;
		GraphAST::Transform term;
		term.body.content = text;
		Evaluator evaluator(ast, term);
		return evaluator.classify() == GraphAST::Constant::Formula && evaluator.formula() == text;
	}
	catch (const TokenLocation::Error&) { return false; }
}

bool Compiler::SourceMap::record(const ValueTree& tree, const Identifier& property)
{
	for (auto& b : bindings)
	{
		if (tree != b.target || property != b.property) continue;
		const auto value = tree[property];
		if (value.isVoid() || (property == PropertyIds::Value && (bool)tree[PropertyIds::Automated])) return false;
		String text;
		if (value == b.initial) text = b.literal;
		else if (b.formulaBody)
		{
			text = value.toString().trim();
			if (!isGraphFormula(text)) return false;
		}
		else text = graphEditValue(value, property, b.literal);
		if (text.isEmpty() || text == b.replacement) return false;
		b.replacement = text;
		return true;
	}
	for (auto& a : annotations)
	{
		for (auto& f : a.fields)
		{
			if (tree != f.target || property != f.property) continue;
			if (property == PropertyIds::Value && (bool)tree[PropertyIds::Automated]) return false;
			const auto value = tree[property];
			const auto text = value == f.initial ? String() : graphEditValue(value, property, {});
			if (text == f.replacement) return false;
			f.replacement = text;
			return true;
		}
	}
	return false;
}

Result Compiler::SourceMap::apply(CodeDocument& document)
{
	struct Edit { Range<int> range; String text; };
	std::vector<Edit> edits;
	for (const auto& b : bindings)
		if (b.literal != b.replacement) edits.push_back({ b.range, b.replacement });
	for (const auto& a : annotations)
	{
		StringArray fields;
		for (const auto& f : a.fields)
			if (f.replacement.isNotEmpty()) fields.add(f.name + ":" + f.replacement);
		if (fields.isEmpty()) continue;
		auto text = fields.joinIntoString(", ");
		if (!a.bracket) text = "[" + text + "]";
		else
		{
			const auto prefix = compiled.substring(0, a.offset).trimEnd();
			if (!prefix.endsWithChar('[') && !prefix.endsWithChar(',')) text = ", " + text;
		}
		edits.push_back({ { a.offset, a.offset }, text });
	}

	// NetworkWriter visits children first. Collapse edited subexpressions into their enclosing
	// moves, keeping the original arrows and indentation in the destination slots.
	auto render = [&](Range<int> range, String text)
	{
		std::sort(edits.begin(), edits.end(), [](const Edit& a, const Edit& b)
		{
			return a.range.getStart() > b.range.getStart();
		});
		edits.erase(std::remove_if(edits.begin(), edits.end(), [&](const Edit& edit)
		{
			if (edit.range.getStart() < range.getStart() || edit.range.getEnd() > range.getEnd()) return false;
			text = text.replaceSection(edit.range.getStart() - range.getStart(), edit.range.getLength(), edit.text);
			return true;
		}), edits.end());
		return text;
	};
	for (const auto& chain : chains)
	{
		std::vector<Edit> moves;
		for (int i = 0; i < (int)chain.order.size(); ++i)
		{
			if (chain.order[i] == i) continue;
			const auto& term = chain.terms[chain.order[i]];
			auto text = render(term.range, term.text);
			const auto slot = chain.terms[i].range;
			// An opening brace directly after export would start a structured export.
			if (i == 0 && text.startsWithChar('{') && compiled.substring(0, slot.getStart()).trimEnd().endsWith("export"))
				text = "(" + text + ")";
			moves.push_back({ slot, text });
		}
		edits.insert(edits.end(), moves.begin(), moves.end());
	}
	auto generated = render({ 0, compiled.length() }, compiled);
	if (generated == previous) return Result::ok();

	const auto current = document.getAllContent();
	auto merged = generated;
	if (current != previous && current != generated)
	{
		// Only merge the latest visual delta, not every edit since F5.
		auto lines = StringArray::fromLines(current);
		hise::LineDiff::HashedDiff diff(StringArray::fromLines(previous), StringArray::fromLines(generated));
		try
		{
			diff.merge(lines);
		}
		catch (const hise::LineDiff::MergeError&)
		{
			return Result::fail("Graph edit conflicts with text changes. Document left unchanged.");
		}
		const String newline = current.contains("\r\n") ? "\r\n" : current.containsChar('\r') ? "\r" : "\n";
		merged = lines.joinIntoString(newline);
	}

	if (current != merged)
	{
		// CodeDocument::applyChanges normalizes line endings to the editor default. Keep the file's own.
		TextDiff diff(current, merged);
		document.newTransaction();
		for (const auto& edit : diff.changes)
		{
			if (edit.isDeletion()) document.deleteSection(edit.start, edit.start + edit.length);
			else document.insertText(edit.start, edit.insertedText);
		}
		document.newTransaction();
	}
	previous = generated;
	return Result::ok();
}

} // namespace dsl
} // namespace scriptnode
