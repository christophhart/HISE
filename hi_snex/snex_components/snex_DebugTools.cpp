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


void debug::MathFunctionProvider::addTokens(mcl::TokenCollection::List& l)
{
	ComplexType::Ptr bt = new DynType(TypeInfo(Types::ID::Float));
	FunctionClass::Ptr fc = new snex::jit::MathFunctions(false, bt);

	Array<NamespacedIdentifier> functions;
	fc->getAllFunctionNames(functions);

	for (auto& f : functions)
	{
		Array<FunctionData> matches;
		fc->addMatchingFunctions(matches, f);

		for (auto m : matches)
		{
			l.add(new MathFunction(m));
		}
	}

	for (int i = 0; i < l.size(); i++)
	{
		if (l[i]->tokenContent.isEmpty())
		{
			l.remove(i--);
			continue;
		}

		for (int j = i + 1; j < l.size(); j++)
		{
			if (*l[j] == *l[i])
			{
				auto s = l[j]->tokenContent;
				l.remove(j--);
			}
		}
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
				tokens.add(new ExternalTypeToken(name));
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

		db->addDocumentation(nt, id.id.id, {});	
	}
}

#if !HISE_NO_GUI_TOOLS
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
			kind = symbol.node != nullptr && symbol.node->getParent() != nullptr &&
				symbol.node->getParent()->category == Identifier("struct") ?
				CompletionItemKind::Field : CompletionItemKind::Variable;
			c = kind == CompletionItemKind::Field ? Colour(0xFF70FFE4) : Colour(0xFFFFC375);
		}

		markdownDescription = "`" + (symbol.detail.isNotEmpty() ? symbol.detail :
			symbol.type.toString() + " " + symbol.name) + "`";
		if (symbol.node != nullptr)
			location.fillLocation(*symbol.node);
	}

	String getCodeToInsert(const String&) const override { return codeToInsert; }

	String codeToInsert;
};

struct DiagnosticTokenProvider : public mcl::TokenCollection::Provider
{
	explicit DiagnosticTokenProvider(std::function<UriLocationTree::Ptr()> tree) : getTree(std::move(tree)) {}

	void addTokens(mcl::TokenCollection::List&) override {}

	void addTokensWithContext(mcl::TokenCollection::List& tokens, const UriLocation& location,
		const String& previousExpression) override
	{
		for (const auto& symbol : Diagnostics::resolveDiagnosticSymbols(
			getTree(), location, previousExpression))
			tokens.add(new DiagnosticCompletionToken(symbol));
	}

	std::function<UriLocationTree::Ptr()> getTree;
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
                                   std::function<String()> getSource, mcl::TokenCollection::List* builtinCache)
{
	collection.addTokenProvider(new DiagnosticTokenProvider(std::move(getTree)));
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
void debug::SnexLanguageManager::addTokenProviders(mcl::TokenCollection* t)
{
	addCompletionProviders(*t, [this] { return diagnosticTree; }, [&source = doc] { return source.getAllContent(); });
}
#endif


}
