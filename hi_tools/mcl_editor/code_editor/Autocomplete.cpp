#include "Autocomplete.h"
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

namespace mcl
{
using namespace juce;


bool CompletionContext::inComment(String::CharPointerType begin, String::CharPointerType end, bool inBlock)
{
	juce_wchar quote = 0;
	bool inLine = false;
	for (auto p = begin; p != end; ++p)
	{
		const auto c = *p;
		if (c == '\r' || c == '\n')
		{
			inLine = false;
			quote = 0;
			continue;
		}
		if (inLine)
			continue;
		const auto next = p + 1 == end ? 0 : p[1];
		if (inBlock)
		{
			if (c == '*' && next == '/')
			{
				inBlock = false;
				++p;
			}
		}
		else if (quote != 0)
		{
			if (c == '\\' && next != 0)
				++p;
			else if (c == quote)
				quote = 0;
		}
		else if (c == '"' || c == '\'')
			quote = c;
		else if (c == '/' && (next == '/' || next == '*'))
		{
			inBlock = next == '*';
			inLine = next == '/';
			++p;
		}
	}
	return inBlock || inLine;
}

CompletionContext CompletionContext::parse(const String& line, int column, bool startsInBlockComment)
{
	CompletionContext result;
	column = jlimit(0, line.length(), column);
	const auto begin = line.getCharPointer();
	auto start = begin + column;
	result.isComment = inComment(begin, start, startsInBlockComment);
	if (result.isComment)
		return result;

	auto isWord = [](juce_wchar c) { return CharacterFunctions::isLetterOrDigit(c) || c == '_'; };
	auto end = start;
	int first = column, last = column;
	while (start != begin && isWord(*(start - 1)))
	{
		--start;
		--first;
	}
	while (isWord(*end))
	{
		++end;
		++last;
	}
	result.input = String(start, end);
	result.replacementRange = { first, last };

	auto p = start;
	while (p != begin)
	{
		auto c = *(p - 1);
		if (isWord(c) || c == '.' || c == '!')
			--p;
		else if (c == ':' && p - 1 != begin && *(p - 2) == ':')
			p -= 2;
		else if (c == ')' || c == ']' || c == '>')
		{
			const juce_wchar open = c == ')' ? '(' : (c == ']' ? '[' : '<');
			auto q = p;
			int depth = 0;
			do
			{
				--q;
				if (*q == ';')
					break;
				depth += *q == c ? 1 : (*q == open ? -1 : 0);
			} while (q != begin && depth > 0);
			if (depth != 0)
				break;
			p = q;
		}
		else
			break;
	}
	result.previousExpression = String(p, start).removeCharacters("!");
	return result;
}

TokenCollection::QueryResult TokenCollection::query(const UriLocation& location, const String& previousTokens) const
{
	QueryResult result;
	for (auto* provider : tokenProviders)
	{
		List local;
		if (provider->addTokensWithContext(local, location, previousTokens) == Provider::ContextResult::Exclusive)
			return { std::move(local), true };
		result.tokens.addArray(local);
	}
	appendCachedTokens(result.tokens);
	return result;
}

TokenCollection::List TokenCollection::filter(const List& candidates, const String& input,
                                             const String& receiver, int lineNumber, bool inspecting)
{
	List matches;
	for (auto t : candidates)
	{
		if (matches.size() > 8192)
			break;
		if ((inspecting || !t->inspectionOnly) && t->matches(input, receiver, lineNumber))
			matches.add(t);
	}
	if (input.isNotEmpty())
	{
		FuzzySorter sorter(input);
		matches.sort(sorter);
	}
	return matches;
}

#if !HISE_NO_GUI_TOOLS
void Autocomplete::Item::mouseUp(const MouseEvent& e)
{
	auto editor = findParentComponentOfClass<Autocomplete>()->editor;
	editor->closeAutocomplete(true, token->getCodeToInsert(input), token->getSelectionRangeAfterInsert(input));
}

Colour Autocomplete::Item::getItemColour() const
{
	const auto id = token->syntaxColourId;
	if (id < 0) return token->c;
	auto* popup = findParentComponentOfClass<Autocomplete>();
	auto* editor = popup != nullptr ? popup->editor.get() : nullptr;
	if (editor != nullptr && isPositiveAndBelow(id, editor->colourScheme.types.size()))
		return editor->colourScheme.types[id].colour;
	return token->c;
}

juce::AttributedString Autocomplete::Item::createDisplayText() const
{
	AttributedString s;

	auto text = token->tokenContent;

	auto beforeIndex = text.toLowerCase().indexOf(input.toLowerCase());

	auto before = text.substring(0, beforeIndex);
	auto between = text.substring(beforeIndex, beforeIndex + input.length());
	auto after = text.substring(beforeIndex + input.length());

	auto sf = findParentComponentOfClass<Autocomplete>()->getScaleFactor();

	auto nf = GLOBAL_MONOSPACE_FONT().withHeight(16.0f * sf);

	auto bf = nf.boldened();

	const auto colour = token->syntaxColourId >= 0 ? getItemColour() : Colours::white;
	s.append(before, nf, colour.withMultipliedAlpha(0.7f));
	s.append(between, bf, colour);
	s.append(after, nf, colour.withMultipliedAlpha(0.7f));

	return s;
}

void Autocomplete::Item::paint(Graphics& g)
{
	auto selected = isSelected();

	auto over = isMouseOver(true);
	auto down = isMouseButtonDown(true);

	g.fillAll(Colour(0xFF373737));

	Colour c(0xFF444444);

	if (over)
		c = c.brighter(0.05f);
	if (down)
		c = c.brighter(0.1f);

	g.setColour(c);

	auto b = getLocalBounds().toFloat();
	b.removeFromBottom(1.0f);

	auto bar = b.removeFromLeft(3.0f);

	g.fillRect(b);




	if (selected)
	{
		g.setGradientFill(ColourGradient(Colour(0xFF666666), { 0.0f, 0.f }, Colour(0xFF555555), { 0.0f, (float)getHeight() }, false));
		g.fillRect(b);
	}

	Font f;

	g.setFont(f);
	g.setColour(Colours::white.withAlpha(0.8f));

	auto tBounds = getLocalBounds().toFloat();
	tBounds = tBounds.withSizeKeepingCentre(tBounds.getWidth() - 10.0f, tBounds.getHeight() * 0.8f);

	

	g.setColour(getItemColour());
	g.fillRect(bar);
	
	tBounds.removeFromLeft(3);

	auto s = createDisplayText();
	s.draw(g, tBounds);
}



Autocomplete::Autocomplete(const AutocompleteTokenData& data, TokenCollection::QueryResult& result, TextEditor* editor_) :
	scrollbar(true),
	shadow(DropShadow(Colours::black.withAlpha(0.7f), 5, Point<int>())),
	editor(editor_)
{
	addAndMakeVisible(scrollbar);
	fader.addScrollBarToAnimate(scrollbar);
	setInput(data, &result);
	scrollbar.addListener(this);
}

bool Autocomplete::keyPressed(const KeyPress& key, Component*)
{
	allowPopup = true;
		
	if (key == KeyPress::returnKey)
	{
		if (editor->incParameter())
		{
			editor->closeAutocomplete(false, getCurrentText(), {});
			return true;
		}

		editor->closeAutocomplete(true, getCurrentText(), getSelectionRange(currentInput));
		
		return true;
	}

	if (key == KeyPress::escapeKey || key == KeyPress::leftKey || key == KeyPress::rightKey)
	{
		editor->closeAutocomplete(true, {}, {});
		return key == KeyPress::escapeKey;
	}

	if (key == KeyPress::pageDownKey || key == KeyPress::pageUpKey)
	{
		selectNextItem(key == KeyPress::pageDownKey, 7);
	}

	if (key == KeyPress::upKey || key == KeyPress::downKey)
	{
		
		selectNextItem(key == KeyPress::downKey);
		return true;
	}

	editor->repaint();
	return false;
}

void Autocomplete::cancel()
{
	setSize(0, 0);
	Component::SafePointer<Autocomplete> safeThis(this);

	auto f = [safeThis]()
	{
		if (safeThis.getComponent() != nullptr)
		{
			if (auto p = safeThis.getComponent()->editor)
			{
				p->closeAutocomplete(false, {}, {});
			}
		}
	};

	MessageManager::callAsync(f);
}

void Autocomplete::setInput(const AutocompleteTokenData& data, TokenCollection::QueryResult* result)
{
	if (result != nullptr)
	{
		exclusive = result->exclusive;
		currentList = std::move(result->tokens);
		if (!exclusive) SimpleDocumentTokenProvider::addTokensStatic(currentList, editor->docRef);
	}

	const auto& input = data.input;
	const auto& previousToken = data.tokenBefore;
	if (editor->includeDotInAutocomplete)
		currentInput = previousToken + input;
	else
		currentInput = input;

	auto currentlyDisplayedItem = getCurrentText();
	items.clear();

	viewIndex = 0;

	// Exclusive providers already matched the prefix and may specify an ordered choice list.
	auto matches = exclusive ? currentList : TokenCollection::filter(currentList, input, previousToken, data.lineNumber);

	for(auto t: matches)
	{
		if (t->tokenContent == currentlyDisplayedItem)
				viewIndex = items.size();

		items.add(createItem(t, currentInput));

		addAndMakeVisible(items.getLast());
	}


	int numLinesFull = 7;

	if (isPositiveAndBelow(numLinesFull, items.size()))
	{
		displayedRange = { 0, numLinesFull };

		displayedRange = displayedRange.movedToStartAt(viewIndex);

		if (displayedRange.getEnd() >= items.size())
		{
			displayedRange = displayedRange.movedToEndAt(items.size() - 1);
		}

	}
	else
		displayedRange = { 0, items.size() };

	scrollbar.setRangeLimits({ 0.0, (double)items.size() });

	setDisplayedIndex(viewIndex);

	auto h = getNumDisplayedRows() * getRowHeight();

	if (items.size() == 0)
		cancel();

	if (isSingleMatch())
	{
		cancel();
	}
	else
	{
		auto maxWidth = 0;

		auto nf = Font(GLOBAL_MONOSPACE_FONT().getTypefaceName(), 16.0f * getScaleFactor(), Font::plain);

		for (auto& i : items)
		{

			maxWidth = jmax(maxWidth, nf.getStringWidth(i->token->tokenContent) + 30);
		}

		maxWidth = jmax(JUCE_LIVE_CONSTANT_OFF(500), maxWidth);

		setSize(maxWidth, h);
		resized();
		repaint();
	}
}

float Autocomplete::getScaleFactor() const
{
	return editor->transform.getScaleFactor();
}

TokenCollection::ExpressionParser::ExpressionParser(CodeDocument::Position& pos_) :
	docToUse(pos_.getOwner()),
	pos(pos_)
{}

TokenCollection::ExpressionParser::ExpressionParser(const String & code, int line, int col) :
	docToUse(&doc)
{
	doc.replaceAllContent(code);
	pos = CodeDocument::Position(doc, line, col);
}

void TokenCollection::ExpressionParser::addLspLocation(
	DynamicObject::Ptr lspObject, const AutocompleteTokenData& data) const
{
	const auto selection = data.autocompleteSelection.oriented();
	auto createPosition = [](Point<int> p)
	{
		auto obj = new DynamicObject();
		obj->setProperty("line", p.x);
		obj->setProperty("character", p.y);
		return var(obj);
	};

	DynamicObject::Ptr range = new DynamicObject();
	range->setProperty("start", createPosition(selection.head));
	range->setProperty("end", createPosition(selection.tail));

	DynamicObject::Ptr edit = new DynamicObject();
	edit->setProperty("range", var(range.get()));
	edit->setProperty("newText", lspObject->getProperty("insertText"));
	lspObject->setProperty("textEdit", var(edit.get()));
}

AutocompleteTokenData TokenCollection::ExpressionParser::createTokenData() const
{
	mcl::TextDocument mclDoc(*const_cast<CodeDocument*>(docToUse), TextDocument::InitialisationMode::LineContentOnly);

	Point<int> lineAndCol;

	lineAndCol.x = pos.getLineNumber();
	lineAndCol.y = pos.getIndexInLine();

	return mclDoc.createAutocompleteData(lineAndCol);
}

#endif

TokenCollection::Token::Token(const String& text):
	tokenContent(text)
{}

TokenCollection::Token::~Token()
{}

bool TokenCollection::Token::matches(const String& input, const String& previousToken, int lineNumber) const
{
	auto textMatches = matchesInput(input, tokenContent);
	auto scopeMatches = tokenScope.isEmpty() || tokenScope.contains(lineNumber);
	return textMatches && scopeMatches;
}

bool TokenCollection::Token::matchesInput(const String& input, const String& code)
{
	auto inputLength = input.length();
            
	if (inputLength <= 2)
		return code.toLowerCase().startsWith(input.toLowerCase());
	else
		return code.toLowerCase().contains(input.toLowerCase());
}

bool TokenCollection::Token::equals(const Token* other) const
{
	return other->tokenContent == tokenContent;
}

bool TokenCollection::Token::operator==(const Token& other) const
{
	return equals(&other) && other.equals(this);
}

Array<Range<int>> TokenCollection::getSelectionFromFunctionArgs(const String& input)
{
	Array<Range<int>> parameterRanges;

	auto code = input;

	auto ptr = code.getCharPointer();
	auto start = ptr;
	auto end = start + code.length();

	int thisRangeStart = 0;
	const int delta = 0;

	while (ptr != end)
	{
		auto c = *ptr;

		switch (c)
		{
		case '(':
		case '<':
			thisRangeStart = (int)(ptr - start) + 1;
			break;
		case ',':
			{
				auto pos = (int)(ptr - start);

				Range<int> r(thisRangeStart + delta, pos + delta);

				if(r.getLength() > 0)
					parameterRanges.add(r);

				thisRangeStart = pos + 1;

				if (ptr[1] == ' ')
					thisRangeStart++;
				break;
			}
		case ')':
		case '>':
			{
				auto pos = (int)(ptr - start);

				Range<int> r(thisRangeStart + delta, pos + delta);

				if(r.getLength() > 0)
					parameterRanges.add(r);
				break;
			}
		}

		ptr++;
	}

	return parameterRanges;
}

MarkdownLink TokenCollection::Token::getLink() const
{ return MarkdownLink(); }

String TokenCollection::Token::getCodeToInsert(const String& input) const
{ return tokenContent; }



TokenCollection::Provider::~Provider()
{}

void TokenCollection::Provider::signalRebuild()
{
	if (assignedCollection != nullptr)
		assignedCollection->signalRebuild();
}

void TokenCollection::Provider::signalClear(NotificationType n)
{
	if(assignedCollection != nullptr)
		assignedCollection->signalClear(n);
}

void TokenCollection::clearTokenProviders()
{
	tokenProviders.clear();
	tokens.clear();
}

void TokenCollection::addTokenProvider(Provider* ownedProvider)
{
	tokenProviders.add(ownedProvider);
	ownedProvider->assignedCollection = this;
}

void TokenCollection::rebuild()
{
	tryRebuildTokens();
}

bool TokenCollection::tryRebuildTokens()
{
	List newTokens;
	for (auto provider : tokenProviders)
	{
		if (shouldAbort())
			return false;

		provider->addTokens(newTokens);
	}

	// ReferenceCountedArray::sort is noexcept. Never throw from its comparator to cancel a rebuild.
	if (shouldAbort())
		return false;

	Sorter sorter;
	newTokens.sort(sorter);
	if (shouldAbort())
		return false;

	tokens.swapWith(newTokens);
	return true;
}

#if !HISE_NO_GUI_TOOLS
ThreadedTokenCollection::ThreadedTokenCollection(const Identifier& id) :
	TokenCollection(id), Thread("TokenRebuildThread", HISE_DEFAULT_STACK_SIZE)
{}

ThreadedTokenCollection::~ThreadedTokenCollection()
{
	stopThread(1000);
	cancelPendingUpdate();
}

void ThreadedTokenCollection::setEnabled(bool shouldBeEnabled, bool isDirty)
{
	if (shouldBeEnabled != enabled)
	{
		enabled = shouldBeEnabled;

		if (enabled && !buildLock.writeAccessIsLocked() && isDirty)
			signalRebuild();
	}
}

void ThreadedTokenCollection::signalRebuild()
{
	if (!enabled || !useBackgroundThread || rebuildPending.exchange(true))
		return;

	stopThread(1000);
	startThread();
}

void ThreadedTokenCollection::signalClear(NotificationType n)
{
	if (!enabled)
		return;

	{
		SimpleReadWriteLock::ScopedMultiWriteLock sl(buildLock);
		dirty = false;
		TokenCollection::signalClear(n);
		currentHash = 0;
		cancelPendingUpdate();
	}
        
	for(auto l: listeners)
	{
		if(l != nullptr)
			l->tokenListWasRebuild();
	}
}

void ThreadedTokenCollection::run()
{
	rebuildPending = false;

	if(useBackgroundThread)
		PerfettoHelpers::setCurrentThreadName("TokenRebuildThread");

	TRACE_EVENT("scripting", "rebuild autocomplete tokens");

	// Editor listeners can be removed while this worker runs. Notify them via handleAsyncUpdate only.
	dirty = true;
	rebuild();
}

void ThreadedTokenCollection::clearTokenProviders()
{
	if (!enabled)
		return;

	SimpleReadWriteLock::ScopedMultiWriteLock sl(buildLock);
	TokenCollection::clearTokenProviders();
	currentHash = 0;
}

void ThreadedTokenCollection::addTokenProvider(Provider* ownedProvider)
{
	if (!enabled)
	{
		delete ownedProvider;
		return;
	}

	bool startRebuild;
	{
		SimpleReadWriteLock::ScopedMultiWriteLock sl(buildLock);
		TokenCollection::addTokenProvider(ownedProvider);
		startRebuild = tokenProviders.size() == 1 && useBackgroundThread;
	}

	if (startRebuild)
		startThread();
}

void ThreadedTokenCollection::appendCachedTokens(List& target) const
{
	SimpleReadWriteLock::ScopedReadLock sl(buildLock);
	TokenCollection::appendCachedTokens(target);
}

bool ThreadedTokenCollection::shouldAbort()
{
	for (auto p : tokenProviders)
		if (p->shouldAbortTokenRebuild(this))
			return true;

	return false;
}

bool ThreadedTokenCollection::hasEntries(const String& input, const String& previousToken, int lineNumber) const
{
	if (CharacterFunctions::isDigit(previousToken[0]))
		return false;

	if (auto sl = SimpleReadWriteLock::ScopedTryReadLock(buildLock))
	{
		for (auto t : tokens)
		{
			if (dirty || isThreadRunning())
				return false;

			if (!t->inspectionOnly && t->matches(input, previousToken, lineNumber))
				return true;
		}
	}

	return false;
}

void ThreadedTokenCollection::addListener(Listener* l)
{
	listeners.addIfNotAlreadyThere(l);
}

void ThreadedTokenCollection::removeListener(Listener* l)
{
	listeners.removeAllInstancesOf(l);
}

void ThreadedTokenCollection::handleAsyncUpdate()
{
	if (!enabled)
		return;

	for (auto l : listeners)
	{
		if (l != nullptr)
			l->tokenListWasRebuild();
	}
}

int64 ThreadedTokenCollection::getHashFromTokens(const List& l)
{
	int64 hash = 0;

	for (auto& t : l)
	{
		hash += t->tokenContent.hashCode();
	}

	return hash;
}

void ThreadedTokenCollection::rebuild()
{
	if (!enabled)
		return;

	if(useBackgroundThread)
		PerfettoHelpers::setCurrentThreadName("Token Rebuild Thread");
    
	if (dirty)
	{
        TRACE_EVENT("scripting", "get build lock");
        
		SimpleReadWriteLock::ScopedMultiWriteLock sl(buildLock);
		TRACE_EVENT("scripting", "rebuild tokens");
		if (!tryRebuildTokens())
			return;

		const auto newHash = getHashFromTokens(tokens);
		if (newHash != currentHash)
		{
			currentHash = newHash;
			triggerAsyncUpdate();
		}
			
		dirty = false;
	}
}

bool ThreadedTokenCollection::isEnabled() const
{ return enabled; }

#endif

int TokenCollection::Sorter::compareElements(Token* first, Token* second) const
{
	if (first->priority > second->priority)
		return -1;

	if (first->priority < second->priority)
		return 1;

	return first->tokenContent.compareIgnoreCase(second->tokenContent);
}

TokenCollection::FuzzySorter::FuzzySorter(const String& e):
	exactSearchTerm(e)
{
            
}

int TokenCollection::FuzzySorter::compareElements(Token* first, Token* second) const
{
	auto s1 = first->tokenContent;
	auto s2 = second->tokenContent;
            
	auto exactMatch1 = s1.contains(exactSearchTerm);
	auto exactMatch2 = s2.contains(exactSearchTerm);
            
	if(exactMatch1 && !exactMatch2)
		return -1;
            
	if(!exactMatch1 && exactMatch2)
		return 1;

	if(first->priority == -100 && second->priority != -100)
		return 1;
	if(first->priority != -100 && second->priority == -100)
		return -1;

	auto startsWith1 = s1.startsWith(exactSearchTerm);
	auto startsWith2 = s2.startsWith(exactSearchTerm);
            
	if(startsWith1 && !startsWith2)
		return -1;
            
	if(!startsWith1 && startsWith2)
		return 1;
            
	if(first->priority > second->priority)
		return -1;
            
	if(second->priority > first->priority)
		return 1;
            
	return first->tokenContent.compareIgnoreCase(second->tokenContent);
}

void TokenCollection::sortForInput(const String& input)
{
	FuzzySorter fs(input);
	tokens.sort(fs);
}

#if !HISE_NO_GUI_TOOLS
SimpleDocumentTokenProvider::SimpleDocumentTokenProvider(CodeDocument& doc):
	CoallescatedCodeDocumentListener(doc)
{}

void SimpleDocumentTokenProvider::timerCallback()
{
	signalRebuild();
	stopTimer();
}

void SimpleDocumentTokenProvider::codeChanged(bool cond, int i, int i1)
{
	startTimer(5000);
}

void SimpleDocumentTokenProvider::addTokens(TokenCollection::List& tokens)
{
	addTokensStatic(tokens, lambdaDoc);
}

namespace
{
struct DocumentWordToken : public TokenCollection::Token
{
	explicit DocumentWordToken(const String& word) : Token(word) {}

	bool matches(const String& input, const String& previousToken, int lineNumber) const override
	{
		if (previousToken.endsWith(".") || previousToken.endsWith("::"))
			return false;

		return Token::matches(input, previousToken, lineNumber);
	}
};
}

void SimpleDocumentTokenProvider::addTokensStatic(TokenCollection::List& tokens, const CodeDocument& lambdaDoc)
{
	CodeDocument::Iterator it(lambdaDoc);
	String currentString;
	StringArray existingTokens;

	int numChars = 0;

	while (!it.isEOF())
	{
		auto c = it.nextChar();
		
		if (CharacterFunctions::isLetter(c) || (c == '_') || (currentString.isNotEmpty() && CharacterFunctions::isLetterOrDigit(c)))
		{
			currentString << c;
			numChars++;
		}
		else
		{
			if (numChars > 2 && numChars < 60 && !existingTokens.contains(currentString))
			{
				existingTokens.add(currentString);

				auto nt = new DocumentWordToken(currentString);
				nt->priority = -100;
				nt->c = Colours::grey;
				nt->markdownDescription << "local token, first occurrence at `Line " + String(it.getLine()+1) + "`";
				tokens.add(nt);
			}

			numChars = 0;
			currentString = {};
		}
	}
}

struct CodeSnippetProvider::CodeSnippetToken: public mcl::TokenCollection::Token
{
	CodeSnippetToken(const var& jsonData):
	  Token(jsonData["name"])
	{
		priority = -50;// jsonData["priority"];
		markdownDescription = jsonData["description"];
		c = Colours::yellow;
		snippetCode = jsonData["code"];

		

		auto start = snippetCode.begin();
		auto end = snippetCode.end();
		auto ptr = start;

		Array<int> indexes;
		codeToInsert.preallocateBytes(snippetCode.length());

		while(ptr != end)
		{
			if(*ptr == '$')
			{
				indexes.add(static_cast<int>((ptr - start)) - indexes.size());
			}
			else
			{
				codeToInsert << *ptr;
			}

			ptr++;
		}

		if(!indexes.isEmpty())
		{
			for(int i = 0; i < indexes.size(); i += 2)
			{
				selectionRange.add(Range<int>(indexes[i] , indexes[i+1]));
			}
		}
	}

	Array<Range<int>> getSelectionRangeAfterInsert(const String& input) const override
	{
		return selectionRange;
	}

	/** Override this method if you want to customize the code that is about to be inserted. */
	String getCodeToInsert(const String& input) const override
	{
		return codeToInsert;
	}

	Array<Range<int>> selectionRange;
	String snippetCode;
	String codeToInsert;
};

void CodeSnippetProvider::addTokens(mcl::TokenCollection::List& tokens)
{
	for(auto f: getSnippetFiles())
	{
		var list;
		auto ok = JSON::parse(f.loadFileAsString(), list);

		if(ok.failed())
		{
			String em;
			em << "Error parsing JSON file " << f.getFileName() << ": " << ok.getErrorMessage();
			reportParsingError(em);
			break;
		}

		if(list.isArray())
		{
			for(const auto& v: *list.getArray())
			{
				auto lid = v["language"].toString();

				if(lid.isNotEmpty() && Identifier(lid) != getLanguageId())
					continue;

				auto ct = new CodeSnippetToken(v);

				if(ct->tokenContent.isEmpty())
					reportParsingError("Missing name for token " + JSON::toString(v));

				if(ct->codeToInsert.isEmpty())
					reportParsingError("Empty content for token " + JSON::toString(v));

				tokens.add(ct);
			}
		}
	}
}

Autocomplete::ParameterSelection::ParameterSelection(TextDocument& doc, int start, int end):
	s(doc.getCodeDocument(), start),
	e(doc.getCodeDocument(), end)
{
	s.setPositionMaintained(true);
	e.setPositionMaintained(true);

	tooltip = doc.getCodeDocument().getTextBetween(s, e);
}

Selection Autocomplete::ParameterSelection::getSelection() const
{
	mcl::Selection sel(s.getLineNumber(), s.getIndexInLine(), e.getLineNumber(), e.getIndexInLine());
	return sel;
}

Autocomplete::HelpPopup::HelpPopup(Autocomplete* p):
	ac(p)
{
	addAndMakeVisible(display);

	display.setResizeToFit(true);

	p->addComponentListener(this);
}

Autocomplete::HelpPopup::~HelpPopup()
{
	if (ac != nullptr)
		ac->removeComponentListener(this);
}

void Autocomplete::HelpPopup::componentMovedOrResized(Component& component, bool cond, bool cond1)
{
	setTopLeftPosition(component.getBounds().getBottomLeft());
	setSize(jmax(300, component.getWidth()), jmin<int>((int)display.totalHeight + 20, 250));
}

void Autocomplete::HelpPopup::refreshText()
{
	if (auto i = ac->items[ac->viewIndex])
	{
		auto t = i->token->markdownDescription;

		if (t.isEmpty())
		{
			setVisible(false);
			return;
		}
					
		setVisible(true);
		display.setText(t);
	}
}

void Autocomplete::HelpPopup::resized()
{
	display.setBounds(getLocalBounds().reduced(10));
	
}

void Autocomplete::HelpPopup::paint(Graphics& g)
{
	g.fillAll(Colour(0xFF333333));
	g.setColour(Colours::white.withAlpha(0.2f));
	g.drawRect(getLocalBounds().toFloat(), 1.0f);
}

Autocomplete::Item::Item(TokenCollection::TokenPtr t, const String& input_):
	token(t),
	input(input_)
{
	setRepaintsOnMouseActivity(true);
}

bool Autocomplete::Item::isSelected()
{
	if (auto p = findParentComponentOfClass<Autocomplete>())
	{
		if (isPositiveAndBelow(p->viewIndex, p->items.size()))
			return p->items[p->viewIndex] == this;
	}

	return false;
}

Autocomplete::~Autocomplete()
{
}

Array<Range<int>> Autocomplete::getSelectionRange(const String& input) const
{
	if (isPositiveAndBelow(viewIndex, items.size()))
	{
		return items[viewIndex]->token->getSelectionRangeAfterInsert(input);
	}

	return {};
}

String Autocomplete::getCurrentText() const
{
	if (isPositiveAndBelow(viewIndex, items.size()))
	{
		return items[viewIndex]->token->getCodeToInsert(currentInput);
	}

	return {};
}

void Autocomplete::scrollBarMoved(ScrollBar* scrollBarThatHasMoved, double newRangeStart)
{
	displayedRange = displayedRange.movedToStartAt((int)newRangeStart);
	resized();
}

void Autocomplete::selectNextItem(bool showNext, int delta)
{
	if (showNext)
		viewIndex = jmin(viewIndex + delta, items.size() - 1);
	else
		viewIndex = jmax(0, viewIndex - delta);

	setDisplayedIndex(viewIndex);

}

void Autocomplete::mouseWheelMove(const MouseEvent& e, const MouseWheelDetails& wheel)
{
	auto start = displayedRange.getStart();

	start -= (wheel.deltaY * 8);

	displayedRange = displayedRange.movedToStartAt(start);

	if (displayedRange.getEnd() >= items.size())
		displayedRange = displayedRange.movedToEndAt(items.size() - 1);
	if (displayedRange.getStart() < 0)
		displayedRange = displayedRange.movedToStartAt(0);

	scrollbar.setCurrentRange({ (double)displayedRange.getStart(), (double)displayedRange.getEnd() }, dontSendNotification);

	resized();
}

void Autocomplete::setDisplayedIndex(int index)
{
	if (displayedRange.isEmpty())
	{
		helpPopup = nullptr;
		return;
	}

	if (!displayedRange.contains(viewIndex))
	{
		if (viewIndex < displayedRange.getStart())
			displayedRange = displayedRange.movedToStartAt(viewIndex);
		else
			displayedRange = displayedRange.movedToEndAt(viewIndex + 1);
	}

	if (displayedRange.getEnd() > items.size())
		displayedRange = displayedRange.movedToEndAt(items.size() - 1);

	if (displayedRange.getStart() < 0)
		displayedRange = displayedRange.movedToStartAt(0);


	scrollbar.setCurrentRange({ (double)displayedRange.getStart(), (double)displayedRange.getEnd() });

		

	if (allowPopup && helpPopup == nullptr && getParentComponent() != nullptr)
	{
		helpPopup = new HelpPopup(this);

		getParentComponent()->addAndMakeVisible(helpPopup);
		helpPopup->setTransform(getTransform());
	}

	if (helpPopup != nullptr)
	{
		helpPopup->componentMovedOrResized(*this, false, false);
		helpPopup->refreshText();
		helpPopup->componentMovedOrResized(*this, false, false);
	}

	resized();
	repaint();
}

Autocomplete::Item* Autocomplete::createItem(const TokenCollection::TokenPtr t, const String& input)
{
	return new Item(t, input);
}

bool Autocomplete::isSingleMatch() const
{
	if (items.size() == 1)
	{
		return items.getFirst()->token->tokenContent == currentInput;
	}

	return false;
}

int Autocomplete::getRowHeight() const
{
	return roundToInt(28.0f * getScaleFactor());
}

void Autocomplete::paint(Graphics& g)
{
	g.fillAll(Colour(0xFF282828));
}

void Autocomplete::paintOverChildren(Graphics& g)
{
	auto b = getLocalBounds();
	g.setColour(JUCE_LIVE_CONSTANT_OFF(Colour(0xff434343)));
	g.drawRect(b.toFloat(), 1.0f);
}

int Autocomplete::getNumDisplayedRows() const
{
	return displayedRange.getLength();
}

void Autocomplete::resized()
{
	auto scrollbarVisible = items.size() != displayedRange.getLength();

	scrollbar.setVisible(scrollbarVisible);

	auto b = getLocalBounds();

	if (scrollbarVisible)
	{

		scrollbar.setBounds(b.removeFromRight(10));
	}

	auto h = getRowHeight();

	Rectangle<int> itemBounds = { b.getX(), b.getY() - displayedRange.getStart() * h, b.getWidth(), h };

	for (auto i : items)
	{
		i->setBounds(itemBounds);
		itemBounds.translate(0, h);
	}
}

void Autocomplete::ParameterSelection::rebuildPosition(TextDocument& doc, AffineTransform t)
{
	p = HighlightComponent::getOutlinePath(doc, getSelection());
	p.applyTransform(t);

#if 0
	auto sel = getSelection();

	for (auto l : doc.getUnderlines(sel.oriented(), mcl::TextDocument::Metric::top))
	{
		juce::Rectangle<float> s(l.getStart(), l.getEnd().translated(0.0f, doc.getRowHeight()));

		bounds.add(s.transformedBy(t));
	}
#endif
}

void Autocomplete::ParameterSelection::draw(Graphics& g, Ptr currentlyActive)
{
	g.setColour(Colour(0x1100bcff));
	g.fillPath(p);

	if (currentlyActive.get() == this)
	{
		g.setColour(Colour(0x6600bcff));
		g.strokePath(p, PathStrokeType(1.0f));
	}
}
#endif

}
