#include "snex_LspDocument.h"

namespace snex::cli
{
namespace
{
// Preprocessing preserves lines, but a macro expansion can change columns. Never jump to
// an unrelated token at a projected offset or manufacture a file for a native declaration.
juce::Range<int> declarationName(const LspDocument& doc, const hise::UriLocation& target, const juce::String& name)
{
	if (target.charIndex < 0 || !target.sameUriAndProcessorId(doc.source.baseLocation)) return {};
	const auto range = doc.positions.tokenRange(target);
	if (range.getStart() != target.charIndex || doc.source.code.substring(range.getStart(), range.getEnd()) != name)
		return {};
	return range;
}

int outlineKind(const hise::UriLocationTree& node)
{
	const auto category = node.category.toString();
	const auto parent = node.getParent();
	const bool member = parent != nullptr && parent->category == juce::Identifier("struct");
	if (category == "namespace") return 3;
	if (category == "struct") return 23;
	if (category == "enum") return 10;
	if (category == "constant") return 22; // EnumMember
	if (category == "alias") return 5;
	if (category == "function") return member ? 6 : 12;
	if (category == "variable")
	{
		if ((bool)node.data->getProperty("isConst")) return 14;
		return member ? 8 : 13;
	}
	return 0;
}
}

LspDocument::Json LspDocument::references(int index, bool includeDeclaration)
{
	Json matches = Json::array();
	for (const auto& model : analyse()->graphs)
		if (auto* symbol = model.symbolAt(index))
		{
			auto add = [&](juce::Range<int> range)
			{
				matches.push_back({ { "uri", uri }, { "range", lspRange(range) } });
			};
			if (includeDeclaration) add(symbol->declaration);
			for (auto range : symbol->uses) add(range);
			return matches;
		}
	return nullptr;
}

LspDocument::Json LspDocument::navigate(int line, int index, CompletionSession& session, bool definition, bool markdown)
{
	if (definition)
	{
		session.definitionPath.clear();
		session.definitionOwner.clear();
	}
	else
	{
		auto help = analyse()->testHelpAt(index);
		if (help.second.isNotEmpty())
			return { { "contents", { { "kind", "plaintext" }, { "value", help.second.toStdString() } } },
			         { "range", lspRange(help.first) } };
	}
	bool imported = false;
	for (const auto& model : analyse()->graphs)
	{
		if (!model.block.contains(index)) continue;
		// Imported aliases can also have a local symbol or cable. Prefer the shared exact token.
		imported = std::any_of(model.libraryUses.begin(), model.libraryUses.end(), [this, index](const auto& use)
		{
			return use.range.contains(index) && use.target && !isCurrentFile(use.target->location);
		});
		if (imported) break;
		if (definition)
		{
			if (const auto* s = model.symbolAt(index))
				return { { "uri", uri }, { "range", lspRange(s->declaration) } };
			break;
		}
		using Unit = scriptnode::metadata::Unit;
		auto unit = [](Unit u) { return u == Unit::None ? juce::String("unknown") : "$" + unitName(u); };
		juce::Range<int> range;
		juce::String info, parameterHelp;
		for (const auto& c : model.cables)
		{
			if (c.conversion.contains(index))
			{
				range = c.conversion;
				info << c.mode << "\nInput: " << unit(c.expected) << "\nOutput: " << unit(c.output);
				break;
			}
			if (!c.arrow.contains(index) && !c.endpoint.contains(index)) continue;
			if (c.endpoint.contains(index)) parameterHelp = c.parameterHelp;
			if (info.isEmpty())
			{
				range = c.arrow.contains(index) ? c.arrow : c.endpoint;
				info << "Source: " << c.source << "\nUnit: " << unit(c.input)
				     << "\nDomain: " << (c.normalised ? "Normalised" : "Raw");
				if (c.sourceRange.isNotEmpty()) info << "\nRange: " << c.sourceRange;
				if (c.origin != c.source) info << "\nInferred from: " << c.origin;
				if (c.raw) info << "\nAdapter: control.unscaler -> Raw";
			}
			info << "\nTarget: " << c.target << "  " << unit(c.expected)
			     << (c.unscaled ? "  Unscaled" : "  Scaled input") << " (" << c.targetRange << ")";
			if (!c.unscaled && (c.raw || !c.normalised)) info << "\nScaling: bypassed by raw source";
			if (c.matching) info << "\nInherited from " << c.target << ": default " << c.defaultValue;
			if (c.warning.isNotEmpty()) info << "\nWarning: " << c.warning;
		}
		if (info.isNotEmpty())
		{
			if (markdown) info = "```text\n" + info + "\n```";
			if (parameterHelp.isNotEmpty()) info = parameterHelp + "\n\n" + info;
			return { { "contents", { { "kind", markdown ? "markdown" : "plaintext" }, { "value", info.toStdString() } } },
			         { "range", lspRange(range) } };
		}
	}
	mcl::CompletionContext context;
	const auto candidates = matchesAt(line, index, session, context, true, false);
	const auto input = context.previousExpression + context.input;
	juce::StringArray descriptions;
	Json targets = Json::array();
	int bestRank = 0;
	for (auto token : candidates)
	{
		// Completion uses case-insensitive substring matching and may include a parameter list.
		const auto insertion = token->getCodeToInsert(input);
		if (!session.graphCompletion.active() && token->tokenContent != context.input &&
			insertion.upToFirstOccurrenceOf("(", false, false).upToFirstOccurrenceOf("<", false, false)
			!= context.input) continue;
		// Keep overloads at the best rank: imported binding, source declaration, builtin.
		const int rank = imported && !isCurrentFile(token->location) ? 2 : (token->location.charIndex >= 0 ? 1 : 0);
		if (rank < bestRank) continue;
		if (rank > bestRank)
		{
			descriptions.clear();
			targets.clear();
			bestRank = rank;
		}
		if (definition)
		{
			if (token->location.uri.isNotEmpty() && (token->location.uri != source.baseLocation.uri ||
			    (session.graphCompletion.active() && report->source.libraryOwner.isNotEmpty())))
			{
				auto target = libraryLocation(token->location, &session, token->declarationContext);
				if (!target.is_null()) targets.push_back(std::move(target));
				continue;
			}
			const auto range = declarationName(*this, token->location, context.input);
			if (range.isEmpty()) continue;
			if (range.contains(index)) return Json{ { "uri", uri }, { "range", lspRange(range) } };
			targets.push_back({ { "uri", uri }, { "range", lspRange(range) } });
		}
		else if (token->markdownDescription.isNotEmpty())
			descriptions.addIfNotAlreadyThere(token->markdownDescription);
	}
	if (definition)
	{
		if (targets.empty()) return nullptr;
		if (targets.size() == 1) return targets.front();
		return targets;
	}
	if (descriptions.isEmpty()) return nullptr;
	auto text = descriptions.joinIntoString("\n\n");
	if (!markdown)
	{
		text = text.replace("```cpp", "").removeCharacters("`").replace("\n> ", "\n").replace("**", "");
		if (text.startsWith("> ")) text = text.substring(2);
	}
	const auto range = context.replacementRange + positions.lineRange(line).getStart();
	return { { "contents", { { "kind", markdown ? "markdown" : "plaintext" }, { "value", text.toStdString() } } },
	         { "range", lspRange(range) } };
}

LspDocument::Json LspDocument::symbols(bool hierarchical)
{
	Json outline = Json::array();
	auto root = analyse()->rootScope;
	if (root == nullptr) return outline;
	const auto length = source.code.length();
	auto visit = [&](auto& recurse, const hise::UriLocationTree& parent, Json& output,
	                 juce::Range<int> bounds, const std::string& container) -> void
	{
		for (auto node : parent)
		{
			if (node->category == juce::Identifier("scope"))
			{
				recurse(recurse, *node, output, bounds, container);
				continue;
			}
			const int kind = outlineKind(*node);
			if (kind == 0 || !node->id.isValid()) continue;
			const auto name = node->id.toString();
			const auto selection = declarationName(*this, node->getTokenLocation(), name);
			if (selection.isEmpty() || !bounds.contains(selection)) continue;
			const auto label = name.toStdString();
			Json symbol = { { "name", label }, { "kind", kind } };
			if (!hierarchical)
			{
				symbol["location"] = { { "uri", uri }, { "range", lspRange(selection) } };
				if (!container.empty()) symbol["containerName"] = container;
				output.push_back(std::move(symbol));
				recurse(recurse, *node, output, bounds, label);
				continue;
			}
			int end = (int)node->data->getProperty("declarationEnd");
			if (end == 0 && node->hasRange()) end = node->closeLocation.charIndex;
			end = juce::jlimit(selection.getEnd(), bounds.getEnd(), end);
			if (end < bounds.getEnd() && source.code[end] == ';') ++end;
			auto p = source.code.getCharPointer() + end;
			while (end > selection.getEnd() && juce::CharacterFunctions::isWhitespace(*(p - 1)))
			{
				--p;
				--end;
			}
			const auto start = juce::jlimit(bounds.getStart(), selection.getStart(), node->charIndex);
			const juce::Range<int> extent(start, end);
			symbol["range"] = lspRange(extent);
			symbol["selectionRange"] = lspRange(selection);
			Json children = Json::array();
			recurse(recurse, *node, children, extent, label);
			if (!children.empty()) symbol["children"] = std::move(children);
			output.push_back(std::move(symbol));
		}
	};
	visit(visit, *root, outline, { 0, length }, {});
	return outline;
}
}
