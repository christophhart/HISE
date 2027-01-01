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

#pragma once

namespace snex {
using namespace juce;

namespace debug
{

#if !HISE_NO_GUI_TOOLS
struct Helpers
{
	static mcl::FoldableLineRange::List createLineRanges(const CodeDocument& doc);
};
#endif

using namespace mcl;

struct ApiDatabase
{
	ApiDatabase()
	{
		v = ValueTree::readFromData(SnexApi::apivaluetree_dat, SnexApi::apivaluetree_datSize);
	}

	static Identifier getPath(const NamespacedIdentifier& id)
	{
		return Identifier(id.toString().replace("::", "_"));
	}

	bool addDocumentation(TokenCollection::TokenPtr p, const NamespacedIdentifier& id, String member)
	{
		auto parent = getPath(id);

		auto classTree = v.getChildWithName(parent);

		
		if (member.isEmpty() && classTree.isValid())
		{
			p->markdownDescription = classTree.getProperty("description");
			return true;
		}
		else
		{
			member = member.upToFirstOccurrenceOf("(", false, false);

			auto mTree = classTree.getChildWithProperty("name", member);

			if (mTree.isValid())
			{
				p->markdownDescription = mTree.getProperty("description");
				return true;
			}
		}
		return false;
	}

	

	using Instance = SharedResourcePointer<ApiDatabase>;

private:

	ValueTree v;
};

struct FourColourScheme
{
	enum Types
	{
		Keyword,
		Method,
		Classes,
		Preprocessor
	};

	static Colour getColour(Types index)
	{
		switch (index)
		{
			case Keyword:		return Colour(0xffbbbbff);
			case Classes:		return Colour(0xFF70FFE4);
			case Preprocessor:	return Colour(0xFFB5C792);
			case Method:		return Colour(0xFFA0FF51);
		}

		return {};
	}
};

struct SnexTokenProvider: public TokenCollection::Provider
{
    bool shouldAbortTokenRebuild(Thread* t) const override
    {
        return t != nullptr && t->threadShouldExit();
    }
};

struct MathFunctionProvider : public SnexTokenProvider
{
	void addTokens(TokenCollection::List& tokens) override;
};

struct KeywordProvider : public SnexTokenProvider
{
    
    
	struct KeywordToken : public TokenCollection::Token
	{
		KeywordToken(const String& s, int priority_=100) :
			Token(s)
		{
			kind = CompletionItemKind::Keyword;
			c = FourColourScheme::getColour(FourColourScheme::Keyword);
			priority = priority_;
		};

		bool matches(const String& input, const String& previousToken, int lineNumber) const override
		{
			if (previousToken.isNotEmpty())
				return false;

			return matchesInput(input, tokenContent);
		}
	};

	void addTokens(TokenCollection::List& tokens)
	{
		tokens.add(new KeywordToken("double", 200));
		tokens.add(new KeywordToken("float", 200));
		tokens.add(new KeywordToken("return"));
		tokens.add(new KeywordToken("template", 200));
		tokens.add(new KeywordToken("typename", 200));
		tokens.add(new KeywordToken("break"));
		tokens.add(new KeywordToken("continue"));
		tokens.add(new KeywordToken("namespace"));
		tokens.add(new KeywordToken("enum"));
		tokens.add(new KeywordToken("struct", 200));
		tokens.add(new KeywordToken("class", 200));
		tokens.add(new KeywordToken("private"));
		tokens.add(new KeywordToken("using"));
		tokens.add(new KeywordToken("protected"));
		tokens.add(new KeywordToken("public"));
	}
};

struct TemplateProvider : public SnexTokenProvider
{
	struct TemplateToken : public TokenCollection::Token
	{
		TemplateToken(const TemplateObject& s):
			TemplateToken(getTokenString(s), s.description)
		{
#if HISE_INCLUDE_SNEX_API_DOCS
			inspectionOnly = s.apiMetadata && s.apiMetadata->isInternal();
#endif
		}

		TemplateToken(const String& label, const String& help, bool internal = false) : Token(label)
		{
			inspectionOnly = internal;
			priority = 120;

			kind = CompletionItemKind::Class;
			markdownDescription = help;

			c = FourColourScheme::getColour(FourColourScheme::Classes);
		};

		static String getTokenString(const TemplateObject& o)
		{
			String s;
			s << o.id.toString();
			s << TemplateParameter::ListOps::toString(o.argList, true);

			return s;
		}

		bool matches(const String& input, const String& previousToken, int lineNumber) const override
		{
			if (previousToken.isEmpty())
				return matchesInput(input, tokenContent);

			if (previousToken != tokenContent.upToLastOccurrenceOf("::", true, false))
				return false;

			return matchesInput(input, tokenContent.fromLastOccurrenceOf("::", false, false));
		}

		String getCodeToInsert(const String& input) const override
		{
			return input.startsWith(tokenContent.upToLastOccurrenceOf("::", true, false)) ?
				tokenContent.fromLastOccurrenceOf("::", false, false) : tokenContent;
		}

		int pStart, pEnd;
	};

	void addTokens(TokenCollection::List& tokens);
};

struct ExternalTypeProvider : public SnexTokenProvider
{
	struct ExternalTypeToken : public TokenCollection::Token
	{
		ExternalTypeToken(const String& name, const String& description, bool internal = false) : Token(name)
		{
			inspectionOnly = internal;
			priority = 120;
			kind = CompletionItemKind::Struct;
			c = FourColourScheme::getColour(FourColourScheme::Classes);
			markdownDescription = description.isEmpty() ? "SNEX type `" + name + "`" : description;
		}

		bool matches(const String& input, const String& previousToken, int) const override
		{
			return previousToken.isEmpty() && matchesInput(input, tokenContent);
		}
	};

	void addTokens(TokenCollection::List& tokens) override;
};

struct PreprocessorMacroProvider : public SnexTokenProvider
{
	explicit PreprocessorMacroProvider(std::function<String()> source) : getSource(std::move(source)) {}

	struct PreprocessorToken : public TokenCollection::Token
	{
		PreprocessorToken(const String& name, const String& code, const String& description, int lineNumber):
			Token(name),
			definitionLine(lineNumber)
		{
			kind = CompletionItemKind::Macro;
			markdownDescription = description;
			codeToInsert = code;
			c = FourColourScheme::getColour(FourColourScheme::Preprocessor);
		}

		PreprocessorToken(const ExternalPreprocessorDefinition& def) :
			Token(def.name)
		{
			kind = CompletionItemKind::Macro;
			markdownDescription << "Value: `" << def.value << "`";
			codeToInsert = def.name;
			definitionLine = 0;
			c = FourColourScheme::getColour(FourColourScheme::Preprocessor);
		}

		String getCodeToInsert(const String& input) const override
		{
			return codeToInsert;
		}

		bool matches(const String& input, const String& previousToken, int lineNumber) const override
		{
			if (previousToken.isEmpty())
			{
				return lineNumber > definitionLine && matchesInput(input, tokenContent);
			}
			
			return false;
		}

		String codeToInsert;
		int definitionLine;

	};

	void addTokens(TokenCollection::List& tokens) override;

	std::function<String()> getSource;
};

#if HISE_INCLUDE_GRAPH_PREPROCESSOR
/** Per-editor or serialized LSP session. Parse once, then use the same cursor for lookup and edits. */
struct GraphCompletion
{
	using Graph = scriptnode::dsl::Compiler;
	mcl::CompletionContext parse(const String& code, const String& line, int start, int index, bool exact = false);
	bool active() const { return cursor.kind != Graph::Cursor::Outside; }
	TokenCollection::List matches(const jit::Diagnostics::Report* report) const;

private:
	Graph::Cursor cursor;
	String source, input;
	bool exact = false;
	mutable std::unique_ptr<scriptnode::metadata::Catalogue> catalogue;
};
#endif

/** Register shared providers. A serialized caller can reuse built-ins between source snapshots.
    Only the fixed, two-channel default database is cached, never macros or contextual symbols. */
void addCompletionProviders(TokenCollection& collection, std::function<UriLocationTree::Ptr()> getTree,
                            std::function<String()> getSource, TokenCollection::List* builtinCache = nullptr,
                            const jit::Diagnostics::Report* snapshot = nullptr,
                            std::function<jit::Diagnostics::Report::Ptr()> getReport = {});

#if !HISE_NO_GUI_TOOLS
struct SnexLanguageManager : public mcl::LanguageManager,
							 public hise::UriErrorLogger::Listener
{
	SnexLanguageManager(CodeDocument& d, snex::GlobalScope& s) :
		doc(d)
	{
		if (auto* logger = s.getUriLogger())
			logger->addListener(this, false);
	};

	LanguageManager::InplaceDebugValue::List debugValues;
	UriLocationTree::Ptr scopeTree;
	UriLocationTree::Ptr diagnosticTree;
	UriLocation baseLocation;

	void setReport(jit::Diagnostics::Report::Ptr report)
	{
		diagnosticTree = report != nullptr ? report->rootScope : nullptr;
#if HISE_INCLUDE_GRAPH_PREPROCESSOR
		diagnosticReport = report;
#endif
	}

#if HISE_INCLUDE_GRAPH_PREPROCESSOR
	jit::Diagnostics::Report::Ptr diagnosticReport;
	mutable GraphCompletion graphCompletion;
	mcl::CompletionContext parseAutocompleteContext(const CodeDocument& document,
	                                               const CodeDocument::Position& position) const override;
#endif

	UriLocation createUriLocation(const CodeDocument::Position& position) const override
	{
		UriLocation location;
		location.fillLocation(baseLocation);
		location.fillLocation(position);
		return location;
	}

	UriLocationTree::Ptr getScopeFromLocation(const CodeDocument::Position& position) const override
	{
		if (scopeTree == nullptr)
			return nullptr;

		UriLocation location;
		location.fillLocation(*scopeTree);
		location.fillLocation(position);

		auto inner = scopeTree->getInnerTree(location);

		if (inner != nullptr)
		{
			if (auto functionTree = inner->getThisOrParentWithCategory({ Identifier("Function") }))
				return functionTree.get();
		}

		return inner;
	}

	void onClear(hise::UriErrorLogger::SourceType source) override
	{
		if (source & hise::UriError::Log)
			debugValues.clear();
	}

	Identifier getLanguageId() const override { return mcl::LanguageIds::SNEX; }

	void onError(const hise::UriError& error, int) override
	{
		if (error.sourceType == hise::UriError::Log && error.errorType == hise::UriError::Info &&
		    error.line > 0)
		{
			auto lineNumber = error.line - 1;
			auto value = error.errorMessage.trim().replaceCharacter('\t', ' ');

			if (value.length() > 60)
				value = value.substring(0, 60) + "(...)";

			for (auto v : debugValues)
			{
				if (v->location.getLineNumber() == lineNumber)
				{
					v->value = value;
					return;
				}
			}

			auto newValue = new InplaceDebugValue();
			newValue->value = value;

			newValue->location = CodeDocument::Position(doc, lineNumber, 99);
			newValue->location.setPositionMaintained(true);
			debugValues.add(newValue);
		}
	}

#if USE_BACKEND && HISE_INCLUDE_GRAPH_PREPROCESSOR
	// A document-local snapshot, separate from console logs and compilation diagnostics.
	std::unique_ptr<hise::UriErrorLogger> probeLog;
#endif

	bool getInplaceDebugValues(InplaceDebugValue::List& values) const override
	{
		values.addArray(debugValues);
#if USE_BACKEND && HISE_INCLUDE_GRAPH_PREPROCESSOR
		if (probeLog)
		{
			for (const auto& entry : probeLog->getErrorList(hise::UriError::Log))
			{
				const auto& e = entry.first;
				if (e.uri != baseLocation.uri || e.line < 1 || e.line > doc.getNumLines()) continue;
				auto value = new InplaceDebugValue();
				value->value = e.errorMessage;
				value->location = CodeDocument::Position(doc, e.line - 1, doc.getLine(e.line - 1).length());
				values.add(value);
			}
		}
#endif
		return !values.isEmpty();
	}

#if HISE_INCLUDE_GRAPH_PREPROCESSOR
	const Ligatures* getLigatures(int token) const override;
#endif
	static CodeEditorComponent::ColourScheme createColourScheme();
	CodeTokeniser* createCodeTokeniser() override;

	void processBookmarkTitle(juce::String& bookmarkTitle) override
	{

	}

	mcl::FoldableLineRange::List createLineRange(const CodeDocument& doc) override;

	void addTokenProviders(mcl::TokenCollection* t) override;

	void setupEditor(mcl::TextEditor* e) override
	{
		e->setIncludeDotInAutocomplete(true);
		e->tokenCollection = new mcl::ThreadedTokenCollection(getLanguageId());
		addTokenProviders(e->tokenCollection.get());
	}

	CodeDocument& doc;
};
#endif

}


}
