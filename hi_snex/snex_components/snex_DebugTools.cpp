/*  ===========================================================================
*
*   This file is part of HISE.
*   Copyright 2016 Christoph Hart
*
*   HISE is free software: you can redistribute it and/or modify
*   it under the terms of the GNU General Public License as published by
*   the Free Software Foundation, either version 3 of the License, or
*   (at your option any later version.
*
*   HISE is distributed in the hope that it will be useful,
*   but WITHOUT ANY WARRANTY; without even the implied warranty of
*   MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
*   GNU General Public License for more details.
*
*   You should have received a copy of the GNU General Public License
*   along with HISE.  If not, see <http://www.gnu.org/licenses/>.
*
*   Commercial licences for using HISE in an closed source project are
*   available on request. Please visit the project's website to get more
*   information about commercial licencing:
*
*   http://www.hartinstruments.net/hise/
*
*   HISE is based on the JUCE library,
*   which also must be licenced for commercial applications:
*
*   http://www.juce.com
*
*   ===========================================================================
*/


namespace snex {
using namespace juce;


namespace
{
String formatCompletionMarkdown(const String& signature, const String& documentation)
{
	String result = "> `" + signature + "`";
	if (documentation.isNotEmpty())
		result << "  \n" << documentation;
	return result;
}

bool isInternalType(const StructType& type)
{
#if HISE_INCLUDE_SNEX_API_DOCS
	return type.internalApi;
#else
	ignoreUnused(type);
	return false;
#endif
}

struct BuiltinSymbol : public mcl::TokenCollection::Token
{
	BuiltinSymbol(const String& name, const String& prefix, CompletionItemKind symbolKind, const String& help,
	              bool internal = false) :
		Token(name), receiver(prefix)
	{
		inspectionOnly = internal;
		kind = symbolKind;
		markdownDescription = help;
		c = debug::FourColourScheme::getColour(debug::FourColourScheme::Classes);
	}

	bool matches(const String& input, const String& previousToken, int) const override
	{
		return previousToken == receiver && matchesInput(input, tokenContent);
	}

#if HISE_INCLUDE_SNEX_API_DOCS
	static void addSymbols(mcl::TokenCollection::List& tokens, const docs::Class& owner, const String& prefix)
	{
		auto metadata = owner.toMetadata(docs::DocumentationContext::Autocomplete);
		for (auto directive : { "$constants", "$aliases" })
		{
			auto group = docs::Helpers::find(*metadata, directive);
			if (group == nullptr) continue;
			const bool alias = group->id == Identifier("$aliases");
			for (auto field : group->children)
			{
				auto name = field->id.toString();
				String signature;
				if (alias)
					signature << "using " << name << " = " << field->typeString;
				else
				{
					signature << "const " << field->typeString << " " << prefix << name;
					if (!field->defaultValue.isVoid()) signature << " = " << field->defaultValue.toString();
				}
				auto kind = alias ? CompletionItemKind::TypeDefinition : CompletionItemKind::Constant;
				tokens.add(new BuiltinSymbol(name, prefix, kind,
					formatCompletionMarkdown(signature, field->description), field->isInternal()));
			}
		}
	}
#endif

	const String receiver;
};

struct QualifiedFunction : public mcl::TokenCollection::Token
{
	QualifiedFunction(const jit::FunctionData& f, const String& prefix, bool internalOwner = false) :
		Token(f.getSignature({}, false).replace("Math::", "Math.")), receiver(prefix)
	{
		inspectionOnly = internalOwner;
#if HISE_INCLUDE_SNEX_API_DOCS
		inspectionOnly |= f.documentation && f.documentation->isInternal();
#endif
		kind = CompletionItemKind::Function;
		markdownDescription = formatCompletionMarkdown(tokenContent, f.getDocumentation(true));
		c = debug::FourColourScheme::getColour(debug::FourColourScheme::Method);
	}

	bool matches(const String& input, const String& previousToken, int) const override
	{
		return previousToken == receiver && matchesInput(input, getCodeToInsert(""));
	}

	String getCodeToInsert(const String&) const override
	{
		return tokenContent.fromFirstOccurrenceOf(receiver, false, false);
	}

	const String receiver;
};
} // namespace

void debug::MathFunctionProvider::addTokens(mcl::TokenCollection::List& l)
{
	ComplexType::Ptr bt = new DynType(TypeInfo(Types::ID::Float));
	FunctionClass::Ptr fc = new snex::jit::MathFunctions(false, bt);
#if HISE_INCLUDE_SNEX_API_DOCS
	BuiltinSymbol::addSymbols(l, docs::Math::constants(), "Math.");
#endif

	// Each overload contributes an ID, but a single lookup returns the whole overload set.
	Array<NamespacedIdentifier> seen;
	for (const auto& id : fc->getFunctionIds())
	{
		if (seen.contains(id))
			continue;
		seen.add(id);
		Array<FunctionData> matches;
		fc->addMatchingFunctions(matches, id);
		for (const auto& f : matches)
			l.add(new QualifiedFunction(f, "Math."));
	}
}

void debug::PreprocessorMacroProvider::addTokens(mcl::TokenCollection::List& tokens)
{
	Preprocessor p(getSource());

	p.addDefinitionsFromScope(GlobalScope::getDefaultDefinitions());

	try
	{
		p.process();
	}
	catch (ParserHelpers::Error& e)
	{
		DBG(e.toString());
		ignoreUnused(e);
	}

	for (auto ad : p.getAutocompleteData())
	{
		tokens.add(new PreprocessorToken(ad.name, ad.codeToInsert, ad.description, ad.lineNumber));
	}
}

void debug::ExternalTypeProvider::addTokens(mcl::TokenCollection::List& tokens)
{
	GlobalScope scope;
	Compiler compiler(scope);
	Types::SnexObjectDatabase::registerObjects(compiler, 2, {});

#if HISE_INCLUDE_SNEX_API_DOCS
	BuiltinSymbol::addSymbols(tokens, docs::Globals::create(), {});
#endif
	if (auto builtins = compiler.getInbuiltFunctionClass())
	{
		for (const auto& id : builtins->getFunctionIds())
		{
			if (id.getParent().toString() != "ranges")
				continue;
			Array<FunctionData> matches;
			builtins->addMatchingFunctions(matches, id);
			for (const auto& f : matches)
				tokens.add(new QualifiedFunction(f, "ranges::"));
		}
	}

	StringArray names;
	for (auto type : compiler.getNamespaceHandler().getComplexTypeList())
	{
		if (auto* st = dynamic_cast<StructType*>(type))
		{
			if (!st->getTemplateInstanceParameters().isEmpty() || !st->id.isValid())
				continue;

			auto name = st->id.toString();
			if (!names.contains(name))
			{
				names.add(name);
				tokens.add(new ExternalTypeToken(name, st->apiDescription, isInternalType(*st)));
				if (name.contains("::"))
				{
					tokens.add(new BuiltinSymbol(name.fromLastOccurrenceOf("::", false, false),
						name.upToLastOccurrenceOf("::", true, false), ExternalTypeToken::CompletionItemKind::Struct,
						st->apiDescription, isInternalType(*st)));
					// Nested built-in types such as ranges::Identity also expose static calls without an instance.
					FunctionClass::Ptr functions = st->getFunctionClass();
					if (functions == nullptr) continue;
					Array<NamespacedIdentifier> seen;
					for (auto id : functions->getFunctionIds())
					{
						if (!seen.addIfNotAlreadyThere(id) ||
							st->getMethodVisibility(id.getIdentifier()) != NamespaceHandler::Visibility::Public) continue;
						Array<FunctionData> matches;
						functions->addMatchingFunctions(matches, id);
						for (const auto& f : matches)
							if (f.returnType.isStatic())
								tokens.add(new QualifiedFunction(f, name + "::", isInternalType(*st)));
					}
				}
			}
		}
	}
}

void debug::TemplateProvider::addTokens(mcl::TokenCollection::List& tokens)
{
	GlobalScope s;
	Compiler c(s);
	Types::SnexObjectDatabase::registerObjects(c, 2, {});

	ApiDatabase::Instance db;

	for (auto id : c.getNamespaceHandler().getTemplateClassTypes())
	{
		auto nt = new TemplateToken(id);
		tokens.add(nt);

		if (nt->markdownDescription.isEmpty())
			db->addDocumentation(nt, id.id.id, {});
	}
}

#if !HISE_NO_GUI_TOOLS
#if HISE_INCLUDE_GRAPH_PREPROCESSOR
const debug::SnexLanguageManager::Ligatures* debug::SnexLanguageManager::getLigatures(int token) const
{
	if (token != SnexTokeniser::graphConnection && token != CPlusPlusCodeTokeniser::tokenType_operator)
		return nullptr;

	// Draw once on a 10 x 18 grid per character, then normalise to MCL's actual font cells.
	static const Ligatures shapes = []
	{
		Ligatures result;
		Path strokes;
		auto line = [&](float x1, float y1, float x2, float y2)
		{
			strokes.startNewSubPath(x1, y1);
			strokes.lineTo(x2, y2);
		};
		auto add = [&](const char* text, float scale = 1.0f)
		{
			Path outline;
			PathStrokeType(1.35f, PathStrokeType::curved, PathStrokeType::rounded)
				.createStrokedPath(outline, strokes);
			const auto centre = outline.getBounds().getCentre();
			outline.applyTransform(AffineTransform::scale(scale, scale, centre.x, centre.y)
			                       .scaled(0.1f, 1.0f / 18.0f));
			result.add({ text, std::move(outline) });
			strokes.clear();
		};
		auto head = [&](float tip, float inset)
		{
			line(tip + inset, 5.5f, tip, 10.0f);
			strokes.lineTo(tip + inset, 14.5f);
		};
		auto rails = [&](float start, float end)
		{
			line(start, 8.5f, end, 8.5f);
			line(start, 11.5f, end, 11.5f);
		};

		head(2, 5);
		head(28, -5);
		rails(4, 26);
		add("<=>");
		line(4, 5.5f, 4, 14.5f);
		rails(4, 26);
		head(28, -5);
		add("|=>");
		line(2, 10, 18, 10);
		head(18, -5);
		add("->");
		rails(2, 16);
		head(18, -5);
		add("=>");
		rails(3, 17);
		line(7, 15, 13, 5);
		constexpr float comparisonScale = 0.9f;
		add("!=", comparisonScale);
		rails(2, 18);
		add("==", comparisonScale);
		for (bool less : { true, false })
		{
			float tip = less ? 4 : 16;
			line(20 - tip, 5, tip, 8.5f);
			strokes.lineTo(20 - tip, 12);
			line(4, 15, 16, 15);
			add(less ? "<=" : ">=", comparisonScale);
		}
		return result;
	}();
	return &shapes;
}
#endif

CodeEditorComponent::ColourScheme debug::SnexLanguageManager::createColourScheme()
{
	CodeEditorComponent::ColourScheme scheme;
	scheme.set("Error", Colour(0xFFFF8888));
	scheme.set("Comment", Colour(0xFF88CC88));
	scheme.set("Keyword", Colour(0xFFBBBBFF));
	scheme.set("Operator", Colour(0xFFBBBBBB));
	scheme.set("Identifier", Colour(0xFFDDDDDD));
	scheme.set("Integer", Colour(0xFFFFBBBB));
	scheme.set("Float", Colour(0xFFFFBBBB));
	scheme.set("String", Colour(0xFFFF0000));
	scheme.set("Bracket", Colour(0xFFDDDDDD));
	scheme.set("Punctuation", Colour(0xFFBBBBBB));
	scheme.set("Preprocessor Text", Colour(0xFFBBBB88));
	// MCL uses the JavascriptTokeniser index for inactive text even with a C++ tokeniser.
	scheme.set("Scoped Statement", Colour(0xFFDDDDDD));
	scheme.set("Deactivated", Colour(0xFF777777));
#if HISE_INCLUDE_GRAPH_PREPROCESSOR
	scheme.set("Graph ID", Colour(0xffb6ce96));
	scheme.set("Graph Unit", Colour(0xffda8fdc));
	scheme.set("Graph Connection", Colour(0xFFEEEEEE));//Colour(0xFF8FCAE2));
	scheme.set("Secondary Keyword", Colour(0xFFBDD9EA));
	scheme.set("Graph Class", Colour(0xFFE6BA8E));
#endif
	return scheme;
}

CodeTokeniser* debug::SnexLanguageManager::createCodeTokeniser()
{
#if HISE_INCLUDE_GRAPH_PREPROCESSOR
	return new SnexTokeniser(doc);
#else
	return new CPlusPlusCodeTokeniser();
#endif
}

mcl::FoldableLineRange::List debug::SnexLanguageManager::createLineRange(const CodeDocument& doc)
{
	auto lineRanges = LanguageManager::createLineRange(doc);

	snex::Preprocessor p(doc.getAllContent());

	auto s = p.getDeactivatedLines();

	for (int i = 0; i < s.getNumRanges(); i++)
	{
		auto r = s.getRange(i);
		lineRanges.add(new mcl::FoldableLineRange(doc, { r.getStart() - 2, r.getEnd() }));
	}

#if HISE_INCLUDE_GRAPH_PREPROCESSOR
	for (auto lines : p.dslBlockLines)
	{
		// MCL's constructor takes the last included line, unlike Range<int>.
		using Fold = mcl::FoldableLineRange;
		Fold::Ptr block = new Fold(doc, { lines.getStart(), lines.getEnd() - 1 });
		int insertAt = lineRanges.size();
		for (int i = lineRanges.size(); --i >= 0;)
		{
			auto child = lineRanges[i];
			auto range = child->getLineRange();
			if (range.getStart() < lines.getStart()) continue;
			insertAt = i;
			if (!lines.contains(range)) continue;
			child->parent = block.get();
			block->children.insert(0, child);
			lineRanges.remove(i);
		}
		lineRanges.insert(insertAt, block);
	}
#endif
	return lineRanges;
}
#endif



namespace
{
struct DiagnosticCompletionToken : public mcl::TokenCollection::Token
{
	DiagnosticCompletionToken(const snex::jit::Diagnostics::Symbol& symbol) :
		Token(symbol.name),
		codeToInsert(symbol.name)
	{
		inspectionOnly = symbol.internalApi;
		priority = 90;
		if (symbol.isFunction)
		{
			auto paren = symbol.detail.indexOfChar('(');
			codeToInsert << (paren >= 0 ? symbol.detail.substring(paren) : String("()"));
			kind = CompletionItemKind::Method;
			c = debug::FourColourScheme::getColour(debug::FourColourScheme::Method);
		}
		else if (symbol.node != nullptr && symbol.node->category == Identifier("struct"))
		{
			kind = CompletionItemKind::Struct;
			c = debug::FourColourScheme::getColour(debug::FourColourScheme::Classes);
		}
		else if (symbol.node != nullptr && symbol.node->category == Identifier("namespace"))
		{
			kind = CompletionItemKind::Namespace;
			c = debug::FourColourScheme::getColour(debug::FourColourScheme::Classes);
		}
		else
		{
			kind = symbol.node == nullptr || (symbol.node->getParent() != nullptr &&
				symbol.node->getParent()->category == Identifier("struct")) ?
				CompletionItemKind::Field : CompletionItemKind::Variable;
			c = kind == CompletionItemKind::Field ? Colour(0xFF70FFE4) : Colour(0xFFFFC375);
		}

		auto signature = symbol.detail.isNotEmpty() ? symbol.detail : symbol.type.toString() + " " + symbol.name;
		if (symbol.node != nullptr)
		{
			const auto category = symbol.node->category.toString();
			if (category == "struct" || category == "namespace" || category == "enum")
				signature = category + " " + symbol.name;
			else if (category == "alias")
				signature = "using " + symbol.name + " = " + symbol.type.toString();
		}
		markdownDescription = formatCompletionMarkdown(signature, symbol.documentation);
		if (symbol.node != nullptr)
			location.fillLocation(symbol.node->getTokenLocation());
	}

	String getCodeToInsert(const String&) const override { return codeToInsert; }

	String codeToInsert;
};

#if HISE_INCLUDE_GRAPH_PREPROCESSOR
#include "snex_HandwrittenCompletion.h"
#endif

struct DiagnosticTokenProvider : public mcl::TokenCollection::Provider
{
	DiagnosticTokenProvider(std::function<UriLocationTree::Ptr()> tree, const jit::Diagnostics::Report* snapshot,
	                        std::function<jit::Diagnostics::Report::Ptr()> report) :
		getTree(std::move(tree)), fixed(snapshot), getReport(std::move(report)) {}

	void addTokens(mcl::TokenCollection::List&) override {}

	ContextResult addTokensWithContext(mcl::TokenCollection::List& tokens, const UriLocation& location,
		const String& previousExpression) override
	{
#if HISE_INCLUDE_GRAPH_PREPROCESSOR
		auto current = getReport ? getReport() : nullptr;
		const auto* report = current ? current.get() : fixed;
		if (report && handwritten.add(tokens, *report, location, previousExpression))
			return ContextResult::Continue;
#endif
		for (const auto& symbol : Diagnostics::resolveDiagnosticSymbols(
			getTree(), location, previousExpression))
			tokens.add(new DiagnosticCompletionToken(symbol));
		return ContextResult::Continue;
	}

	std::function<UriLocationTree::Ptr()> getTree;
	const jit::Diagnostics::Report* fixed;
	std::function<jit::Diagnostics::Report::Ptr()> getReport;
#if HISE_INCLUDE_GRAPH_PREPROCESSOR
	HandwrittenCompletion handwritten;
#endif
};

void addBuiltinProviders(mcl::TokenCollection& collection)
{
	collection.addTokenProvider(new debug::KeywordProvider());
	collection.addTokenProvider(new debug::TemplateProvider());
	collection.addTokenProvider(new debug::ExternalTypeProvider());
	collection.addTokenProvider(new debug::MathFunctionProvider());
}

struct CachedBuiltinProvider : public mcl::TokenCollection::Provider
{
	explicit CachedBuiltinProvider(const mcl::TokenCollection::List& data) : builtins(data) {}
	void addTokens(mcl::TokenCollection::List& tokens) override { tokens.addArray(builtins); }
	const mcl::TokenCollection::List builtins;
};
} // namespace

void debug::addCompletionProviders(mcl::TokenCollection& collection, std::function<UriLocationTree::Ptr()> getTree,
                                   std::function<String()> getSource, mcl::TokenCollection::List* builtinCache,
                                   const jit::Diagnostics::Report* snapshot,
                                   std::function<jit::Diagnostics::Report::Ptr()> getReport)
{
	collection.addTokenProvider(new DiagnosticTokenProvider(std::move(getTree), snapshot, std::move(getReport)));
	// Imported types belong to this source version, never to the session's built-in cache.
	if (snapshot != nullptr)
	{
		mcl::TokenCollection::List imported;
#if HISE_INCLUDE_SNEX_API_DOCS
		for (const auto& t : snapshot->importedTemplates)
			imported.add(new TemplateProvider::TemplateToken(t.label, t.description, t.internal));
		if (snapshot->importedLibraries.contains("sample_analysis"))
			BuiltinSymbol::addSymbols(imported, docs::sample_analysis::create(), "sample_analysis::");
#endif
		for (auto type : snapshot->typeList)
		{
			auto st = dynamic_cast<StructType*>(type);
			if (st == nullptr || st->apiDescription.isEmpty()) continue;
			if (!st->hasInternalProperty("IsNode"))
			{
#if HISE_INCLUDE_SNEX_API_DOCS
				if (!st->isImportedApiType) continue;
				imported.add(new ExternalTypeProvider::ExternalTypeToken(st->id.toString(), st->apiDescription,
					st->internalApi));
				if (!st->id.getParent().isValid()) continue;
#else
				continue;
#endif
			}
			imported.add(new BuiltinSymbol(st->id.getIdentifier().toString(), st->id.getParent().toString() + "::",
				BuiltinSymbol::CompletionItemKind::Struct, st->apiDescription, isInternalType(*st)));
		}
		if (!imported.isEmpty()) collection.addTokenProvider(new CachedBuiltinProvider(imported));
	}
	if (builtinCache == nullptr)
		addBuiltinProviders(collection);
	else
	{
		if (builtinCache->isEmpty())
		{
			mcl::TokenCollection builtins(collection.getLanguageId());
			addBuiltinProviders(builtins);
			builtins.rebuild();
			*builtinCache = builtins.getTokens({}, {});
		}
		collection.addTokenProvider(new CachedBuiltinProvider(*builtinCache));
	}
	collection.addTokenProvider(new PreprocessorMacroProvider(std::move(getSource)));
}

#if !HISE_NO_GUI_TOOLS
#if HISE_INCLUDE_GRAPH_PREPROCESSOR
mcl::CompletionContext debug::SnexLanguageManager::parseAutocompleteContext(const CodeDocument& document,
                                                                          const CodeDocument::Position& pos) const
{
	const auto index = pos.getPosition();
	return graphCompletion.parse(document.getAllContent(), document.getLine(pos.getLineNumber()),
	                             index - pos.getIndexInLine(), index);
}

namespace
{
struct GraphTokenProvider : public mcl::TokenCollection::Provider
{
	explicit GraphTokenProvider(debug::SnexLanguageManager& owner) : manager(owner) {}
	void addTokens(mcl::TokenCollection::List&) override {}

	ContextResult addTokensWithContext(mcl::TokenCollection::List& tokens, const UriLocation&, const String&) override
	{
		if (!manager.graphCompletion.active()) return ContextResult::Continue;
		tokens = manager.graphCompletion.matches(manager.diagnosticReport.get());
		for (auto* token : tokens) token->syntaxColourId = colourId(*token);
		return ContextResult::Exclusive;
	}

	static int colourId(const mcl::TokenCollection::Token& token)
	{
		using Kind = mcl::TokenCollection::Token::CompletionItemKind;
		using T = debug::SnexTokeniser;
		const auto& name = token.tokenContent;
		if (name.startsWithChar('@')) return T::graphId;
		if (name.startsWithChar('.')) return T::graphClass;
		if (name.startsWithChar('$') || token.kind == Kind::Unit) return T::graphUnit;
		if (name.startsWithChar('#')) return T::tokenType_preprocessor;
		if (T::isGraphKeyword(name)) return T::tokenType_keyword;
		if (token.kind == Kind::Keyword || token.kind == Kind::Class || token.kind == Kind::Namespace ||
		    token.kind == Kind::Property || token.kind == Kind::Field) return T::secondaryKeyword;
		return T::tokenType_identifier;
	}

	debug::SnexLanguageManager& manager;
};
}
#endif

void debug::SnexLanguageManager::addTokenProviders(mcl::TokenCollection* t)
{
#if HISE_INCLUDE_GRAPH_PREPROCESSOR
	t->addTokenProvider(new GraphTokenProvider(*this));
#endif
	addCompletionProviders(*t, [this] { return diagnosticTree; }, [&source = doc] { return source.getAllContent(); }
#if HISE_INCLUDE_GRAPH_PREPROCESSOR
	                       , nullptr, nullptr, [this] { return diagnosticReport; }
#endif
	                       );
}
#endif


}
