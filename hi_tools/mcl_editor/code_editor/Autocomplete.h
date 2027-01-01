/** ============================================================================
 *
 * MCL Text Editor JUCE module 
 *
 * Copyright (C) Jonathan Zrake, Christoph Hart
 *
 * You may use, distribute and modify this code under the terms of the GPL3
 * license.
 * =============================================================================
 */


#pragma once

namespace mcl
{
using namespace juce;
using hise::MarkdownLink;
using hise::UriLocation;

/** All columns are code-point offsets within a single source line. */
struct CompletionContext
{
	/** Scan to a line start to carry block comment state, or to the cursor to suppress completion. */
	static bool inComment(String::CharPointerType begin, String::CharPointerType end, bool inBlock = false);
	static CompletionContext parse(const String& line, int column, bool startsInBlockComment = false);

	String input, previousExpression;
	Range<int> replacementRange;
	bool isComment = false;
	bool triggerCompletion = false;
};


/** Synchronous completion database shared by headless tools and the editor. */
class TokenCollection : public ReferenceCountedObject
{
public:

	using Ptr = ReferenceCountedObjectPtr<TokenCollection>;

	static Array<Range<int>> getSelectionFromFunctionArgs(const String& input);

	struct ExpressionParser;

	/** A Token is the entry that is being used in the autocomplete popup (or any other IDE tools
	    that might use that database. */
	struct Token: public ReferenceCountedObject
	{
		enum class CompletionItemKind
		{
			None = 0,
			Text = 1,
			Method = 2,
			Function = 3,
			Field = 5,
			Variable = 6,
			Class = 7,
			Property = 10,
			Unit = 11,
			Value = 12,
			Constant = 21,
			File =	17,
			Keyword	= 14,
			Macro =	118115,
			Namespace =	118116,
			Operator = 24,
			Snippet	= 15,
			Struct = 22,
			TypeDefinition=118118,
			TypeParameter=25
		};

		Token(const String& text);;

		virtual ~Token();;

		/** Override the method and check whether the currently written input matches the token. */
		virtual bool matches(const String& input, const String& previousToken, int lineNumber) const;

		static bool matchesInput(const String& input, const String& code);

		virtual bool equals(const Token* other) const;

		bool operator==(const Token& other) const;

		virtual Array<Range<int>> getSelectionRangeAfterInsert(const String& input) const
		{
			return getSelectionFromFunctionArgs(getCodeToInsert(input));
		}

		virtual DynamicObject::Ptr getLspDiagnosticObject(const String& input) const
		{
			DynamicObject::Ptr lsp = new DynamicObject();

			if (label.isNotEmpty())
			{
				lsp->setProperty("label", label);
				lsp->setProperty("detail", tokenContent);
			}
			else
			{
				lsp->setProperty("label", tokenContent);
			}
			
			lsp->setProperty("kind", (int)kind);

			DynamicObject::Ptr doc = new DynamicObject();
			doc->setProperty("kind", "markdown");
			doc->setProperty("value", markdownDescription);

			lsp->setProperty("documentation", var(doc.get()));
			lsp->setProperty("insertText", getCodeToInsert(input));

			return lsp;
		}

		virtual MarkdownLink getLink() const;;

		/** Override this method if you want to customize the code that is about to be inserted. */
		virtual String getCodeToInsert(const String& input) const;

		String label;
		String markdownDescription;
		/** Keep the token available to explicit inspection, but omit it from suggestions. */
		bool inspectionOnly = false;
		String tokenContent;
	
		UriLocation location;
		/** Optional owning document when the same declaration is included by multiple sources. */
		String declarationContext;

		/** The base colour for displaying the entry. */
		Colour c = Colours::white;
		/** Optional syntax colour for both the label and the accent bar, resolved at paint time. */
		int syntaxColourId = -1;

		/** The priority of the token. Tokens with higher priority will show up first in the token list. */
		int priority = 0;

		/** This can be used to limit the scope of a token. */
		Range<int> tokenScope;

		CompletionItemKind kind = CompletionItemKind::None;

		JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(Token);
	};

	
	using List = ReferenceCountedArray<Token>;
	using TokenPtr = ReferenceCountedObjectPtr<Token>;

	static List filter(const List& candidates, const String& input, const String& receiver, int lineNumber,
	                   bool inspecting = false);

	struct QueryResult
	{
		List tokens;
		bool exclusive = false;
	};

	QueryResult query(const UriLocation& location, const String& previousTokens) const;

	List getTokens(const UriLocation& location, const String& previousTokens) const
	{
		return query(location, previousTokens).tokens;
	}

	/** Supplies cached tokens at rebuild time and context-dependent tokens at query time. */
	struct Provider
	{
		virtual ~Provider();

		/** Runs on the caller's thread, or on the editor's rebuild thread when enabled. */
		virtual void addTokens(List& tokens) = 0;

        virtual bool shouldAbortTokenRebuild(Thread* t) const
        {
            return t != nullptr && t->threadShouldExit();
        }

		void signalRebuild();
		void signalClear(NotificationType n);

		/** This is called synchronously just before the autocomplete opens and lets the editor add context based items
			using the line number and token start. 
		*/
		enum class ContextResult { Continue, Exclusive };
		virtual ContextResult addTokensWithContext(List&, const UriLocation&, const String&)
		{
			return ContextResult::Continue;
		}

		WeakReference<TokenCollection> assignedCollection;
	};

	explicit TokenCollection(const Identifier& id) : languageId(id) {}
	Identifier getLanguageId() const { return languageId; }
	bool hasTokenProviders() const { return !tokenProviders.isEmpty(); }

	/** Takes ownership of the provider. */
	virtual void addTokenProvider(Provider* ownedProvider);
	virtual void clearTokenProviders();
	virtual void rebuild();
	virtual void signalRebuild() { rebuild(); }
	virtual void signalClear(NotificationType) { tokens.clearQuick(); }
	virtual void updateIfSync() { rebuild(); }

	struct FuzzySorter
	{
		explicit FuzzySorter(const String& e);
		int compareElements(Token* first, Token* second) const;
		String exactSearchTerm;
	};

	void sortForInput(const String& input);

protected:
	virtual void appendCachedTokens(List& target) const { target.addArray(tokens); }
	virtual bool shouldAbort() { return false; }

	/** Returns false on cancellation without replacing the last complete cache. */
	bool tryRebuildTokens();

	struct Sorter
	{
		int compareElements(Token* first, Token* second) const;
	};

	OwnedArray<Provider> tokenProviders;
	List tokens;

private:
	Identifier languageId;
	JUCE_DECLARE_WEAK_REFERENCEABLE(TokenCollection);
};

#if !HISE_NO_GUI_TOOLS
struct TokenCollection::ExpressionParser : public ReferenceCountedObject
{
	using Ptr = ReferenceCountedObjectPtr<ExpressionParser>;

	ExpressionParser(CodeDocument::Position& pos_);
	ExpressionParser(const String& code, int line, int col);
	void addLspLocation(DynamicObject::Ptr lspObject, const AutocompleteTokenData& data) const;
	AutocompleteTokenData createTokenData() const;

private:
	CodeDocument doc;
	const CodeDocument* docToUse = nullptr;
	CodeDocument::Position pos;
};

/** Editor collection with optional background rebuilds and message-thread notifications. */
class ThreadedTokenCollection : public TokenCollection, public AsyncUpdater, public Thread
{
public:
	using Ptr = ReferenceCountedObjectPtr<ThreadedTokenCollection>;

	explicit ThreadedTokenCollection(const Identifier& id);
	~ThreadedTokenCollection() override;

	/** A Listener interface that will be notified whenever the token list was rebuilt. */
	struct Listener
	{
		virtual ~Listener() = default;

		/** This method will be called on the message thread after the list was rebuilt. */
		virtual void tokenListWasRebuild() = 0;

		JUCE_DECLARE_WEAK_REFERENCEABLE(Listener);
	};

	void setEnabled(bool shouldBeEnabled, bool isDirty);

	void signalRebuild() override;
	void signalClear(NotificationType n) override;
	void run() override;
	void clearTokenProviders() override;
	void addTokenProvider(Provider* ownedProvider) override;
	void rebuild() override;

	void updateIfSync() override
	{
		if(!useBackgroundThread)
		{
			dirty = true;
			rebuild();
		}
	}

	void setUseBackgroundThread(bool shouldUseBackgroundThread)
	{
		useBackgroundThread = shouldUseBackgroundThread;
	}

	bool hasEntries(const String& input, const String& previousToken, int lineNumber) const;

	void addListener(Listener* l);

	void removeListener(Listener* l);

	void handleAsyncUpdate() override;

	static int64 getHashFromTokens(const List& l);

	bool isEnabled() const;

private:
	void appendCachedTokens(List& target) const override;
	bool shouldAbort() override;

	std::atomic<bool> rebuildPending { false };
	std::atomic<bool> enabled { true };
	Array<WeakReference<Listener>> listeners;
	int64 currentHash = 0;
	std::atomic<bool> dirty = { false };

	mutable SimpleReadWriteLock buildLock;

	bool useBackgroundThread = true;
};

/** A TokenCollection::Provider subclass that scans the current document and creates a list of all tokens. */
struct SimpleDocumentTokenProvider : public TokenCollection::Provider,
									 public CoallescatedCodeDocumentListener,
							         public Timer
{
	SimpleDocumentTokenProvider(CodeDocument& doc);

	void timerCallback() override;

	void codeChanged(bool, int, int) override;

	static void addTokensStatic(TokenCollection::List& tokens, const CodeDocument& doc);

	void addTokens(TokenCollection::List& tokens) override;
};

/** A code snippet provider that lets you define custom code snippets from multiple JSON files */
struct CodeSnippetProvider: public mcl::TokenCollection::Provider
{
	CodeSnippetProvider(const Array<File>& snippetFiles_, const Identifier& languageId_, const std::function<void(const String&)>& errorFunction_):
	  Provider(),
	  snippetFiles(snippetFiles_),
	  languageId(languageId_),
	  errorFunction(errorFunction_)
	{}

	virtual ~CodeSnippetProvider() {};

	struct CodeSnippetToken;

	void addTokens(mcl::TokenCollection::List& tokens) override;

private:

	Identifier getLanguageId() const { return languageId; }

	Array<File> getSnippetFiles() { return snippetFiles; }

	void reportParsingError(const String& errorMessage)
	{
		if(errorFunction)
			errorFunction(errorMessage);
	}

	std::function<void(const String&)> errorFunction;
	const Identifier languageId;
	Array<File> snippetFiles;
};

class Autocomplete : public Component,
	public KeyListener,
	public ScrollBar::Listener
{
public:

	using Token = TokenCollection::Token;

	struct ParameterSelection: public ReferenceCountedObject
	{
		using Ptr = ReferenceCountedObjectPtr<ParameterSelection>;
		using List = ReferenceCountedArray<ParameterSelection>;

		ParameterSelection(TextDocument& doc, int start, int end);

		Selection getSelection() const;

		void rebuildPosition(TextDocument& doc, AffineTransform t);

		void draw(Graphics& g, Ptr currentlyActive);

		Path p;
		CodeDocument::Position s, e;
		String tooltip;

		JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(ParameterSelection);

	};

	struct HelpPopup : public Component,
					   public ComponentListener
	{

		HelpPopup(Autocomplete* p);

		~HelpPopup();

		void componentMovedOrResized(Component& component, bool , bool );

		void refreshText();

		void resized() override;

		void paint(Graphics& g) override;

		Autocomplete* ac;
		SimpleMarkdownDisplay display;
		
	};

	struct Item : public Component
	{
		Item(TokenCollection::TokenPtr t, const String& input_);

		void mouseUp(const MouseEvent& e) override;

		AttributedString createDisplayText() const;
		Colour getItemColour() const;

		void paint(Graphics& g) override;

		bool isSelected();

		TokenCollection::TokenPtr token;
		String input;
	};

	Autocomplete(const AutocompleteTokenData& data, TokenCollection::QueryResult& result, TextEditor* editor_);

	~Autocomplete();


	juce::DropShadower shadow;

	bool keyPressed(const KeyPress& key, Component*);

	void cancel();

	Array<Range<int>> getSelectionRange(const String& input) const;

	String getCurrentText() const;

	void scrollBarMoved(ScrollBar* scrollBarThatHasMoved, double newRangeStart) override;

	void selectNextItem(bool showNext, int delta = 1);

	void mouseWheelMove(const MouseEvent& e, const MouseWheelDetails& wheel) override;

	void setDisplayedIndex(int index);

	Item* createItem(const TokenCollection::TokenPtr t, const String& input);

	bool isSingleMatch() const;

	void setInput(const AutocompleteTokenData& data, TokenCollection::QueryResult* result);

	int getRowHeight() const;

	void paint(Graphics& g) override;


	void paintOverChildren(Graphics& g) override;

	int getNumDisplayedRows() const;

	float getScaleFactor() const;

	void resized() override;

	OwnedArray<Item> items;
	int viewIndex = 0;

	Range<int> displayedRange;
	String currentInput;

	TokenCollection::List currentList;

	bool exclusive = false;
	ScrollBar scrollbar;
	ScrollbarFader fader;
	bool allowPopup = false;

	ScopedPointer<HelpPopup> helpPopup;

	WeakReference<TextEditor> editor;
};
#endif

}
