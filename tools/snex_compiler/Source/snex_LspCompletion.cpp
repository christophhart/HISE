#include "snex_LspDocument.h"
#include <set>
#include "snex_LspGraph.cpp"

namespace snex::cli
{
namespace
{
using CompletionKind = mcl::TokenCollection::Token::CompletionItemKind;

int lspCompletionKind(CompletionKind kind)
{
	switch (kind)
	{
	case CompletionKind::Namespace: return 9; // Module
	case CompletionKind::Macro: return 21; // Constant
	case CompletionKind::TypeDefinition: return 7; // Class
	case CompletionKind::None: return 1;
	default: return static_cast<int>(kind);
	}
}

juce::String escapeSnippet(const juce::String& text)
{
	return text.replace("\\", "\\\\").replace("$", "\\$").replace("}", "\\}");
}

// Translate the editor's selectable arguments into LSP tab stops, not literal SNEX declarations.
juce::String completionSnippet(const juce::String& insertion, const juce::Array<juce::Range<int>>& ranges)
{
	juce::String snippet;
	int offset = 0, number = 1;
	for (const auto range : ranges)
	{
		if (range.getStart() < offset || range.getEnd() > insertion.length())
			return {};
		snippet << escapeSnippet(insertion.substring(offset, range.getStart()));
		snippet << "${" << number++ << ":" << escapeSnippet(insertion.substring(range.getStart(), range.getEnd())) << "}";
		offset = range.getEnd();
	}
	return snippet << escapeSnippet(insertion.substring(offset)) << "$0";
}
}

mcl::TokenCollection::List LspDocument::matchesAt(int line, int index, CompletionSession& session,
	mcl::CompletionContext& context, bool exact, bool colonTrigger)
{
	const auto row = positions.lineRange(line);
	const auto column = index - row.getStart();
	const auto begin = source.code.getCharPointer();
	const auto start = begin + row.getStart();
	const juce::String text(start, start + row.getLength());
	const auto graph = scriptnode::dsl::Compiler::cursorAt(source.code, index);
	if (graph.kind != scriptnode::dsl::Compiler::Cursor::Outside)
	{
		const scriptnode::dsl::Compiler::Model* model = nullptr;
		for (const auto& candidate : analyse()->graphs)
			if (candidate.block.contains(index)) model = &candidate;
		return graphMatches(graph, session, context, text, row.getStart(), index, exact, model);
	}
	if (colonTrigger && (column < 2 || text.substring(column - 2, column) != "::"))
		return {};

	context = mcl::CompletionContext::parse(text, column, mcl::CompletionContext::inComment(begin, start));
	if (context.isComment || (exact && !context.replacementRange.contains(column)))
		return {};

	if (completionTokens == nullptr)
	{
		auto snapshot = analyse();
		completionTokens = new mcl::TokenCollection("SNEX");
		debug::addCompletionProviders(*completionTokens, [snapshot] { return snapshot->rootScope; },
		                              [snapshot] { return snapshot->source.code; }, &session.builtins, snapshot.get());
		completionTokens->rebuild();
	}

	auto cursor = source.baseLocation;
	const int lookup = exact ? context.replacementRange.getEnd() : column;
	cursor.charIndex = row.getStart() + lookup;
	cursor.line = line + 1;
	cursor.col = lookup + 1;
	const auto& receiver = context.previousExpression;
	const auto candidates = completionTokens->getTokens(cursor, receiver);
	const auto prefix = text.substring(context.replacementRange.getStart(), lookup);
	return mcl::TokenCollection::filter(candidates, prefix, receiver, line);
}

LspDocument::Json LspDocument::complete(int line, int index, CompletionSession& session, bool colonTrigger)
{
	Json items = Json::array();
	mcl::CompletionContext context;
	const auto matches = matchesAt(line, index, session, context, false, colonTrigger);
	if (matches.isEmpty()) return items;
	const auto row = positions.lineRange(line);
	const auto replacement = context.replacementRange;
	const auto& receiver = context.previousExpression;
	const auto prefix = context.input.substring(0, index - row.getStart() - replacement.getStart());
	const auto editRange = lspRange(replacement + row.getStart());
	const auto input = receiver + prefix;
	std::set<std::pair<juce::String, juce::String>> seen;
	for (auto token : matches)
	{
		const auto data = token->getLspDiagnosticObject(input);
		const auto insertion = data->getProperty("insertText").toString();
		auto label = data->getProperty("label").toString();
		if (label.isEmpty() || insertion.isEmpty() || !seen.emplace(label, insertion).second)
			continue;

		auto detail = data->getProperty("detail").toString();
		const auto paren = insertion.indexOfChar('(');
		const auto angle = insertion.indexOfChar('<');
		const int opening = paren < 0 ? angle : (angle < 0 ? paren : juce::jmin(paren, angle));
		if (opening > 0)
		{
			detail = label == token->tokenContent && label.containsChar('(') ? label : insertion;
			label = insertion.substring(0, opening);
		}

		int format = 1;
		auto newText = insertion;
		if (opening > 0 && source.code[row.getStart() + replacement.getEnd()] == insertion[opening])
			newText = label;
		else if (opening > 0)
		{
			const auto ranges = token->getSelectionRangeAfterInsert(input);
			if (!ranges.isEmpty())
			{
				const auto snippet = session.snippets ? completionSnippet(insertion, ranges) : juce::String();
				if (snippet.isNotEmpty())
				{
					newText = snippet;
					format = 2;
				}
				else
					newText = label + (opening == paren ? "()" : "<>");
			}
		}

		Json item = { { "label", label.toStdString() }, { "kind", lspCompletionKind(token->kind) },
		              { "sortText", juce::String((int)items.size()).paddedLeft('0', 5).toStdString() },
		              { "insertTextFormat", format },
		              { "textEdit", { { "range", editRange }, { "newText", newText.toStdString() } } } };
		if (detail.isNotEmpty())
			item["detail"] = detail.toStdString();
		const auto& doc = token->markdownDescription;
		if (doc.isNotEmpty())
		{
			if (session.markdown)
				item["documentation"] = { { "kind", "markdown" }, { "value", doc.toStdString() } };
			else
				item["documentation"] = doc.removeCharacters("`").toStdString();
		}
		items.push_back(std::move(item));
	}
	return items;
}
}
