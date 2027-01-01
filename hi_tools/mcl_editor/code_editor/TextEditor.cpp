#include "TextEditor.hpp"
/** ============================================================================
 *
 * TextEditor.cpp
 *
 * Copyright (C) Jonathan Zrake
 *
 * You may use, distribute and modify this code under the terms of the GPL3
 * license.
 * =============================================================================
 */


namespace mcl
{

using namespace juce;


//==============================================================================
mcl::TextEditor::TextEditor(TextDocument& codeDoc)
: document(codeDoc)
, caret (document)
, gutter (document)
, linebreakDisplay(document)
, highlight (document)
, docRef(codeDoc.getCodeDocument())
, scrollBar(true)
, horizontalScrollBar(false)
, tokenCollection()
, tooltipManager(*this)
, autocompleteTimer(*this)
, diagnosticsTimer(*this)
, plaf(new LookAndFeel_V3())
, inplaceDebugValueManager(*this)
{
	//tokenCollection.addTokenProvider(new SimpleDocumentTokenProvider(docRef));

	document.addSelectionListener(this);
	startTimer(500);

    lastTransactionTime = Time::getApproximateMillisecondCounter();
    document.setSelections ({ Selection() }, false);

	

	docRef.addListener(this);
	addAndMakeVisible(scrollBar);
	
	docRef.removeListener(&document);
	docRef.addListener(&document);

	
	
	scrollBar.addListener(this);
    sf.addScrollBarToAnimate(scrollBar);
    sf.addScrollBarToAnimate(horizontalScrollBar);
    
    setFont (GLOBAL_MONOSPACE_FONT().withHeight(19.0f));

    translateView (gutter.getGutterWidth(), 0); 
    setWantsKeyboardFocus (true);

	addAndMakeVisible(linebreakDisplay);
    addAndMakeVisible (highlight);
    addAndMakeVisible (caret);
    addAndMakeVisible (gutter);
	addAndMakeVisible(horizontalScrollBar);
	horizontalScrollBar.setColour(ScrollBar::ColourIds::thumbColourId, Colours::white.withAlpha(0.05f));
	horizontalScrollBar.addListener(this);

	setOpaque(true);

	struct Type
	{
		String name;
		uint32 colour;
	};

	const Type types[] =
	{
		{ "Error", 0xffBB3333 },
		{ "Comment", 0xff77CC77 },
		{ "Keyword", 0xffbbbbff },
		{ "Operator", 0xffCCCCCC },
		{ "Identifier", 0xffDDDDFF },
		{ "Integer", 0xffDDAADD },
		{ "Float", 0xffEEAA00 },
		{ "String", 0xffDDAAAA },
		{ "Bracket", 0xffFFFFFF },
		{ "Punctuation", 0xffCCCCCC },
		{ "Preprocessor Text", 0xffCC7777 },
		{ "ScopedStatement", 0xff88bec5 },
		{ "Preprocessor Deactive", 0xFF444444 }
	};

	for (unsigned int i = 0; i < sizeof(types) / sizeof(types[0]); ++i)  // (NB: numElementsInArray doesn't work here in GCC4.2)
		colourScheme.set(types[i].name, Colour(types[i].colour));


	setColour(CodeEditorComponent::ColourIds::highlightColourId, Colour(0xFF606060));

	setColour(CodeEditorComponent::ColourIds::backgroundColourId, Helpers::getEditorColour(Helpers::EditorBackgroundColour));
	setOpaque(false);
	setColour(CodeEditorComponent::ColourIds::lineNumberTextId, Colours::white);
	setColour(CodeEditorComponent::ColourIds::lineNumberBackgroundId, Colour(0x33FFFFFF));
	setColour(juce::CaretComponent::ColourIds::caretColourId, Colours::white);
	setColour(CodeEditorComponent::ColourIds::defaultTextColourId, Colour(0xFFBBBBBB));
	
	updateAfterTextChange();
}

mcl::TextEditor::~TextEditor()
{
	if(tokenCollection != nullptr)
		tokenCollection->removeListener(this);
	docRef.removeListener(this);
}

void mcl::TextEditor::setFont (Font font)
{
    document.setFont (font);
    repaint();
}

UriLocation TextEditor::createUriLocation(Selection s) const
{
	if (languageManager != nullptr)
		return languageManager->createUriLocation(CodeDocument::Position(document.getCodeDocument(), s.head.x, s.head.y));
	
	return {};
}

bool TextEditor::matchesUriLocation(const UriLocation& location) const
{
	if (languageManager != nullptr)
	{
		if(auto rootPos = languageManager->createUriLocation({}))
			return rootPos.sameUriAndProcessorId(location);	
	}

	return document.matchesLocation(location);
}

bool TextEditor::gotoLocation(const UriLocation& location)
{
	if (matchesUriLocation(location))
	{
		auto copy = location;

		if (!(location.getResolveState() & UriLocation::ResolveState::LineResolved))
		{
			jassert(location.getResolveState() | UriLocation::ResolveState::RawCharIndex);

			CodeDocument::Position pos(getDocument(), location.charIndex);
			copy.fillLocation(pos);
		}

		Selection s({ copy.line-1, copy.col-1 }, { copy.line-1, copy.col-1 });
		document.setSelections({ s }, true);
		grabKeyboardFocusAsync();
		return true;
	}

	return false;
}

void mcl::TextEditor::setText (const String& text)
{
    document.replaceAll (text);
    repaint();
}

void TextEditor::scrollToLine(float centerLine, bool scrollToLine)
{
	auto H = document.getBounds().getHeight();

	centerLine -= (float)getNumDisplayedRows() / 2.0f;

	auto y = document.getBoundsOnRow(centerLine, { 0, 1 }, GlyphArrangementArray::ReturnLastCharacter).getRectangle(0).getY();

	if (scrollToLine)
		y = (float)roundToInt(y);

	if (translation.y != -y)
	{
		translation.y = jlimit(jmin(0.f, -H + getHeight()/viewScaleFactor), 0.0f, -y) * viewScaleFactor;

		updateViewTransform();
	}
}

void TextEditor::timerCallback()
{
	document.getCodeDocument().getUndoManager().beginNewTransaction();

	document.viewUndoManagerToUse->beginNewTransaction();
}

void TextEditor::setNewTokenCollectionForAllChildren(Component* any, const Identifier& languageId, ThreadedTokenCollection::Ptr newCollection)
{
	if(newCollection == nullptr)
		newCollection = new ThreadedTokenCollection(languageId);
	
	auto top = any->getTopLevelComponent();

	Component::callRecursive<TextEditor>(top, [&](TextEditor* t)
	{
		if(t->languageManager != nullptr && t->languageManager->getLanguageId() == languageId && newCollection != nullptr)
		{
			t->tokenCollection = newCollection;
			newCollection->addListener(t);

			if(!newCollection->hasTokenProviders())
			{
				t->languageManager->addTokenProviders(newCollection.get());
			}
		}
			
		return false;
	}, false);

	newCollection->signalRebuild();
}

void TextEditor::setReadOnly(bool shouldBeReadOnly)
{
	readOnly = shouldBeReadOnly;
	caret.setVisible(!readOnly);
}

void TextEditor::setShowNavigation(bool shouldShowNavigation)
{
	resized();
}

void TextEditor::focusGained(FocusChangeType t)
{
	if (onFocusChange)
		onFocusChange(true, t);

	caret.startTimer(50);
}

Font TextEditor::getFont() const
{ return document.getFont(); }

void TextEditor::setGotoFunction(const GotoFunction& f)
{
	gotoFunction = f;
}

void TextEditor::clearWarningsAndErrors(UriError::SourceType sourceType)
{
	if(sourceType & UriError::SourceType::Debug)
		inplaceDebugValueManager.clear();

	if (sourceType == UriError::SourceType::All)
	{
		autofixButton = nullptr;
		errors.clear();
	}
	else
	{
		autofixButton = nullptr;

		for (int i = 0; i < errors.size(); i++)
		{
			if (errors[i]->originalError.sourceType == sourceType)
				errors.remove(i--);
		}
	}

	rebuildDiagnosticLines();
}


void TextEditor::addUriError(const UriError& e)
{
	jassert(matchesUriLocation(e));

	auto copy = e;

	auto rs = copy.getResolveState();

	jassert(rs & UriLocation::ResolveState::PathResolved);

	

	if (rs != UriLocation::ResolveState::FullyResolved)
	{
		if (rs == UriLocation::ResolveState::PathResolved)
		{
			if (copy.line != -1)
			{
				CodeDocument::Position pos(getDocument(), copy.line-1, 0);
				copy.fillLocation(pos);
			}
		}
		else if ((int)rs & (int)UriLocation::ResolveState::RawCharIndex)
		{
			CodeDocument::Position pos(getDocument(), copy.charIndex);
			copy.fillLocation(pos);
		}
		else if ((int)rs & (int)UriLocation::ResolveState::LineResolved)
		{
			CodeDocument::Position pos(getDocument(), copy.line-1, copy.col-1);
			copy.fillLocation(pos);
		}

		jassert(copy.getResolveState() == UriLocation::ResolveState::FullyResolved);
	}

	if (copy.sourceType == UriError::SourceType::Debug &&
		copy.errorType == UriError::ErrorType::Info)
	{
		inplaceDebugValueManager.push(copy);
		return;
	}

	switch (copy.errorType)
	{
	case UriError::ErrorType::Blink:
		gutter.sendBlinkMessage(copy.line);
		break;
	case UriError::ErrorType::Error:
		for (int i = 0; i < errors.size(); i++)
		{
			if(errors[i]->originalError.errorType != UriError::ErrorType::Error)
			{
				if (copy.line == errors[i]->originalError.line)
				{
					errors.remove(i--);
				}
			}
		}
	default:
		errors.add(new Error(document, copy));
		break;
	}

	rebuildDiagnosticLines();
}

void TextEditor::abortAutocomplete()
{
	autocompleteTimer.stopTimer();
}

void TextEditor::refreshLineWidth()
{
	auto actualLineWidth = (maxLinesToShow - gutter.getGutterWidth()) / viewScaleFactor;

	if (linebreakEnabled)
		document.setMaxLineWidth(actualLineWidth);
	else
		document.setMaxLineWidth(-1);
}

CodeDocument& TextEditor::getDocument()
{ return document.getCodeDocument(); }

TooltipWithArea::Data TextEditor::getTooltip(Point<float> position)
{
	for (auto ps : currentParameterSelection)
	{
		if (ps->p.getBounds().contains(position))
		{
			TooltipWithArea::Data d;
				
			d.id = "ps" + String(currentParameterSelection.indexOf(ps));
			d.relativePosition = ps->p.getBounds().getBottomLeft();
			d.text = ps->tooltip;
			return d;
		}
	}

	for (auto e : errors)
	{
		if (auto d = e->getTooltip(transform, position))
			return d;
	}

	if (!tokenTooltipFunction && languageTooltip)
	{
		auto index = document.findIndexNearestPosition(position.transformedBy(transform.inverted()));
		auto data = languageTooltip(CodeDocument::Position(getDocument(), index.x, index.y));
		data.relativePosition = position.translated(0.0f, 16.0f);
		return data;
	}

	if (tokenTooltipFunction)
	{
		auto s = document.getSelection(0);

		String token;

		Point<int> start, end;

		if (s.isSingular())
		{
			start = document.findIndexNearestPosition(position.transformedBy(transform.inverted()));
			end = start;
			
			document.navigate(start, mcl::TextDocument::Target::subword, mcl::TextDocument::Direction::backwardCol);
			document.navigate(end, mcl::TextDocument::Target::subword, mcl::TextDocument::Direction::forwardCol);

			token = document.getSelectionContent({ start, end });
		}
		else
		{
			start = s.head;
			end = s.tail;
			token = document.getSelectionContent(s);
		}

		if (token.isNotEmpty())
		{
			TooltipWithArea::Data d;
			d.id = Identifier(token);
			d.text = token;
			auto b = document.getBoundsOnRow(start.x, { start.y, end.y }, GlyphArrangementArray::OutOfBoundsMode::ReturnLastCharacter).getRectangle(0);
			d.relativePosition = b.getBottomLeft().transformedBy(transform);
			tokenTooltipFunction(d);

			return d;
		}
	}

	return {};
}

void TextEditor::refreshBreakpoints()
{
	gutter.setCurrentBreakline({}, nullptr);
}

bool TextEditor::gotoDefinition(Selection s1)
{
	if (gotoFunction)
	{
		if (s1.tail.isOrigin())
			s1 = document.getSelection(0);

		String selectedExpression;

		CodeDocument::Position pos(getDocument(), s1.head.x, s1.head.y);

		if (s1.isSingular())
		{
			const auto o = s1.tail;

			auto p = o;
			auto s = p;

			document.navigate(s, mcl::TextDocument::Target::subword, mcl::TextDocument::Direction::backwardCol);
			document.navigate(s, mcl::TextDocument::Target::cppToken, mcl::TextDocument::Direction::backwardCol);
			document.navigate(p, mcl::TextDocument::Target::subword, mcl::TextDocument::Direction::forwardCol);

			Selection tokenSelection(s.x, s.y, p.x, p.y);
			selectedExpression = document.getSelectionContent(tokenSelection);
		}
		else
		{
			selectedExpression = document.getSelectionContent(s1);
		}
			
		auto l = languageManager->createUriLocation(pos);
		return gotoFunction({ selectedExpression, l });
	}

	return false;
}

TextEditor::Action::Action(TextEditor* te, List nl, Ptr ncp):
	editor(te),
	oldList(te->currentParameterSelection),
	newList(std::move(nl)),
	oldCurrent(te->currentParameter),
	newCurrent(ncp)
{}

bool TextEditor::Action::undo()
{
	if (editor != nullptr)
	{
		editor->setParameterSelectionInternal(oldList, oldCurrent, false);
		return true;
	}

	return false;
}

bool TextEditor::Action::perform()
{
	if (editor != nullptr)
	{
		editor->setParameterSelectionInternal(newList, newCurrent, false);
		return true;
	}

	return false;
}

void TextEditor::setParameterSelectionInternal(Action::List l, Action::Ptr p, bool useUndo)
{
	if (useUndo)
	{
		auto a = new Action(this, l, p);
		document.getCodeDocument().getUndoManager().perform(a);
	}
	else
	{
		currentParameterSelection = l;
		currentParameter = p;

		if (currentParameter != nullptr)
			document.setSelections({ currentParameter->getSelection() }, false);

		grabKeyboardFocus();
		repaint();
	}
}

void TextEditor::clearParameters(bool useUndo)
{
	setParameterSelectionInternal({}, nullptr, useUndo);

#if OLD
		currentParameter = nullptr;
		currentParameterSelection.clear();
		repaint();
#endif
}

bool TextEditor::incParameter(bool useUndo)
{
	if (currentParameter != nullptr)
	{
		auto newIndex = currentParameterSelection.indexOf(currentParameter) + 1;

		if (auto next = currentParameterSelection[newIndex])
			setParameterSelectionInternal(currentParameterSelection, next, useUndo);
		else
		{
			setParameterSelectionInternal(currentParameterSelection, nullptr, useUndo);
			Point<int> p(postParameterPos.getLineNumber(), postParameterPos.getIndexInLine());
			document.setSelections({ Selection(p) }, true);
		}

		return true;
	}

	return false;
}

bool TextEditor::setParameterSelection(int index, bool useUndo)
{
	setParameterSelectionInternal(currentParameterSelection, currentParameterSelection[index], useUndo);

	return true;

#if OLD
		auto s = currentParameterSelection.size();

		if (isPositiveAndBelow(index, s))
		{
			currentParameter = currentParameterSelection[index];
			document.setSelections({ currentParameter->getSelection() });
			repaint();
			return true;
		}
		else
		{
			currentParameter = nullptr;
			repaint();
			return false;
		}

		return false;
#endif
}

void TextEditor::setDiagnosticsFunction(const std::function<void(bool)>& f)
{
	diagnosticsTimer.diagnosticsFunction = f;
}

void TextEditor::updateLineRanges()
{
	auto ranges = languageManager->createLineRange(document.getCodeDocument());
	document.getFoldableLineRangeHolder().setRanges(ranges);
	rebuildInplaceDebugValues();
}

void TextEditor::updateAfterTextChange(Range<int> rangeToInvalidate)
{
	if (!skipTextUpdate)
	{
		auto f = [rangeToInvalidate](TextEditor& te)
		{
			te.document.invalidate(rangeToInvalidate);

			if (te.languageManager != nullptr && rangeToInvalidate.getLength() > 1)
			{
				te.updateLineRanges();
			}

			te.updateSelections();
			te.rebuildDiagnosticLines();

			if (rangeToInvalidate.getLength() != 0 &&
				rangeToInvalidate.getLength() != te.document.getNumRows())
				te.autocompleteTimer.startAutocomplete();

			te.updateViewTransform();

			for (auto e : te.errors)
				e->rebuild();
		};

		SafeAsyncCall::callAsyncIfNotOnMessageThread<TextEditor>(*this, f);
	}
}

void TextEditor::setPopupLookAndFeel(LookAndFeel* ownedLaf)
{
	plaf = ownedLaf;
}

void TextEditor::setIncludeDotInAutocomplete(bool shouldInclude)
{
	includeDotInAutocomplete = shouldInclude;
}

int TextEditor::getFirstLineOnScreen() const
{
	auto rows = document.getRangeOfRowsIntersecting(getLocalBounds().toFloat().transformed(transform.inverted()));
	return rows.getStart();
}

void TextEditor::searchItemsChanged()
{
	if (document.getNumSelections() == 0)
		return;

	auto selectedLine = document.getSelection(0).head.x;

	Range<int> visibleLines = document.getRangeOfRowsIntersecting(getLocalBounds().toFloat().transformed(transform.inverted()));

	if (!visibleLines.contains(selectedLine))
	{
		auto firstLineToShow = jmax(0, selectedLine - 4);
		setFirstLineOnScreen(firstLineToShow);
	}

	updateSelections();
	repaint();
}

void TextEditor::setFirstLineOnScreen(int firstRow)
{
	translation.y = -document.getVerticalPosition(firstRow, TextDocument::Metric::top) * viewScaleFactor;
	translateView(0.0f, 0.0f);
}

void TextEditor::setTokenTooltipFunction(const TokenTooltipFunction& f)
{
	tokenTooltipFunction = f;
}

bool TextEditor::isLiveParsingEnabled() const
{ return enableLiveParsing; }

bool TextEditor::isPreprocessorParsingEnabled() const
{ return enablePreprocessorParsing; }

bool TextEditor::isReadOnly() const
{ return readOnly; }

void TextEditor::addPopupMenuFunction(const PopupMenuFunction& pf, const PopupMenuResultFunction& rf)
{
	popupMenuFunctions.add(pf);
	popupMenuResultFunctions.add(rf);
}

TextDocument& TextEditor::getTextDocument()
{ return document; }

void TextEditor::addKeyPressFunction(const KeyPressFunction& kf)
{
	keyPressFunctions.add(kf);
}

void TextEditor::setEnableBreakpoint(bool shouldBeEnabled)
{
	gutter.setBreakpointsEnabled(shouldBeEnabled);
	updateViewTransform();
}

void TextEditor::setCodeTokeniser(juce::CodeTokeniser* ownedTokeniser)
{
	tokeniser = ownedTokeniser;
	colourScheme = tokeniser->getDefaultColourScheme();
}

void TextEditor::setEnableAutocomplete(bool shouldBeEnabled)
{
	autocompleteEnabled = shouldBeEnabled;
	currentAutoComplete = nullptr;
}

void TextEditor::setDiffLines(const std::map<int, LineDiff::ChangeType>& diffLineIndexes)
{
	lineHighlightMode = LineHighlightMode::DiffLines;

	DiffLine::List newList;

	int lastLine = -2;
	auto lastType = LineDiff::ChangeType::Unchanged;

	for (const auto& a : diffLineIndexes)
	{
		if (a.first == lastLine + 1 && !newList.isEmpty() && lastType == a.second)
			newList.getLast()->length++;
		else
		{
			auto t = a.second;
			auto np = new DiffLine(CodeDocument::Position(getDocument(), a.first - 1, 0), t, 1);
			np->pos.setPositionMaintained(true);
			newList.add(np);
			lastLine = a.first;
			lastType = t;
		}
	}

	newList.swapWith(difflines);

	repaint();
}

LanguageManager* TextEditor::getLanguageManager()
{ return languageManager; }

ScrollBar& TextEditor::getVerticalScrollBar()
{ return scrollBar; }

void TextEditor::rebuildDiagnosticLines()
{
	if (languageManager == nullptr)
		return;

	auto lines = createDiagnosticLines();

	if (auto p = dynamic_cast<FullEditor*>(getParentComponent()))
		p->codeMap.setDiagnostics(lines);

	repaint();
}

TextEditor::InplaceDebugValueComponent::InplaceDebugValueComponent(TextEditor& parent_,
	const LanguageManager::InplaceDebugValue::Ptr ipv):
	value(ipv),
	parent(parent_)
{
	setRepaintsOnMouseActivity(true);

	if(ipv->info != nullptr)
	{
		setMouseCursor(MouseCursor::PointingHandCursor);
		p = createPath(ipv->info->getIconPath());
	}

	updatePosition();
}

void TextEditor::InplaceDebugValueComponent::updatePosition()
{
	auto& document = parent.document;

	auto line = value->location.getLineNumber();
	auto col = value->location.getIndexInLine();

	auto b = document.getBoundsOnRow(line, {col, col+1}, GlyphArrangementArray::ReturnBeyondLastCharacter).getRectangle(0);
            
	b = b.translated(document.getCharacterRectangle().getWidth() * 1.0f, 0.0f);
	vf = document.getFont().withHeight(document.getFontHeight() * parent.viewScaleFactor * 0.7f);
	auto w = b.getWidth() * value->value.length() + 20.0f;

	if(!p.isEmpty())
		w += b.getHeight();

	auto area = b.transformed(parent.transform);
	area = area.withWidth(w);

	setBounds(area.toNearestInt());

	if(!p.isEmpty())
	{
		auto x = getLocalBounds().removeFromRight(getHeight()).reduced(3).toFloat();
		scalePath(p, x);
	}
}

void TextEditor::InplaceDebugValueComponent::paint(Graphics& g)
{
	auto codeLens = value->type == LanguageManager::InplaceDebugValue::Type::CodeLens;

	g.setFont(vf);

	

	auto area = getLocalBounds().toFloat();
	auto r = area;
	r = r.removeFromLeft(vf.getStringWidthFloat(value->value) + 20.0f);

	if(codeLens)
	{
		if (isMouseOver(true))
			g.setColour(Colour(SIGNAL_COLOUR));
		else
			g.setColour(Colours::white.withAlpha(0.3f));

		Path p;
		p.loadPathFromData(EditorIcons::redoIcon, EditorIcons::redoIcon_Size);
		PathFactory::scalePath(p, area.removeFromLeft(20.0f).reduced(4.0f));
		g.drawText(value->value, area, Justification::left);
		g.fillPath(p);
	}
	else
	{
		float alpha = 0.05f;

		if (value->info != nullptr && isMouseOver(true))
			alpha += 0.05f;

		g.setColour(Colours::white.withAlpha(alpha));
		g.fillRoundedRectangle(r, r.getHeight() / 2.0f);

		g.setColour(Colour(SIGNAL_COLOUR).withAlpha(0.5f));
		g.drawText(value->value, area.reduced(10.0f, 0.0f), Justification::left);

		if (!p.isEmpty())
		{
			g.setColour(Colours::white.withAlpha(alpha * 6.0f));
			g.fillPath(p);
		}
	}

	

	

	
		
}

void TextEditor::rebuildInplaceDebugValues()
{
	heatmap.clear();
	inplaceDebugValueManager.inplaceDebugValueComponents.clear();

	LanguageManager::InplaceDebugValue::List inplaceDebugValues;
	
	inplaceDebugValueManager.addInplaceDebugValues(inplaceDebugValues);

	if(languageManager != nullptr)
		languageManager->getInplaceDebugValues(inplaceDebugValues);

	for (auto ip : inplaceDebugValues)
	{
		inplaceDebugValueManager.inplaceDebugValueComponents.add(new InplaceDebugValueComponent(*this, ip));
		addAndMakeVisible(inplaceDebugValueManager.inplaceDebugValueComponents.getLast());
	}

	repaint();
}

std::map<UriError::ErrorType, RectangleList<float>> TextEditor::createLineHighlights() const
{
	std::map<UriError::ErrorType, RectangleList<float>> rv;

	auto getLineBounds = [this](int row, int numRows=1, bool removed=false)
	{
		auto x = document.getBoundsOnRow(row, { 0, 1 }, GlyphArrangementArray::OutOfBoundsMode::ReturnLastCharacter).getRectangle(0);
		x = x.withHeight(document.getRowHeight() * numRows).reduced(0.0f, 2.0f);
		x = x.transformedBy(transform).withWidth(getWidth());
		x = x.withX(0.0f);
		x = x.expanded(0.0f, 2.0);

		if (removed)
			x = x.removeFromTop(5.0).translated(0.0f, -2.5f);

		return x;
	};

	std::map<LineDiff::ChangeType, UriError::ErrorType> diffMap;
	diffMap[LineDiff::ChangeType::Removed] = UriError::ErrorType::Error;
	diffMap[LineDiff::ChangeType::Added] = UriError::ErrorType::OK;
	diffMap[LineDiff::ChangeType::Modified] = UriError::ErrorType::Warning;

	switch (lineHighlightMode)
	{
	case LineHighlightMode::DiffLines:
	{
		for (auto df : difflines)
		{
			auto r = getLineBounds(df->pos.getLineNumber(), df->length, df->type == LineDiff::ChangeType::Removed);
			auto er = diffMap[df->type];
			rv[er].addWithoutMerging(r);
		}

		break;
	}
	case LineHighlightMode::Errors:
	{
		for (auto e : this->errors)
		{
			auto r = getLineBounds(e->start.getLineNumber(), 1);
			rv[e->originalError.errorType].addWithoutMerging(r);
		}

		break;
	}
	}

	return rv;
}

DiagnosticLines TextEditor::createDiagnosticLines() const
{
	DiagnosticLines dl;

	auto addDiffLine = [&](DiffLine* df)
	{
		Array<int>* listToUse;

		switch (df->type)
		{
		case LineDiff::ChangeType::Added:
			listToUse = &dl.hintLines;
			break;
		case LineDiff::ChangeType::Modified:
			listToUse = &dl.warningLines;
			break;
		case LineDiff::ChangeType::Removed:
			listToUse = &dl.errorLines;
			break;
		default:
			jassertfalse;
			listToUse = &dl.errorLines;
		}

		for (int i = 0; i < df->length; i++)
			listToUse->addIfNotAlreadyThere(df->pos.getLineNumber() + i);
	};

	switch (lineHighlightMode)
	{
	case LineHighlightMode::DiffLines:
	{
		for (auto df : difflines)
			addDiffLine(df);

		break;
	}
	case LineHighlightMode::Errors:
	{
		dl.errorLines.ensureStorageAllocated(errors.size());
		dl.warningLines.ensureStorageAllocated(errors.size());
		dl.hintLines.ensureStorageAllocated(errors.size());

		for (auto e : errors)
		{
			switch (e->originalError.errorType)
			{
			case UriError::ErrorType::Error:
				dl.errorLines.addIfNotAlreadyThere(e->start.getLineNumber());
				break;
			case UriError::ErrorType::Warning:
				dl.warningLines.addIfNotAlreadyThere(e->start.getLineNumber());
				break;
			case UriError::ErrorType::Hint:
				dl.hintLines.addIfNotAlreadyThere(e->start.getLineNumber());
				break;
			}
		}

		break;
	}
	}

	return dl;
}

TextEditor::AutocompleteTimer::AutocompleteTimer(TextEditor& p):
	parent(p)
{}

void TextEditor::AutocompleteTimer::startAutocomplete()
{
	auto updateSpeed = parent.currentAutoComplete != nullptr ? 30 : 400;

	if(parent.showAutocompleteAfterDelay || parent.currentAutoComplete != nullptr)
		startTimer(updateSpeed);
}

void TextEditor::AutocompleteTimer::abortAutocomplete()
{
	stopTimer();
}

void TextEditor::AutocompleteTimer::timerCallback()
{
	parent.updateAutocomplete();
	stopTimer();
}

void TextEditor::setLineBreakEnabled(bool shouldBeEnabled)
{
	if (linebreakEnabled != shouldBeEnabled)
	{
		linebreakEnabled = !linebreakEnabled;

		if (linebreakEnabled)
			xPos = 0.0f;

		resized();
		refreshLineWidth();
	}
}

bool TextEditor::expand(TextDocument::Target target)
{
	document.navigateSelections(target, TextDocument::Direction::backwardCol, Selection::Part::tail);
	document.navigateSelections(target, TextDocument::Direction::forwardCol, Selection::Part::head);
	updateSelections();
	return true;
}

bool TextEditor::expandBack(TextDocument::Target target, TextDocument::Direction direction)
{
	document.navigateSelections(target, direction, Selection::Part::head);
	translateToEnsureCaretIsVisible();
	updateSelections();
	return true;
}

bool TextEditor::nav(ModifierKeys mods, TextDocument::Target target, TextDocument::Direction direction)
{
	lastInsertWasDouble = false;



	bool isLineSwap = mods.isCommandDown() && mods.isShiftDown() && (direction == TextDocument::Direction::backwardRow ||
		direction == TextDocument::Direction::forwardRow);

	auto currentSelection = document.getSelection(0).oriented();

	auto up = direction == TextDocument::Direction::backwardRow;

	Range<int> currentLineRange(currentSelection.head.x, currentSelection.tail.x);

	isLineSwap &= (currentLineRange.getStart() > 0 || !up);
	isLineSwap &= (currentLineRange.getEnd() < (document.getNumRows()-1) || up);

	if (mods.isCommandDown() && mods.isShiftDown() && target == TextDocument::Target::word)
		return true;



	if (isLineSwap && document.getNumSelections() == 1)
	{
		auto prevSelection = document.getSelection(0).oriented();
		document.setSelection(0, prevSelection, true);

		if(prevSelection.head.y != 0)
			document.navigateSelections(TextDocument::Target::line, TextDocument::Direction::backwardCol, Selection::Part::head);

		document.navigateSelections(TextDocument::Target::line, TextDocument::Direction::forwardCol, Selection::Part::tail);
		document.navigateSelections(TextDocument::Target::character, TextDocument::Direction::forwardCol, Selection::Part::tail);

		auto content = document.getSelectionContent(document.getSelection(0));

		insert("");

		auto s = document.getSelection(0).oriented();

		auto delta = up ? -1 : 1;

		s.head.x += delta;
		s.tail.x += delta;

		document.setSelection(0, s, true);
		insert(content);

		prevSelection.head.x += delta;
		prevSelection.tail.x += delta;

		document.setSelection(0, prevSelection, true);

		abortAutocomplete();
            
		return true;
	}

	if (mods.isShiftDown())
		document.navigateSelections(target, direction, Selection::Part::head);
	else
		document.navigateSelections(target, direction, Selection::Part::both);

	translateToEnsureCaretIsVisible();
	updateSelections();
	return true;
}

TextEditor::AutofixComponent::AutofixComponent(mcl::TextEditor& editor_, const Error& error): editor(editor_)
{

	icon.loadPathFromData(EditorIcons::autofixIcon, SIZE_OF_PATH(EditorIcons::autofixIcon));
	errorMessage = error.originalError.errorMessage;

	Selection el(error.start.getLineNumber(), 0, error.start.getLineNumber()+1, 0);

	errorLine = editor.getTextDocument().getSelectionContent(el).trim();

	// Position the component based on the error's area
	updatePosition();

	// Listen to CodeDocument for text changes
	codeDoc = &editor.getDocument();
	codeDoc->addListener(this);

	setRepaintsOnMouseActivity(true);
}

void TextEditor::AutofixComponent::paint(juce::Graphics& g)
{
	juce::Colour baseColour(Colour(HISE_ERROR_COLOUR));
	juce::Colour hoverColour(baseColour.brighter(0.1f));
	juce::Colour clickedColour(hoverColour.darker(0.1f));

	if (isMouseButtonDown()) {
		g.setGradientFill(juce::ColourGradient(clickedColour, 0.0f, 0.0f,
		                                       baseColour, 0.0f, getHeight(), false));
	} else if (isMouseOverOrDragging()) {
		g.setGradientFill(juce::ColourGradient(hoverColour, 0.0f, 0.0f,
		                                       baseColour, 0.0f, getHeight(), false));
	} else {
		g.setGradientFill(juce::ColourGradient(baseColour, 0.0f, 0.0f,
		                                       baseColour.darker(0.1f), 0.0f, getHeight(), false));
	}

	g.fillRoundedRectangle(getLocalBounds().toFloat(), (float)getHeight() * 0.5f);

	g.setColour(Colours::white.withAlpha(0.1f));
	g.drawRoundedRectangle(getLocalBounds().toFloat().reduced(1.0f), (float)getHeight() * 0.5f - 2.0f, 1.0f);

	g.setColour(Colours::white.withAlpha(0.8f));
	g.fillPath(icon);
	g.setFont(GLOBAL_BOLD_FONT().withHeight((float)getHeight() * 0.55f));
	auto b = getLocalBounds().toFloat();
	b.removeFromLeft(b.getHeight());
	g.drawText("Fix", b, Justification::centred);
}

void TextEditor::AutofixComponent::resized()
{
	PathFactory::scalePath(icon, getLocalBounds().toFloat().removeFromLeft(getHeight()).reduced(getHeight() / 6.0f));
}

void TextEditor::AutofixComponent::mouseEnter(const MouseEvent& e)
{
	setTooltip(fixMessage);
}

void TextEditor::AutofixComponent::mouseDown(const MouseEvent& e)
{
	if(!calculateFix())
		return;

	if(correctLine.isNotEmpty())
	{
		auto pc = getParentComponent();

		editor.getTextDocument().setSelection(0, sel, false);
		editor.insert(correctLine);
		
		KeyPress compileKey(KeyPress::F5Key);

		while(pc != nullptr)
		{
			if(pc->keyPressed(compileKey))
			{
				break;
			}

			pc = pc->getParentComponent();
		}

	}
}

bool TextEditor::AutofixComponent::calculateFix()
{
	return false;

#if 0
	auto errorMessage = editor.currentError->errorMessage;

	if(errorMessage.contains("when expecting ';'"))
	{
		sel = editor.currentError->getSelection();
		editor.getTextDocument().navigate(sel.head, TextDocument::Target::nonwhitespace, TextDocument::Direction::backwardCol);
		sel.tail = sel.head;
		correctLine = ";\n";
		return true;
	}

	auto tokens = editor.tokenCollection->getTokens();

	SimpleDocumentTokenProvider doc(editor.getDocument());
	doc.addTokens (tokens);
	
	sel = editor.currentError->getSelection();
	errorLine = editor.getTextDocument().getSelectionContent(sel);

	auto currentNamespace = getCurrentNamespaceId();

	StringArray existingTokens;

	for(auto t: tokens)
	{
		auto tk = t->tokenContent.upToFirstOccurrenceOf("(", false, false);

		if(currentNamespace.isNotEmpty() && tk.startsWith(currentNamespace))
			tk = tk.fromFirstOccurrenceOf(currentNamespace + ".", false, false);

        if(!errorLine.endsWith(tk))
            existingTokens.addIfNotAlreadyThere(tk);
	}

	correctLine = FuzzySearcher::suggestCorrection(errorLine, existingTokens, 0.3);

	

	

	if(correctLine.isNotEmpty())
	{
		fixMessage = "Replace `" + errorLine + "` with `" + correctLine + "`";

		auto m = correctLine.compare(errorLine);

		return m != 0;
	}

	return false;
#endif
}

TextEditor::Error::Error(TextDocument& doc_, const UriError& location):
	document(doc_),
	originalError(location)
{
	Point<int> s(location.line - 1, location.col-1);
	auto e = s;

	if (location.highlightLength > 0)
		e.y += location.highlightLength;
	else
	{
		document.navigate(s, TextDocument::Target::cppToken, TextDocument::Direction::backwardCol);
		document.navigate(e, TextDocument::Target::cppToken, TextDocument::Direction::forwardCol);

		if (s == e)
			e.y += 1;
	}

	start = CodeDocument::Position(document.getCodeDocument(), s.x, s.y);
	end = CodeDocument::Position(document.getCodeDocument(), e.x, e.y);
	start.setPositionMaintained(true);
	end.setPositionMaintained(true);

	rebuild();
}


Selection TextEditor::Error::getSelection() const
{
	return Selection(start.getLineNumber(), start.getIndexInLine(), end.getLineNumber(), end.getIndexInLine());
}

void TextEditor::Error::paintLine(Line<float> l, Graphics& g, const AffineTransform& transform, Colour c)
{
	l.applyTransform(transform);
	Path p;
	p.startNewSubPath(l.getStart());

	auto startX = jmin(l.getStartX(), l.getEndX());
	auto endX = jmax(l.getStartX(), l.getEndX());
	auto y = l.getStartY() - 2.0f;

	float delta = 2.0f;
	float deltaY = delta * 0.5f;

	for (float s = startX + delta; s < endX; s += delta)
	{
		deltaY *= -1.0f;
		p.lineTo(s, y + deltaY);
	}

	p.lineTo(l.getEnd());

	g.setColour(c);
	g.strokePath(p, PathStrokeType(1.0f));
}

void TextEditor::Error::paintLines(Graphics& g, const AffineTransform& transform, Colour c)
{
	for (auto l : errorLines)
	{
		paintLine(l, g, transform, c);
				
	}
}

TooltipWithArea::Data TextEditor::Error::getTooltip(const AffineTransform& transform, Point<float> position)
{
	auto a = area.transformed(transform);

	TooltipWithArea::Data d;

	if (a.contains(position))
	{
		d.text = originalError.errorMessage;
		d.relativePosition = a.getBottomLeft().translated(0.0f, 5.0f);
		d.id = String(d.relativePosition.toString().hash());
		d.clickAction = {};
	}

	return d;
}

void TextEditor::Error::rebuild()
{
	Selection errorWord(start.getLineNumber(), start.getIndexInLine(), end.getLineNumber(), end.getIndexInLine());
	errorLines = document.getUnderlines(errorWord, mcl::TextDocument::Metric::baseline);
	area = document.getSelectionRegion(errorWord).getRectangle(0);
}

int TextEditor::getNumDisplayedRows() const
{
	return roundToInt((float)getHeight() / viewScaleFactor / document.getRowHeight());
}



bool TextEditor::shouldSkipInactiveUpdate() const
{
	auto docHasMultipleEditors = document.getCodeDocument().getNumListeners() > 10;

	if (!docHasMultipleEditors)
		return false;

	auto isBig = document.getNumRows() > 2000;

	if (!isBig)
		return false;
	
	if (!isShowing())
		return true;

	return false;
}

void TextEditor::focusLost(FocusChangeType t)
{
	if (onFocusChange)
		onFocusChange(false, t);

	auto newFocus = Component::getCurrentlyFocusedComponent();


	// Do not close the autocomplete when the user clicks on the help popup
	if (newFocus != nullptr && newFocus->findParentComponentOfClass<SimpleMarkdownDisplay>() != nullptr)
		return;

	closeAutocomplete(true, {}, {});

	caret.stopTimer();
	caret.repaint();
}

void TextEditor::scrollBarMoved(ScrollBar* scrollBarThatHasMoved, double newRangeStart)
{
	if (scrollBarRecursion)
		return;

	auto b = document.getBounds();
	
	auto pos = newRangeStart;

	if (scrollBarThatHasMoved == &scrollBar)
		translation.y = jlimit<float>(-b.getHeight() * viewScaleFactor, 0.0f, -pos * viewScaleFactor);
	else
	{
		translation.x = -pos * viewScaleFactor;

		if (translation.x == 0)
			translation.x = gutter.getGutterWidth();

		xPos = translation.x;
	}

	updateViewTransform();
}

hise::MarkdownLink TextEditor::getLink() const
{
	if (currentAutoComplete != nullptr)
	{
		if (auto it = currentAutoComplete->items[currentAutoComplete->viewIndex])
		{
			return it->token->getLink();
		}
	}
	else
	{

	}

	return MarkdownLink();
}

void TextEditor::updateAutocomplete(bool forceShow /*= false*/)
{
	if (!autocompleteEnabled)
		return;

	if (document.getSelections().size() != 1)
	{
		closeAutocomplete(true, {}, {});
		return;
	}

	const auto o = document.getSelections().getFirst().oriented().tail;

	if (o.isOrigin())
	{
		return;
	}

	AutocompleteTokenData data;
	
	// Reuse the editor's TextDocument; REST uses the same extraction with a temporary one.
	data = document.createAutocompleteData(o, getLanguageManager());

	if (data.isCommentLine)
	{
		closeAutocomplete(true, {}, {});
		return;
	}

	autocompleteSelection = data.autocompleteSelection;
	auto hasDotAndNotFloat = !CharacterFunctions::isDigit(data.tokenBefore[0]) && data.tokenBefore.endsWith(".");
	auto hasScopeOperator = data.tokenBefore.endsWith("::");
	auto parent = TopLevelWindowWithOptionalOpenGL::findRoot(this); 

	if(parent == nullptr)
		parent = dynamic_cast<Component*>(findParentComponentOfClass<TopLevelWindowWithKeyMappings>());

	if (parent == nullptr)
		parent = this;

	if(tokenCollection != nullptr)
		tokenCollection->updateIfSync();

	const bool trigger = forceShow || data.triggerCompletion || hasDotAndNotFloat || hasScopeOperator;
	const bool opening = currentAutoComplete == nullptr;
	const bool snex = languageManager != nullptr && languageManager->getLanguageId() == LanguageIds::SNEX;
	TokenCollection::QueryResult result;
	bool queried = false;
	auto query = [&]()
	{
		auto loc = languageManager->createUriLocation(CodeDocument::Position(getDocument(), data.charIndex));
		result = tokenCollection->query(loc, data.tokenBefore);
		queried = true;
	};

	bool show = trigger;
	if (tokenCollection != nullptr && languageManager != nullptr && hasKeyboardFocus(true) &&
		(trigger || data.input.isNotEmpty()) && ((snex && opening) || data.triggerCompletion ||
		                                        (!opening && currentAutoComplete->exclusive)))
	{
		if (snex && (opening || data.triggerCompletion) && diagnosticsTimer.isTimerRunning())
			diagnosticsTimer.flushForCompletion();
		query();
		if (result.exclusive)
			show = !result.tokens.isEmpty();
		else if (!show)
			for (auto token : result.tokens)
				if (!token->inspectionOnly && token->matches(data.input, data.tokenBefore, data.lineNumber))
				{
					show = true;
					break;
				}
	}
	else if (!show && data.input.isNotEmpty() && tokenCollection != nullptr)
		show = tokenCollection->hasEntries(data.input, data.tokenBefore, data.lineNumber);

	if (show)
	{
		if (!hasKeyboardFocus(true))
		{
			currentAutoComplete = nullptr;
			return;
		}

		if (currentAutoComplete != nullptr)
			currentAutoComplete->setInput(data, queried ? &result : nullptr);
		else if (tokenCollection != nullptr && languageManager != nullptr)
		{
			if (!queried) query();
			if (result.exclusive && result.tokens.isEmpty()) return;
			parent->addAndMakeVisible(currentAutoComplete = new Autocomplete(data, result, this));
			addKeyListener(currentAutoComplete);
		}

        if(currentAutoComplete == nullptr)
            return;
        
		auto sToUse = data.input.isEmpty() ? o.translated(0, 1) : data.autocompletePosition;

		auto cBounds = document.getBoundsOnRow(sToUse.x, { sToUse.y, sToUse.y + 1 }, GlyphArrangementArray::ReturnLastCharacter).getRectangle(0);
		auto topLeft = cBounds.getBottomLeft();

		auto ltl = topLeft.roundToInt().transformedBy(transform);

		if(parent != this)
			ltl = getTopLevelComponent()->getLocalPoint(this, ltl);
		
		currentAutoComplete->setTopLeftPosition(ltl);

		if (currentAutoComplete->getBoundsInParent().getBottom() > parent->getHeight())
		{
			ltl = ltl.translated(0, -currentAutoComplete->getHeight() - cBounds.getHeight() * viewScaleFactor);
			currentAutoComplete->setTopLeftPosition(ltl);
		}
	}
	else
		closeAutocomplete(false, {}, {});
}

void TextEditor::codeDocumentTextInserted(const String& newText, int insertIndex)
{
	if (shouldSkipInactiveUpdate())
		return;

	CodeDocument::Position start(document.getCodeDocument(), insertIndex);
	auto end = start.movedBy(newText.length());
	Range<int> r(start.getLineNumber(), end.getLineNumber() + 1);
	updateAfterTextChange(r);
}

void TextEditor::codeDocumentTextDeleted(int startIndex, int endIndex)
{
	if (shouldSkipInactiveUpdate())
		return;

	CodeDocument::Position start(document.getCodeDocument(), startIndex);
	CodeDocument::Position end(document.getCodeDocument(), endIndex);
	
	Range<int> r(start.getLineNumber(), end.getLineNumber() + 1);

	updateAfterTextChange(r);
}



void TextEditor::setScaleFactor(float newFactor)
{
	auto currentLine = document.getSelection(0).head;

	Range<int> r(getFirstLineOnScreen(), getFirstLineOnScreen() + getNumDisplayedRows());

	if (!r.contains(currentLine.x))
		currentLine.x = r.getStart();

	auto pos = document.getPosition(currentLine, TextDocument::Metric::baseline);

	auto posOnScreen = pos.transformedBy(transform);

	viewScaleFactor = newFactor;

	refreshLineWidth();

	updateViewTransform();

    Point<float> newPos;
    
    if(!linebreakEnabled)
        newPos = pos.transformedBy(transform);
    else
    {
        newPos = document.getPosition(currentLine, TextDocument::Metric::baseline);
        newPos = newPos.transformedBy(transform);
    }
    
    auto dy = newPos.y - posOnScreen.y;
    translateView(0.0f, -dy);
}

void TextEditor::insertCodeSnippet(const String& textToInsert, Array<Range<int>> selectRanges)
{
    auto textWithoutScope = textToInsert;
    Array<Range<int>> rangesWithScope = selectRanges;
    
    auto lr = document.getFoldableLineRangeHolder();
    if(auto n = lr.getRangeContainingLine(autocompleteSelection.head.x))
    {
        auto scopeId = n->getBookmark().name.replace("namespace ", "").upToFirstOccurrenceOf("(", false, false) + ".";
        
        if(textToInsert.startsWith(scopeId))
        {
            textWithoutScope = textToInsert.fromFirstOccurrenceOf(scopeId, false, false);
            
            auto lengthToSubtract = scopeId.length();
            
            rangesWithScope.clear();
            
            for(auto& sr: selectRanges)
                rangesWithScope.add(sr - (int)lengthToSubtract);
        }
    }
    
    if(textWithoutScope.contains("\n"))
    {
        // Intend
        auto start = autocompleteSelection.head;
        auto end = autocompleteSelection.head;
        document.navigate(start, TextDocument::Target::line, TextDocument::Direction::backwardCol);
        document.navigate(end, TextDocument::Target::firstnonwhitespace, TextDocument::Direction::backwardCol);

        Selection emptyBeforeText(end, start);

        auto ws = document.getSelectionContent(emptyBeforeText);
        
        if(ws.isNotEmpty())
        {
            rangesWithScope.clear();
            textWithoutScope = textWithoutScope.replace("\n", "\n" + ws);
        }
    }
    
	ScopedValueSetter<bool> svs(skipTextUpdate, true);
	document.setSelections({ autocompleteSelection }, false);

	insert(textWithoutScope);

	auto s = document.getSelection(0).oriented();
	CodeDocument::Position insertStart(document.getCodeDocument(), s.tail.x, s.tail.y);

	refreshLineWidth();

	document.rebuildRowPositions();

	updateViewTransform();
	translateView(0.0f, 0.0f);

	auto l = textWithoutScope.length();

	if (currentParameterSelection.size() == 0)
		setParameterSelectionInternal(currentParameterSelection, nullptr, true);

	if (currentParameter == nullptr)
	{
		clearParameters(true);

		if (!rangesWithScope.isEmpty())
		{
			Action::List newList;

			for (auto sr : rangesWithScope)
			{
				auto copy = insertStart;

				auto ps = new Autocomplete::ParameterSelection(document,
					insertStart.getPosition() - l + sr.getStart(),
					insertStart.getPosition() - l + sr.getEnd());

				newList.add(ps);
			}

			if (!newList.isEmpty())
				setParameterSelectionInternal(newList, newList.getFirst(), true);
		}

		postParameterPos = insertStart;
		postParameterPos.setPositionMaintained(true);
	}
	
	if (currentParameter != nullptr)
	{
		document.setSelections({ currentParameter->getSelection() }, false);
	}
}

GutterComponent& TextEditor::getGutterComponent() { return gutter; }

void TextEditor::closeAutocomplete(bool async, const String& textToInsert, Array<Range<int>> selectRanges)
{
	if (!autocompleteEnabled)
		return;

	if (currentAutoComplete != nullptr)
	{
		auto f = [this, textToInsert, selectRanges]()
		{
			removeKeyListener(currentAutoComplete);

			Desktop::getInstance().getAnimator().fadeOut(currentAutoComplete, 300);

			Component* parent = TopLevelWindowWithOptionalOpenGL::findRoot(this);
			
			if (parent == nullptr)
				parent = this;

			parent->removeChildComponent(currentAutoComplete);

			currentAutoComplete = nullptr;

			if (textToInsert.isNotEmpty())
			{
                insertCodeSnippet(textToInsert, selectRanges);
			}

			autocompleteSelection = {};
		};

		if (async)
			MessageManager::callAsync(f);
		else
			f();
	}

	repaint();
}

void TextEditor::grabKeyboardFocusAndActivateTokenBuilding()
{
	if (shouldSkipInactiveUpdate())
		updateAfterTextChange();

	grabKeyboardFocus();
}

bool TextEditor::cut()
{
	auto s = document.getSelections().getFirst();

	bool move = false;

	if (s.isSingular())
	{
		document.navigate(s.head, TextDocument::Target::line, TextDocument::Direction::backwardCol);
		document.navigate(s.head, TextDocument::Target::character, TextDocument::Direction::backwardCol);
		document.navigate(s.tail, TextDocument::Target::line, TextDocument::Direction::forwardCol);
		document.setSelection(0, s, false);
		move = true;
	}

	auto content = document.getSelectionContent(s);

	if(content.containsNonWhitespaceChars())
		SystemClipboard::copyTextToClipboard(content);

	insert("");

	if (move)
	{
		nav({}, TextDocument::Target::character, TextDocument::Direction::forwardRow);
		nav({}, TextDocument::Target::firstnonwhitespace, TextDocument::Direction::backwardCol);
	}

	return true;
}

bool TextEditor::copy()
{
    if(document.getNumSelections() != 1)
    {
        multiSelection.clear();
        
        for(int i = 0; i < document.getNumSelections(); i++)
        {
            multiSelection.add(document.getSelectionContent(document.getSelection(i)));
        }
    }
    
	auto s = document.getSelections().getFirst();
	
	if (s.isSingular())
	{
		// expand to whole line
		document.navigate(s.head, TextDocument::Target::line, TextDocument::Direction::backwardCol);
		document.navigate(s.head, TextDocument::Target::character, TextDocument::Direction::backwardCol);
		document.navigate(s.tail, TextDocument::Target::line, TextDocument::Direction::forwardCol);
	}

	auto content = document.getSelectionContent(s);

	SystemClipboard::copyTextToClipboard(content);
	return true;
}

bool TextEditor::paste()
{
    if(document.getNumSelections() == multiSelection.size())
    {
        for(int i = 0; i < multiSelection.size(); i++)
        {
            Transaction t;
            t.content = multiSelection[i];
            t.selection = document.getSelection (i);
            
            auto callback = [this] (const Transaction& r)
            {
                translateToEnsureCaretIsVisible();
                updateSelections();
            };

            ScopedPointer<UndoableAction> op = t.on(document, callback);
            op->perform();
        }
        
        repaint();
        return true;
    }
    
	auto insertText = SystemClipboard::getTextFromClipboard();
	auto sel = document.getSelection(0);
	Point<int> p = sel.head;
	auto lineStart = p;
	document.navigate(lineStart, TextDocument::Target::firstnonwhitespace, TextDocument::Direction::backwardCol);

	auto prevws = document.getSelectionContent({ lineStart, p });

	if (!prevws.containsNonWhitespaceChars() && sel.isSingular())
	{
		auto sa = StringArray::fromLines(insertText);

		auto getWhitespaceAtBeginning = [](const String& s)
		{
			for (int numWhitespace = 0; numWhitespace < s.length(); numWhitespace++)
			{
				auto c = s[numWhitespace];

				if (!(c == ' ' || c == '\t'))
					return s.substring(0, numWhitespace);
			}

			return s;
		};

		auto whitespaceToRemove = getWhitespaceAtBeginning(sa[0]);

		bool first = true;

		for (auto& l : sa)
		{
            auto trimmed = (whitespaceToRemove.isEmpty() || !l.startsWith(whitespaceToRemove)) ? l : l.fromFirstOccurrenceOf(whitespaceToRemove, false, false);

			if (first)
			{
				l = l.trimCharactersAtStart(" \t");
				first = false;
			}
			else
				l = prevws + trimmed;
		}

		insertText = sa.joinIntoString("\n");
	}

	auto ok = insert(insertText);
    abortAutocomplete();
    return ok;
}

void TextEditor::displayedLineRangeChanged(Range<int> newRange)
{
	if (!scrollRecursion)
	{
		scrollToLine(newRange.getStart() + newRange.getLength() / 2, true);
	}
}

void TextEditor::setEnableSyntaxHighlighting(bool shouldBeEnabled)
{
	if (enableSyntaxHighlighting != shouldBeEnabled)
	{
		enableSyntaxHighlighting = shouldBeEnabled;
		repaint();
	}
}

void TextEditor::setLanguageManager(LanguageManager* ownedLanguageManager)
{
	languageManager = ownedLanguageManager;

	if (languageManager != nullptr)
	{
		if(auto bl = ownedLanguageManager->createUriLocation({}))
			document.setBaseLocation(bl);

		ownedLanguageManager->setupEditor(this);
		setCodeTokeniser(languageManager->createCodeTokeniser());
        updateLineRanges();
	}
}

void TextEditor::selectionChanged()
{
	highlight.updateSelections();
	caret.updateSelections();
	gutter.updateSelections();

	auto s = document.getSelections().getFirst();

	auto& doc = document.getCodeDocument();
	CodeDocument::Position pos(doc, s.head.x, s.head.y);
	pos.moveBy(-1);
	auto r = pos.getCharacter();

	highlight.setVisible(currentParameter == nullptr);

	if (ActionHelpers::isRightClosure(r))
	{
		int numToSkip = 0;

		while (pos.getPosition() > 0)
		{
			pos.moveBy(-1);

			auto l = pos.getCharacter();

			if (l == r)
			{
				numToSkip++;
			}

			if (ActionHelpers::isMatchingClosure(l, r))
			{
				numToSkip--;

				if (numToSkip < 0)
				{
					currentClosure[0] = { pos.getLineNumber(), pos.getIndexInLine() + 1, pos.getLineNumber(), pos.getIndexInLine() + 1 };
					currentClosure[1] = s;
                    translateToEnsureCaretIsVisible();
					showClosures = true;
					return;
				}
			}
		}

		currentClosure[0] = {};
		currentClosure[1] = s;
		showClosures = true;
        translateToEnsureCaretIsVisible();
		return;
	}

	currentClosure[0] = {};
	currentClosure[1] = {};
	showClosures = false;

	translateToEnsureCaretIsVisible();

	
}

void mcl::TextEditor::translateView (float dx, float dy)
{
    auto H = viewScaleFactor * document.getBounds().getHeight();

	gutter.setViewTransform(AffineTransform::scale(viewScaleFactor));

	translation.x = gutter.getGutterWidth() + xPos;
    translation.y = jlimit (jmin (-0.f, -H + getHeight()), 0.0f, translation.y + dy);

    updateViewTransform();
}



void mcl::TextEditor::scaleView (float scaleFactorMultiplier, float verticalCenter)
{
	closeAutocomplete(true, {}, {});

	setScaleFactor(jlimit(0.5f, 4.0f, viewScaleFactor * scaleFactorMultiplier));

	
	
}

void TextEditor::AutofixComponent::updatePosition()
{
	if (auto e = editor.getFirstError())
	{
		auto& document = editor.getTextDocument();
		auto line = e->start.getLineNumber();
		auto col = 10000;
		auto b = document.getBoundsOnRow(line, { col, col + 1 }, GlyphArrangementArray::ReturnBeyondLastCharacter).getRectangle(0);
		b = b.translated(document.getCharacterRectangle().getWidth() * 1.0f, 0.0f);
		auto area = b.withWidth(50).transformed(editor.transform);
		setBounds(area.toNearestInt());
	}
}

String TextEditor::AutofixComponent::getCurrentNamespaceId() const
{
	auto currentRange = editor.getTextDocument().getFoldableLineRangeHolder().getRangeContainingLine(sel.head.x);

	while(currentRange != nullptr)
	{
		auto line = editor.getDocument().getLine(currentRange->getLineRange().getStart()).trim();

		if(line.startsWith("namespace"))
		{
			auto ptr = line.begin() + sizeof("namespace");
			auto end = line.end();

			while(ptr != end)
			{
				if(CharacterFunctions::isWhitespace(*ptr))
					ptr++;
				else
					break;
			}

			auto idStart = ptr;

			while(ptr != end)
			{
				if(CharacterFunctions::isLetterOrDigit(*ptr))
					ptr++;
				else
					break;
			}

			auto idEnd = ptr;
			auto id = String(idStart, idEnd).trim();

			return id;
		}

		currentRange = currentRange->parent;
	}

	return {};
}

void mcl::TextEditor::updateViewTransform()
{
	auto thisGutterWidth = gutter.getGutterWidth();

	// Ensure that there is no weird gap
	if (translation.x > 0.0)
		translation.x = thisGutterWidth;

	closeAutocomplete(true, {}, {});

	if(autofixButton != nullptr)
		autofixButton->updatePosition();

	transform = AffineTransform::scale(viewScaleFactor).translated(translation.x, translation.y);
	highlight.setViewTransform(transform);
	caret.setViewTransform(transform);
	gutter.setViewTransform(transform);
	linebreakDisplay.setViewTransform(transform);
	
	auto b = document.getBounds();

	{
		ScopedValueSetter<bool> svs(scrollBarRecursion, true);
		scrollBar.setRangeLimits({ b.getY(), b.getBottom() });
		auto visibleRange = getLocalBounds().toFloat().transformed(transform.inverted());
		scrollBar.setCurrentRange({ visibleRange.getY(), visibleRange.getBottom() }, sendNotificationSync);
	}

	if (!linebreakEnabled)
	{
		ScopedValueSetter<bool> svs(scrollBarRecursion, true);
		horizontalScrollBar.setRangeLimits({ b.getX(), b.getRight() });
		auto visibleRange = getLocalBounds().toFloat().transformed(transform.inverted());
		horizontalScrollBar.setCurrentRange({ visibleRange.getX(), visibleRange.getRight() }, sendNotificationSync);
	}

	auto rows = document.getRangeOfRowsIntersecting(getLocalBounds().toFloat().transformed(transform.inverted()));
	ScopedValueSetter<bool> svs(scrollRecursion, true);
	document.setDisplayedLineRange(rows);
    
    
    if(auto fe = dynamic_cast<FullEditor*>(getParentComponent()))
    {
        currentTitles.clearQuick();
        
        if(showStickyLines)
        {
            fe->foldMap.addLineNumbersForParentItems(currentTitles, rows.getStart()+1);
        }        
    }

	inplaceDebugValueManager.updatePosition();
    repaint();
}

void mcl::TextEditor::updateSelections()
{
    tokenSelection.clear();
}

void mcl::TextEditor::translateToEnsureCaretIsVisible()
{
	if (getLocalBounds().isEmpty())
		return;

    auto i = document.getSelections().getLast().head;
    auto t = Point<float> (0.f, document.getVerticalPosition (i.x, TextDocument::Metric::top))   .transformedBy (transform);
    auto b = Point<float> (0.f, document.getVerticalPosition (i.x, TextDocument::Metric::bottom)).transformedBy (transform);

	auto c = document.getBoundsOnRow(i.x, Range<int>(i.y, i.y + 1), GlyphArrangementArray::OutOfBoundsMode::ReturnBeyondLastCharacter).getRectangle(0);
	c = c.transformedBy(transform);
	
	auto gw = gutter.getGutterWidth();

	if (c.getRight() > getWidth())
	{
		xPos -= (float)(c.getRight() - getWidth());
		translateView(0.0f, 0.0f);
	}
	else if (gw > 0.0f && c.getX() < gw)
	{
		xPos -= (c.getX() - gw);
		translateView(0.0f, 0.0f);
	}
	
    auto visibleHeight = getHeight();
    
    if(currentSearchBox != nullptr)
        visibleHeight -= currentSearchBox->getHeight() * 2;
    
    if (t.y < 0.f)
        translateView (0.f, -(t.y - 40.0f));
    else if (b.y > visibleHeight)
        translateView (0.f, -(b.y + 40.0f) + visibleHeight);

	if (document.getFoldableLineRangeHolder().isFolded(i.x))
		document.getFoldableLineRangeHolder().unfold(i.x);
}


void mcl::TextEditor::resized()
{
	auto b = getLocalBounds();
	caret.setBounds(b);
	
    
    
	scrollBar.setBounds(b.removeFromRight(14));

	if(linebreakEnabled)
		linebreakDisplay.setBounds(b.removeFromRight(15));

	maxLinesToShow = b.getWidth() - TEXT_INDENT - 10;

	refreshLineWidth();
	
	

    highlight.setBounds (b);
	highlight.updateSelections();
    
    horizontalScrollBar.setVisible(!linebreakEnabled);
    
    auto b2 = getLocalBounds();
    b2.removeFromLeft(gutter.getGutterWidth());
    horizontalScrollBar.setBounds(b2.removeFromBottom(14));
    gutter.setBounds (b);
    
    if(currentSearchBox != nullptr)
    {
        currentSearchBox->setBounds(getLocalBounds().removeFromBottom(document.getRowHeight() * transform.getScaleFactor() * 1.2f + 5));
    }

	inplaceDebugValueManager.updatePosition();
}

void mcl::TextEditor::paint (Graphics& g)
{
	if (shouldSkipInactiveUpdate())
	{
		g.setFont(GLOBAL_BOLD_FONT());
		g.setColour(Colours::white.withAlpha(0.4f));
		g.drawText("Editor is inactive. Click to activate", getLocalBounds().toFloat(), Justification::centred);
		return;
	}

    String renderSchemeString;
	renderTextUsingGlyphArrangement(g);

	g.setColour(Colours::blue.withAlpha(0.8f));

	for (auto arg : currentParameterSelection)
	{
		arg->rebuildPosition(document, transform);
		arg->draw(g, currentParameter);
	}

	if (showClosures && document.getSelection(0).isSingular())
	{
		bool ok = !(currentClosure[0] == Selection());

		auto rect = [this](const Selection& s)
		{
			auto p = s.head;
			auto l = document.getBoundsOnRow(p.x, { p.y - 1, p.y }, GlyphArrangementArray::ReturnLastCharacter);
			auto r = l.getRectangle(0);
			return r.transformed(transform).expanded(1.0f);
		};

		if (ok)
		{
			g.setColour(findColour(CodeEditorComponent::defaultTextColourId).withAlpha(0.3f));
			g.drawRoundedRectangle(rect(currentClosure[0]), 2.0f, 1.0f);
			g.drawRoundedRectangle(rect(currentClosure[1]), 2.0f, 1.0f);
		}
		else
		{
			g.setColour(Colours::red.withAlpha(0.5f));
			g.drawRoundedRectangle(rect(currentClosure[1]), 2.0f, 1.0f);
		}
	}

    for(auto b: tokenSelection)
    {
        auto ra = document.getSelectionRegion(b);
        
        g.setColour(Colours::white.withAlpha(0.5f));
        
        auto ar = ra.getBounds();
        
        auto area = ar.withHeight(document.getRowHeight())
                      .reduced(0.0f, 0.8f)
                      .transformedBy(transform);
        
        g.drawRoundedRectangle(area, 3.0f, 1.0f);
        
    }
    
	for (auto e: errors)
		e->paintLines(g, transform, UriError::getColour(e->originalError.errorType));
	
	for(auto& h: heatmap)
	{
		auto row = h.first.getLineNumber();

		auto x = document.getBoundsOnRow(row, {0, 1}, GlyphArrangementArray::OutOfBoundsMode::ReturnLastCharacter).getRectangle(0);
		x = x.withHeight(document.getRowHeight()).reduced(0.0f, 1.0f);
		x = x.transformedBy(transform).withWidth(getWidth());

		auto alpha = std::pow((float)h.second, JUCE_LIVE_CONSTANT(2.0f));
		FloatSanitizers::sanitizeFloatNumber(alpha);
		alpha = jlimit(0.0f, 1.0f, alpha);

		g.setColour(Colour(HISE_WARNING_COLOUR).withAlpha(alpha));
		g.fillRect(x.removeFromLeft(3.0f));

		g.setColour(Colour(HISE_WARNING_COLOUR).withAlpha(alpha * 0.1f));
		g.fillRect(x);
	}

	if (xPos < -10.0f * transform.getScaleFactor())
	{
		auto b = getLocalBounds().toFloat();
		b.removeFromLeft(gutter.getGutterWidth());
		b = b.removeFromLeft(30);

		auto c = Helpers::getEditorColour(Helpers::EditorBackgroundColour);

		g.setGradientFill(ColourGradient(c.withAlpha(0.6f), b.getX(), 0.0f, c.withAlpha(0.0f), b.getRight(), 0.0f, false));
		g.fillRect(b);
	}
}

void mcl::TextEditor::paintOverChildren (Graphics& g)
{
	
	auto& h = document.getFoldableLineRangeHolder();

	auto rows = document.getRangeOfRowsIntersecting(g.getClipBounds().toFloat());

	for(int i = rows.getStart(); i < rows.getEnd(); i++)
	{
		if(h.scopeStates[i])
		{
			g.setColour(Colour(0xff88bec5).withAlpha(JUCE_LIVE_CONSTANT_OFF(0.03f)));
			auto y = document.getVerticalPosition(i, TextDocument::Metric::top);
			auto b = document.getVerticalPosition(i, TextDocument::Metric::bottom);
			auto x = 0.0f;
			auto w = (float)getWidth();

			Rectangle<float> area(x, y, w, b-y);
			g.fillRect(area.transformedBy(transform));
		}
	}


    if(!currentTitles.isEmpty())
    {
        auto titleArea = getLocalBounds().toFloat();
        auto sf = transform.getScaleFactor();
        auto f = document.getFont();
        auto f1 = f.withHeight(f.getHeight() * sf * 0.8f);
        auto f2 = f.withHeight(f.getHeight() * sf);
        const auto titleHeight = document.getRowHeight() * sf;
        
        int idx = 0;
        
        auto hitArea = titleArea;
            
        hitArea = hitArea.removeFromTop(titleHeight * (currentTitles.size()));
        
        for(const auto& s: caret.getCaretRectangles())
        {
            if(hitArea.intersects(s))
                return;
        }
        
        for(const auto& t: currentTitles)
        {
            if(idx++ >= 2)
                break;
            
            CodeDocument::Position pos(document.doc, t, 0);
            CodeDocument::Iterator it(pos);
            
            Array<std::array<int, 3>> tokens;
            
            int previous = 0;
            
            while (it.getLine() == t && !it.isEOF())
            {
                int tokenType = -1;

                if (tokeniser != nullptr)
                    tokenType = tokeniser->readNextToken(it);
                else
                    tokenType = JavascriptTokeniser::readNextTokenStatic(it);
            
                int now;
                
                if(it.getLine() != t)
                    now = document.getLine(t).length();
                else
                    now = it.getIndexInLine();

                if (previous != now)
                    tokens.add({previous, now, tokenType});
                else
                    break;

                previous = now;
            }

            juce::AttributedString text;
            
            auto content = document.doc.getLine(t);
            
            int numCharsToPrint = 0;
            
            for(auto& tk: tokens)
            {
                auto s = content.substring(tk[0], tk[1]);
                auto c = colourScheme.types[tk[2]].colour;
                text.append(s.replace("\t", "    "), f2, c);
                
                numCharsToPrint += s.length();
            }
            
            if(numCharsToPrint < 3)
            {
                continue;
            }
            
            auto ta = titleArea.removeFromTop(titleHeight);
            
            g.setColour(Colour(0xFF333333));
            g.fillRect(ta.reduced(-0.2f));
            
            
            auto la = ta.removeFromLeft(gutter.getGutterWidth());
            la.removeFromRight(15.0f * sf);
            
            g.setColour(Colours::white.withAlpha(0.3f));
            g.setFont(f1);
            g.drawText(String(t+1), la.reduced(5.0f, 0.0f), Justification::right);
            
            float deltaX = JUCE_LIVE_CONSTANT_OFF(6.0f) * sf;
            float deltaY = JUCE_LIVE_CONSTANT_OFF(3.0f) * sf;
            
            text.draw(g, ta.translated(deltaX, deltaY));
        
            g.setColour(Colour(0x44333333));
            g.fillRect(ta);
            
            g.setColour(Colour(0xff454545));
            g.fillRect(titleArea.removeFromTop(1.0f));
            //g.setFont(f2);
            //g.drawText(document.doc.getLine(t), ta, Justification::left);
        }
        
        
        
        g.setGradientFill(ColourGradient(Colours::black.withAlpha(0.3f),
                                         0.0f,
                                         (float)titleArea.getY(),
                                         Colours::transparentBlack,
                                         0.0f,
                                         (float)titleArea.getY() + 10.0f,
                                         false));
        
        g.fillRect(titleArea.removeFromTop(10.0f));
    }

	for (const auto& [type, lines] : createLineHighlights())
	{
		auto c = UriError::getColour(type);

		g.setColour(c.withAlpha(0.05f));
		g.fillRectList(lines);

		for (auto& r : lines)
			const_cast<Rectangle<float>*>(&r)->setWidth(4.0f);

		g.setColour(c);
		g.fillRectList(lines);
	}

#if 0
	for (const auto df : difflines)
	{
		auto row = df->pos.getLineNumber();

		auto x = document.getBoundsOnRow(row, { 0, 1 }, GlyphArrangementArray::OutOfBoundsMode::ReturnLastCharacter).getRectangle(0);
		x = x.withHeight(document.getRowHeight() * df->length).reduced(0.0f, 2.0f);
		x = x.transformedBy(transform).withWidth(getWidth());

		x = x.withX(0.0f);

		Colour c;


		switch (df->type)
		{
		case LineDiff::ChangeType::Added:
			c = Colour(HISE_OK_COLOUR);

			break;
		case LineDiff::ChangeType::Modified:
			c = Colour(HISE_WARNING_COLOUR);
			break;
		case LineDiff::ChangeType::Removed:
			c = Colour(HISE_ERROR_COLOUR);
			x = x.removeFromTop(5.0).translated(0.0f, -2.5f);
			break;
		}

		g.setColour(c);
		g.fillRoundedRectangle(x.removeFromLeft(3.0f), 1.5f);
	}
#endif
}

void mcl::TextEditor::mouseDown (const MouseEvent& e)
{
	if (e.mods.isX1ButtonDown() || e.mods.isX2ButtonDown())
		return;

    tokenSelection.clear();
    
	closeAutocomplete(true, {}, {});

	for (auto ps : currentParameterSelection)
	{
		if (ps->p.getBounds().contains(e.getPosition().toFloat()))
		{
			setParameterSelection(currentParameterSelection.indexOf(ps));
			return;
		}
	}

	currentParameter = nullptr;
	auto index = document.findIndexNearestPosition(e.position.transformedBy(transform.inverted()));

    if (e.getNumberOfClicks() > 1)
    {
        return;
    }
    else if ((e.mods.isRightButtonDown() || e.mods.isMiddleButtonDown()) && !readOnly)
    {
		PopupLookAndFeel pplaf;
		PopupMenu menu;
		menu.setLookAndFeel(&pplaf);

		if (e.mods.isMiddleButtonDown() || e.mods.isShiftDown())
		{
			auto bm = document.getBookmarks();

			if (!bm.isEmpty())
			{
				menu.addSectionHeader("Custom Bookmarks");

				for (auto b : bm)
				{
					menu.addItem(b.lineNumber + 1, b.name);
				}
			}
			
			menu.addSeparator();
			menu.addItem(-1, "Add custom bookmark");
			
			auto& holder = document.getFoldableLineRangeHolder();

			if (!holder.roots.isEmpty())
			{
				menu.addSeparator();
				menu.addSectionHeader("Automatic bookmarks");

				for (auto r : holder.roots)
				{
					auto b = r->getBookmark();
					menu.addItem(b.lineNumber + 1, b.name);

					for (auto c : r->children)
					{
						auto b = c->getBookmark();
						menu.addItem(b.lineNumber + 1, "   " + b.name);
					}
				}
			}

			auto r = menu.show();

			if (r == -1)
			{
				document.navigateSelections(mcl::TextDocument::Target::firstnonwhitespace, TextDocument::Direction::backwardCol, Selection::Part::both);

				insert("//! Enter bookmark title\n");
				auto s = document.getSelection(0);
				
				for (int i = 0; i < 21; i++)
					document.navigateLeftRight(s.tail, false);

				document.navigateLeftRight(s.head, false);
				
				document.setSelection(0, s, true);
				return;
			}

			if (r != 0)
				setFirstLineOnScreen(r - 1);

			return;
		}

		enum Commands
		{
			Cut=1,
			Copy,
			Paste,
			SelectAll,
			Undo,
			Redo,
			Forward,
			Back,
			FoldAll,
			UnfoldAll,
			Goto,
			LineBreaks,
            AutoAutocomplete,
			AutoShadowParse,
            ShowStickyLines,
            EnableCmdScrollFontResize,
			BackgroundParsing,
            FixWeirdTab,
			Preprocessor,
			numCommands
		};

		


		menu.addSeparator();

		bool isSomethingSelected = !document.getSelection(0).isSingular();

		menu.addItem(Cut, "Cut", isSomethingSelected, false);
		menu.addItem(Copy, "Copy", isSomethingSelected, false);
		menu.addItem(Paste, "Paste", SystemClipboard::getTextFromClipboard().isNotEmpty(), false);
		menu.addItem(SelectAll, "Select All");
		menu.addSeparator();

		menu.addItem(Undo, "Undo", document.getCodeDocument().getUndoManager().canUndo(), false);
		menu.addItem(Redo, "Redo", document.getCodeDocument().getUndoManager().canRedo(), false);

		menu.addSeparator();

		menu.addSectionHeader("View options");
		menu.addItem(Back, "Back", document.viewUndoManagerToUse->canUndo());
		menu.addItem(Forward, "Forward", document.viewUndoManagerToUse->canRedo());
		menu.addItem(FoldAll, "Fold all", true, false);
		menu.addItem(UnfoldAll, "Unfold all", true, false);
		menu.addItem(LineBreaks, "Enable line breaks", true, linebreakEnabled);
        menu.addItem(AutoAutocomplete, "Autoshow Autocomplete", true, showAutocompleteAfterDelay);
		menu.addItem(AutoShadowParse, "Enable live diagnostics", true, shadowParseAfterDelay);
        menu.addItem(ShowStickyLines, "Show sticky lines on top", true, showStickyLines);
        menu.addItem(EnableCmdScrollFontResize, "Enable Cmd+Scroll font resize", true, enableCmdScrollFontResize);
        
		menu.addSeparator();

		for (const auto& pf : popupMenuFunctions)
			pf(*this, menu, e);

		auto result = menu.show();

		for (const auto& rf : popupMenuResultFunctions)
		{
			if (rf(*this, result))
				return;
		}

        switch (result)
        {
			case Cut: cut(); break;
			case Copy: copy(); break;
			case Paste: paste(); break;
			case Forward: document.viewUndoManagerToUse->redo(); break;
			case Back:    document.viewUndoManagerToUse->undo(); break;
			case SelectAll: expand(TextDocument::Target::document); break;
			case Undo: document.getCodeDocument().getUndoManager().undo(); break;
			case Redo: document.getCodeDocument().getUndoManager().redo(); break;
			case FoldAll: 
			case UnfoldAll: 
			{
				for (auto l : document.getFoldableLineRangeHolder().all)
					l->setFolded(result == FoldAll);

				document.getFoldableLineRangeHolder().updateFoldState(nullptr);
				break;
			}
			case LineBreaks: 
				FullEditor::saveSetting(this, TextEditorSettings::LineBreaks, !linebreakEnabled);
				break;
            case AutoAutocomplete:
				FullEditor::saveSetting(this, TextEditorSettings::AutoAutocomplete, !showAutocompleteAfterDelay);
                break;
			case AutoShadowParse:
				FullEditor::saveSetting(this, TextEditorSettings::EnableLiveDiagnostics, !shadowParseAfterDelay);
				break;
            case ShowStickyLines:
                FullEditor::saveSetting(this, TextEditorSettings::ShowStickyLines, !showStickyLines);
                break;
            case EnableCmdScrollFontResize:
                FullEditor::saveSetting(this, TextEditorSettings::EnableCmdScrollFontResize, !enableCmdScrollFontResize);
                break;
        }

      
        repaint();
        return;
    }

    auto selections = document.getSelections();
    

	if (e.mods.isShiftDown())
	{
		auto sel = document.getSelection(0).oriented();

		auto midX = (sel.head.x + sel.tail.x) / 2;

		auto s = index.x > midX ? sel.head : sel.tail;

		Selection ns(index, s);

		document.setSelections({ ns }, false);
		updateSelections();
		return;
	}

    if (selections.contains (index))
    {
        return;
    }
    if (!e.mods.isCommandDown())
    {
        selections.clear();
    }

    selections.add (index);
    document.setSelections (selections, true);

	if(!readOnly)
		grabKeyboardFocusAndActivateTokenBuilding();
}

void mcl::TextEditor::mouseDrag (const MouseEvent& e)
{
	if (e.mods.isX1ButtonDown())
		return;

	if (e.mods.isX2ButtonDown())
		return;

	if (e.mods.isMiddleButtonDown())
		return;

    if (e.mouseWasDraggedSinceMouseDown())
    {
		if (e.mods.isAltDown())
		{
			auto start = document.findIndexNearestPosition(e.mouseDownPosition.transformedBy(transform.inverted()));
			auto current = document.findIndexNearestPosition(e.position.transformedBy(transform.inverted()));

			Range<int> lineRange = { start.x, current.x + 1 };

			Array<Selection> multiLineSelections;

			for (int i = lineRange.getStart(); i < lineRange.getEnd(); i++)
			{
				multiLineSelections.add({ i, current.y, i, start.y});
			}

			document.setSelections(multiLineSelections, true);
			updateSelections();
		}
		else
		{
			auto selection = document.getSelections().getFirst();

			auto pos = e.position;
			pos.x = jmax(pos.x, gutter.getGutterWidth() + 5);

			selection.head = document.findIndexNearestPosition(pos.transformedBy(transform.inverted()));
			document.setSelections({ selection }, true);
			translateToEnsureCaretIsVisible();
			updateSelections();
		}
    }
}

void mcl::TextEditor::mouseDoubleClick (const MouseEvent& e)
{
	if (e.mods.isX1ButtonDown() || e.mods.isX2ButtonDown())
		return;

    if (e.getNumberOfClicks() == 2)
    {
        document.navigateSelections (TextDocument::Target::subword, TextDocument::Direction::backwardCol, Selection::Part::head);
        document.navigateSelections (TextDocument::Target::subword, TextDocument::Direction::forwardCol,  Selection::Part::tail);
        updateSelections();
        
        auto currentToken = document.getSelectionContent(document.getSelection(0));
        
        tokenSelection.clear();
        
        CodeDocument::Position p(document.getCodeDocument(), 0);
        auto firstChar = currentToken[0];
        auto maxIndex = currentToken.length();
        
        while (p.getPosition() < document.getCodeDocument().getNumCharacters())
        {
            if (p.getCharacter() == firstChar)
            {
                auto prev = p.movedBy(-1).getCharacter();
                
                
                
                auto e = p.movedBy(maxIndex);

                auto after = e.getCharacter();
                
                
                
                auto t = document.getCodeDocument().getTextBetween(p, e);

                if (currentToken == t)
                {
                    if(CharacterFunctions::isDigit(after) ||
                       CharacterFunctions::isLetter(after))
                    {
                        p.moveBy(1);
                        continue;
                    }
                    
                    if(CharacterFunctions::isDigit(prev) ||
                       CharacterFunctions::isLetter(prev))
                    {
                        p.moveBy(1);
                        continue;
                    }
                    
                    Point<int> ps(p.getLineNumber(), p.getIndexInLine());
                    Point<int> pe(e.getLineNumber(), e.getIndexInLine());

                    
                    
                    tokenSelection.add({ ps, pe });
                }
            }

            p.moveBy(1);
        }
        
        tokenSelection.removeAllInstancesOf(document.getSelection(0));
        
        repaint();
        return;
    }
    else if (e.getNumberOfClicks() == 3)
    {
        document.navigateSelections (TextDocument::Target::line, TextDocument::Direction::backwardCol, Selection::Part::head);
        document.navigateSelections (TextDocument::Target::line, TextDocument::Direction::forwardCol,  Selection::Part::tail);
        updateSelections();
    }
    updateSelections();
}

void mcl::TextEditor::mouseWheelMove(const MouseEvent& e, const MouseWheelDetails& d)
{
	if (e.mods.isCommandDown() && enableCmdScrollFontResize)
	{
		auto factor = 1.0f + (float)d.deltaY / 5.0f;

		scaleView(factor, 0.0f);
		return;
	}

#if JUCE_MAC
	float factors[2] = { 400.0f, 800.0f };
#else
	float factors[2] = { 80.0f, 160.0f };
#endif

    bool handleXScroll = !linebreakEnabled && (e.mods.isShiftDown() || d.deltaX != 0.0);
    
    
	if (handleXScroll)
	{
        auto vToUse = e.mods.isShiftDown() ? d.deltaY : d.deltaX;
        
		if(vToUse < 0.0f)
			xPos = jmin(-gutter.getGutterWidth(), xPos);

		xPos += vToUse * factors[1];

		auto maxWidth = document.getBounds().getWidth() * viewScaleFactor;
		xPos = jmax(xPos, -maxWidth);

	}
	
    auto yToUse = e.mods.isShiftDown() ? 0.0f : d.deltaY;
    
    translateView(0.0f, yToUse * factors[1]);
}

void mcl::TextEditor::mouseMagnify (const MouseEvent& e, float scaleFactor)
{
    scaleView (scaleFactor, e.position.y);
}


bool TextEditor::keyMatchesId(const KeyPress& k, const Identifier& id)
{
	return TopLevelWindowWithKeyMappings::matches(this, k, id);
}

void TextEditor::initKeyPresses(Component* root)
{
	String category = "Code Editor";

	TopLevelWindowWithKeyMappings::addShortcut(root, category, TextEditorShortcuts::show_autocomplete, "Show Autocomplete", KeyPress(KeyPress::escapeKey));

	TopLevelWindowWithKeyMappings::addShortcut(root, category, TextEditorShortcuts::goto_definition, "Goto definition", KeyPress(KeyPress::F12Key));

	TopLevelWindowWithKeyMappings::addShortcut(root, category, TextEditorShortcuts::show_search, "Search in current file", 
		KeyPress('f', ModifierKeys::commandModifier, 0));

	TopLevelWindowWithKeyMappings::addShortcut(root, category, TextEditorShortcuts::select_token, "Select current token",
		KeyPress('t', ModifierKeys::commandModifier, 0));
    
    TopLevelWindowWithKeyMappings::addShortcut(root, category, TextEditorShortcuts::comment_line, "Toggle comment for line",
        KeyPress('#', ModifierKeys::commandModifier, 0));

	TopLevelWindowWithKeyMappings::addShortcut(root, category, TextEditorShortcuts::beautify, "Beautify selection", KeyPress('b', ModifierKeys::commandModifier, 0));
}

struct TextEditor::DeactivatedRange
{
    DeactivatedRange(CodeDocument& d, Range<int> lineRange):
      start(d, lineRange.getStart(), 0),
      end(d, lineRange.getEnd(), 0)
    {
        
        
        start.moveBy(-1);
        end.moveBy(-1);
        
        auto c = end.getCharacter();
        
        while(c != 0 && CharacterFunctions::isWhitespace(c))
        {
            end.moveBy(-1);
            c = end.getCharacter();
        }
               
        start.setPositionMaintained(true);
        end.setPositionMaintained(true);
    }
    
    bool contains(int characterPos) const
    {
        return characterPos >= start.getPosition() &&
               characterPos < end.getPosition();
    }
    
    CodeDocument::Position start, end;
    
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(DeactivatedRange);
};

void TextEditor::setDeactivatedLines(const SparseSet<int>& lines)
{
    if (enablePreprocessorParsing)
    {
        deactivatedLines.clear();
        
        for(int i = 0; i < lines.getNumRanges(); i++)
        {
            deactivatedLines.add(
                new DeactivatedRange(document.getCodeDocument(),
                                    lines.getRange(i)));
        }
        
        repaint();
    }
}

bool mcl::TextEditor::keyPressed (const KeyPress& key)
{
	if(readOnly)
	{
		// allowed actions: copy, select all.

		if (key == KeyPress ('a', ModifierKeys::commandModifier, 0)) return expand (TextDocument::Target::document);
		if (key == KeyPress('c', ModifierKeys::commandModifier, 0)) return copy();
		return false;
	}
		

    autocompleteTimer.abortAutocomplete();

	for (const auto& kf : keyPressFunctions)
	{
		if (kf(key))
			return true;
	}

	tooltipManager.clearDisplay();

    // =======================================================================================
    using Target     = TextDocument::Target;
    using Direction  = TextDocument::Direction;
    auto mods        = key.getModifiers();
    auto isTab       = tabKeyUsed && (key.getTextCharacter() == '\t');

	auto skipIfClosure = [this](juce_wchar c)
	{
		if (ActionHelpers::isRightClosure(c))
		{
			auto s = document.getSelections().getFirst();
			auto e = document.getCharacter(s.head);
			
			if (e == c)
			{
                auto line = document.getLine(s.head.x);
                
                
                
                auto lineBefore = line.substring(0, s.head.y);
                auto lineAfter = line.substring(s.head.y);

				int delta = 0;

				for (int i = 0; i < lineBefore.length(); i++)
				{
					auto thisC = lineBefore[i];

					if (ActionHelpers::isMatchingClosure(thisC, c))
						delta++;
					if (ActionHelpers::isRightClosure(thisC))
						delta--;
				}
                for (int i = 0; i < lineAfter.length(); i++)
                {
                    auto thisC = lineAfter[i];

                    if (ActionHelpers::isMatchingClosure(thisC, c))
                        delta++;
                    if (ActionHelpers::isRightClosure(thisC))
                        delta--;
                }

				if (delta <= 1)
				{
					document.navigateSelections(Target::character, Direction::forwardCol, Selection::Part::both);
					updateSelections();
					return true;
				}
			}
		}

		

		insert(String::charToString(c));
		return true;
	};

	auto insertIfNotOpen = [this, skipIfClosure](juce_wchar openChar, juce_wchar closeChar)
	{
		auto s = document.getSelection(0);

		CodeDocument::Position pos(document.getCodeDocument(), s.tail.x, s.tail.y);

		int numBefore = 0;

		auto sPos = pos;

		while (sPos.getPosition() < document.getCodeDocument().getNumCharacters())
		{
			auto c = sPos.getCharacter();

			sPos = sPos.movedBy(1);

			if (c == openChar)
				numBefore++;
			else if (c == closeChar)
				numBefore--;
		}

		auto ePos = pos;
		int numAfter = 0;

		

		while (ePos.getPosition() > 0)
		{
			ePos = ePos.movedBy(-1);

			auto c = ePos.getCharacter();

			if (c == openChar)
				numAfter--;
			else if (c == closeChar)
				numAfter++;
		}
		
		//numAfter = jmax(numAfter, 0);


		juce::String text;
		text << openChar;

		auto both = numBefore == numAfter;


		if (closeChar == '"')
			both |= (numAfter % 2 == 0);

        auto surroundSelection = !s.isSingular();
        
        if(this->currentParameter != nullptr)
            surroundSelection &= !(this->currentParameter->getSelection() == s);
        
        if(surroundSelection)
            text << document.getSelectionContent(s);
        
		if (both)
		{
			text << closeChar;
			
		}
			
        if(!both && closeChar =='\"' && skipIfClosure(closeChar))
        {
            return both;
        }

		insert(text);

		if(both)
			lastInsertWasDouble = true;

		return both;
	};

	auto insertClosure = [this, insertIfNotOpen](juce_wchar c)
	{
		bool both = false;

		switch (c)
		{
		case '<': return insert("<");
		case '"': both = insertIfNotOpen('"', '"'); break;
		case '(': both = insertIfNotOpen('(', ')'); break;
		case '{': both = insertIfNotOpen('{', '}'); break;
		case '[': both = insertIfNotOpen('[', ']'); break;
		}

		if (both)
		{
			document.navigateSelections(Target::character, Direction::backwardCol, Selection::Part::both);
			updateSelections();
		}

		return true;
	};

	auto insertTabAfterBracket = [this, mods]()
	{
		clearParameters();

		if (mods.isCommandDown())
		{
			auto s = document.getSelections().getLast();
			Point<int> end = s.head;
			Point<int> start = end;

			document.navigate(start, Target::line, Direction::backwardCol);
			document.navigate(end, Target::firstnonwhitespace, Direction::backwardCol);

			Selection emptyBeforeText(end, start);

			auto ws = document.getSelectionContent(emptyBeforeText);

			

			String textToInsert = "\n";
			textToInsert << ws << "{\n";
			textToInsert << ws << "\t\n";
			textToInsert << ws << "}";

			document.navigateSelections(Target::line, Direction::forwardCol, Selection::Part::both);

			insert(textToInsert);

			document.navigateSelections(Target::line, Direction::backwardCol, Selection::Part::both);
			document.navigateSelections(Target::character, Direction::backwardCol, Selection::Part::both);
			return true;
		}

		if (mods.isShiftDown())
			document.navigateSelections(Target::line, Direction::forwardCol, Selection::Part::both);

		auto s = document.getSelections().getLast();
		auto l = document.getCharacter(s.head.translated(0, -1));

		if (l == '{')
		{
			juce::String ws = "\n\t";
			juce::String t = "\n";

			Point<int> end = s.head;
			Point<int> start = end;
            end.y++;
			document.navigate(start, Target::line, Direction::backwardCol);
			document.navigate(end, Target::firstnonwhitespace, Direction::backwardCol);

			Selection emptyBeforeText(end, start);

			auto s = document.getSelectionContent(emptyBeforeText);

            
            
			ws << s;
			t << s;

			insert(ws);
			insert(t);
			document.navigateSelections(Target::line, Direction::backwardCol, Selection::Part::both);
			document.navigateSelections(Target::character, Direction::backwardCol, Selection::Part::both);
			return true;
		}
		else
		{
			
			CodeDocument::Position pos(document.getCodeDocument(), s.head.x, s.head.y);
			CodeDocument::Position lineStart(document.getCodeDocument(), s.head.x, 0);

			auto before = document.getCodeDocument().getTextBetween(lineStart, pos);
			auto trimmed = before.trimCharactersAtStart(" \t");

			auto delta = before.length() - trimmed.length();

			String s;

			if (mods.isShiftDown())
				s << ";";

			s << "\n";
			s << before.substring(0, delta);

			insert(s);
		}

		

		return true;
	};

	auto addNextTokenToSelection = [this]()
	{
        auto s = document.getSelections().getLast();
		
        bool isOriented = s.isOriented();
        
        s = s.oriented();
        
		CodeDocument::Position start(document.getCodeDocument(), s.head.x, s.head.y);
		CodeDocument::Position end(document.getCodeDocument(), s.tail.x, s.tail.y);

        
        
        //document.setSelection(document.getNumSelections()-1, s, true);
        
		auto t = document.getCodeDocument().getTextBetween(start, end);

		while (start.getPosition() < document.getCodeDocument().getNumCharacters())
		{
			start.moveBy(1);
			end.moveBy(1);

			auto current = document.getCodeDocument().getTextBetween(start, end);

			if (current == t)
			{
				Selection s(start.getLineNumber(), start.getIndexInLine(), end.getLineNumber(), end.getIndexInLine());

                
                
				if(isOriented != s.isOriented())
                    s = s.swapped();

				document.addSelection(s);
				translateToEnsureCaretIsVisible();
				updateSelections();
				return true;
			}
		}
		
		return true;
	};

    auto addCaret = [this] (Target target, Direction direction)
    {
        auto s = document.getSelections().getLast();
        document.navigate (s.head, target, direction);
		document.navigate(s.tail, target, direction);
        document.addSelection (s);
        translateToEnsureCaretIsVisible();
        updateSelections();
        return true;
    };
    
	

    // =======================================================================================
    if (keyMatchesId(key, TextEditorShortcuts::show_autocomplete))
    {
		clearParameters();

		bool doneSomething = false;

		for (auto& s : document.getSelections())
		{
			if (!s.isSingular())
			{
				s.tail = s.head;
				doneSomething = true;
			}
		}

		if (!doneSomething)
		{
			if (document.getNumSelections() == 1)
			{
				if (currentSearchBox != nullptr)
				{
					currentSearchBox = nullptr;
					return true;
				}

				updateAutocomplete(true);
				return true;
			}
			else
			{
				document.setSelections(document.getSelections().getLast(), true);
			}
		}
			
        updateSelections();
        return true;
    }
    if (mods.isCtrlDown() && mods.isAltDown())
    {
        if (key.isKeyCode (KeyPress::downKey)) return addCaret (Target::character, Direction::forwardRow);
        if (key.isKeyCode (KeyPress::upKey  )) return addCaret (Target::character, Direction::backwardRow);
    }
    
#if JUCE_MAC
    if(mods.isAltDown())
    {
        if (key.isKeyCode(KeyPress::rightKey)) return nav(mods, Target::commandTokenNav, Direction::forwardCol);
        if (key.isKeyCode(KeyPress::leftKey))  return nav(mods, Target::commandTokenNav, Direction::backwardCol);
        
        updateAutocomplete();
    }
#endif
    
    
    if (mods.isCtrlDown())
    {
#if !JUCE_MAC
		if (key.isKeyCode(KeyPress::rightKey)) return nav(mods, Target::commandTokenNav, Direction::forwardCol);
		if (key.isKeyCode(KeyPress::leftKey))  return nav(mods, Target::commandTokenNav, Direction::backwardCol);
#endif
        if (key.isKeyCode (KeyPress::downKey )) return nav (mods, Target::word, Direction::forwardCol)  && nav (mods, Target::paragraph, Direction::forwardRow);
        if (key.isKeyCode (KeyPress::upKey   )) return nav (mods, Target::word, Direction::backwardCol) && nav (mods, Target::paragraph, Direction::backwardRow);

		if (key.isKeyCode(KeyPress::deleteKey) && document.getSelection(0).isSingular())
		{
			document.navigateSelections(Target::commandTokenNav, Direction::forwardCol, Selection::Part::head);
			return insert("");
		}

        if (key.isKeyCode (KeyPress::backspaceKey))
        {
            return (expandBack (Target::commandTokenNav, Direction::backwardCol)
                                                            && insert (""));
        }
            
		if (key == KeyPress('e', ModifierKeys::ctrlModifier, 0) ||
			key == KeyPress('e', ModifierKeys::ctrlModifier | ModifierKeys::shiftModifier, 0))
		{
			if (auto e = getFirstError())
			{
				document.setSelections({ e->getSelection() }, true);
				return true;
			}
		}
    }
    if (mods.isCommandDown())
    {
        closeAutocomplete(true, {}, {});
        
        if (key.isKeyCode (KeyPress::downKey)) return nav (mods, Target::document, Direction::forwardRow);
        if (key.isKeyCode (KeyPress::upKey  )) return nav (mods, Target::document, Direction::backwardRow);
        
#if JUCE_MAC
        if (key.isKeyCode (KeyPress::leftKey)) return nav(mods, Target::firstnonwhitespaceAfterLineBreak, Direction::backwardCol);
        if (key.isKeyCode (KeyPress::rightKey  )) return nav(mods, Target::lineUntilBreak, Direction::forwardCol);
#endif
    }



	if (key.isKeyCode(KeyPress::tabKey))
	{
		if (currentParameter != nullptr)
		{
			auto ok = incParameter();

			if (ok)
				return true;
		}

		auto s = document.getSelections().getFirst();

		if (!s.isSingular() || key.getModifiers().isShiftDown())
		{
			CodeDocument::Position start(document.getCodeDocument(), s.head.x, s.head.y);
			CodeDocument::Position end(document.getCodeDocument(), s.tail.x, s.tail.y);

			start.setPositionMaintained(true);
			end.setPositionMaintained(true);

			s = s.oriented();

			Range<int> rows(s.head.x, s.tail.x + 1);

			Array<Selection> lineStarts;

			for (int i = rows.getStart(); i < rows.getEnd(); i++)
				lineStarts.add(Selection(i, 0, i, 0));

			if (mods.isShiftDown())
			{
                if (s.head.y == 0)
                {
                    document.navigateSelections(Target::firstnonwhitespace, Direction::forwardCol, Selection::Part::head);
                    s = document.getSelection(0);
                }
                
                // Do not delete if there is no whitespace
                if(s.head.y == 0)
                    return true;
                
                
					
				Selection prevFirstLine;
				prevFirstLine.tail = s.head;
				prevFirstLine.head = s.head;
				prevFirstLine.head.y = 0;

				auto prevText = document.getSelectionContent(prevFirstLine);

				bool hasWhiteSpaceCharAtStart = prevText[0] == ' ' || prevText[0] == '\t';

				if(!hasWhiteSpaceCharAtStart)
					return true;

				document.setSelections(lineStarts, false);
				document.navigateSelections(Target::character, Direction::forwardCol, Selection::Part::both);

				remove(Target::character, Direction::backwardCol);
			}
			else
			{
				document.setSelections(lineStarts, false);
				insert("\t");
			}

			

			Selection prev(start.getLineNumber(), start.getIndexInLine(), end.getLineNumber(), end.getIndexInLine());

			document.setSelections({ prev }, false);

			updateSelections();
			return true;
		}
	}

	if (keyMatchesId(key, TextEditorShortcuts::goto_definition))
	{
		return gotoDefinition();

	}
	if (key.isKeyCode(KeyPress::rightKey))  return nav(mods, Target::character, Direction::forwardCol);
	if (key.isKeyCode(KeyPress::leftKey))   return nav(mods, Target::character, Direction::backwardCol);
	if (key.isKeyCode(KeyPress::downKey))
	{
		if (mods.isAltDown())
		{
			return addCaret(Target::character, Direction::forwardRow);
		}
		return nav(mods, Target::character, Direction::forwardRow);
	}
	if (key.isKeyCode(KeyPress::upKey))
	{
		if (mods.isAltDown())
		{
			return addCaret(Target::character, Direction::backwardRow);
		}
		return nav(mods, Target::character, Direction::backwardRow);
	}

	if (key.isKeyCode(KeyPress::backspaceKey))
	{
		if (key.getModifiers().isAnyModifierKeyDown())
			return false;

		return remove(Target::character, Direction::backwardCol);
	}        
	if (key.isKeyCode(KeyPress::deleteKey))
	{
		// Deactivate double delete when pressing del key
		lastInsertWasDouble = false;
		return remove(Target::character, Direction::forwardCol);
	}

#if JUCE_WINDOWS || JUCE_LINUX
    // Home/End: End / start of line
	if (key.isKeyCode(KeyPress::homeKey)) return nav(mods, Target::firstnonwhitespaceAfterLineBreak, Direction::backwardCol);
	if (key.isKeyCode(KeyPress::endKey))  return nav(mods, Target::lineUntilBreak, Direction::forwardCol);
#else
    // Home/End: Scroll to beginning
    if (key.isKeyCode(KeyPress::homeKey)) return nav (mods, Target::document, Direction::backwardRow);
    if (key.isKeyCode(KeyPress::endKey))  return nav (mods, Target::document, Direction::forwardRow);
#endif

	if (key == KeyPress('+', ModifierKeys::commandModifier, 0)) { scaleView(1.1f, false); return true; }
	if (key == KeyPress('-', ModifierKeys::commandModifier, 0)) { scaleView(0.9f, false); return true; }

    if (key == KeyPress ('a', ModifierKeys::commandModifier, 0)) return expand (Target::document);
	if (key == KeyPress('d', ModifierKeys::commandModifier, 0))  return addNextTokenToSelection();
    if (key == KeyPress ('l', ModifierKeys::commandModifier, 0)) return expand (Target::line);
    if (key == KeyPress ('z', ModifierKeys::commandModifier, 0))
    {
        return document.getCodeDocument().getUndoManager().undo();
    }
    if (key == KeyPress ('z', ModifierKeys::commandModifier | ModifierKeys::shiftModifier, 0))
    {
        return document.getCodeDocument().getUndoManager().redo();
    }
    if (keyMatchesId(key, TextEditorShortcuts::select_token))
    {
        document.navigateSelections (TextDocument::Target::subword, TextDocument::Direction::backwardCol, Selection::Part::head);
        document.navigateSelections (TextDocument::Target::subword, TextDocument::Direction::forwardCol,  Selection::Part::tail);
        updateSelections();
        
        return true;
    }

	if(keyMatchesId(key, TextEditorShortcuts::beautify))
	{
		auto s = document.getSelection(0);

		Selection previous;
		bool usePrevious = false;

		if(s.isSingular())
		{
			usePrevious = true;
			previous = s;
			if(auto r = document.getFoldableLineRangeHolder().getRangeContainingLine(s.head.x))
			{
				auto lr = r->getLineRange();

				if(lr.getLength() > 50)
				{
					for(auto c: r->children)
					{
						auto cr = c->getLineRange();
						if(cr.contains(s.head.x))
						{
							lr = cr;
							break;
						}
					}
				}

				s = Selection(lr.getStart(), 0, lr.getEnd(), 0);
			}

			document.setSelection(0, s, true);
		}

		auto beautified = LanguageManager::beautify(document.getSelectionContent(s));
		insert(beautified);

		if(usePrevious)
			document.setSelection(0, previous, true);
		return true;
	}

	if (keyMatchesId(key, TextEditorShortcuts::comment_line)) // "Cmd + #"
	{
		// Collect all unique line numbers from all selections
		SparseSet<int> linesToProcess;

		for (auto s : document.getSelections())
		{
			auto oriented = s.oriented();
			for (int line = oriented.head.x; line <= oriented.tail.x; line++)
			{
				linesToProcess.addRange({line, line + 1});
			}
		}

		if (linesToProcess.isEmpty())
			return false;

		// Check non-empty lines with Visual Studio Code behaviour:
		// If ANY line is not commented → comment ALL lines
		// If ALL lines are commented → uncomment ALL lines
		bool hasUncommentedLine = false;

		for (int i = 0; i < linesToProcess.getNumRanges(); i++)
		{
			auto range = linesToProcess.getRange(i);
			for (int line = range.getStart(); line < range.getEnd(); line++)
			{
				if (!document.getLine(line).containsNonWhitespaceChars())
					continue;

				Selection lineSelection(line, 0, line, 0);
				if (!languageManager->isLineCommented(document, lineSelection))
				{
					hasUncommentedLine = true;
					break;
				}
			}
			if (hasUncommentedLine)
				break;
		}

		// Save original selections for restoration
		Array<Selection> originalSelections = document.getSelections();

		// Process each line (toggleCommentForLine skips empty lines internally)
		bool shouldComment = hasUncommentedLine;

		for (int i = 0; i < linesToProcess.getNumRanges(); i++)
		{
			auto range = linesToProcess.getRange(i);
			for (int line = range.getStart(); line < range.getEnd(); line++)
			{
				Selection lineSel(line, 0, line, 0);
				document.setSelections({lineSel}, false);
				nav({}, TextDocument::Target::line, TextDocument::Direction::forwardCol);
				nav({}, TextDocument::Target::firstnonwhitespace, TextDocument::Direction::backwardCol);
				languageManager->toggleCommentForLine(this, shouldComment);
			}
		}

		document.setSelections(originalSelections, false);
		return true;
	}
    if (key == KeyPress ('x', ModifierKeys::commandModifier, 0))
		return cut();
    if (key == KeyPress ('c', ModifierKeys::commandModifier, 0))
		return copy();
	if (key == KeyPress('v', ModifierKeys::commandModifier, 0))
		return paste();
	if (keyMatchesId(key, TextEditorShortcuts::show_search))
	{
		currentSearchBox = new SearchBoxComponent(document, transform.getScaleFactor());
		addAndMakeVisible(currentSearchBox);
		currentSearchBox->addListener(this);
		currentSearchBox->setBounds(getLocalBounds().removeFromBottom(document.getRowHeight() * transform.getScaleFactor() * 1.2f + 5));

		auto s = document.getSelections().getFirst();
		auto sel = document.getSelectionContent(s);

		if(sel.isNotEmpty())
			currentSearchBox->searchField.setText(sel, true);

		currentSearchBox->grabKeyboardFocus();

		return true;
	}
    if (key == KeyPress ('d', ModifierKeys::ctrlModifier, 0))      return insert (String::charToString (KeyPress::deleteKey));
    if (key.isKeyCode (KeyPress::returnKey))                       return insertTabAfterBracket();

    if(ActionHelpers::isLeftClosure(key.getTextCharacter()))   return insertClosure(key.getTextCharacter());
    if (ActionHelpers::isRightClosure(key.getTextCharacter())) return skipIfClosure(key.getTextCharacter());
	
	

    if (key.getTextCharacter() >= ' ' || isTab)                    return insert (String::charToString (key.getTextCharacter()));

    return false;
}

bool mcl::TextEditor::insert (const juce::String& content)
{
    tokenSelection.clear();
    
	ScopedValueSetter<bool> scrollDisabler(scrollRecursion, true);

	double now = Time::getApproximateMillisecondCounter();

	if (currentParameter == nullptr)
	{
		clearParameters(true);
	}

	if (now > lastTransactionTime + 400)
	{
		lastTransactionTime = Time::getApproximateMillisecondCounter();

	}

	for (int n = 0; n < document.getNumSelections(); ++n)
	{
		Transaction t;
		t.content = content;
		t.selection = document.getSelection(n);

		auto callback = [this, n](const Transaction& r)
			{
				switch (r.direction) // NB: switching on the direction of the reciprocal here
				{
				case Transaction::Direction::forward: document.setSelection(n, r.selection, false); break;
				case Transaction::Direction::reverse: document.setSelection(n, r.selection.tail, false); break;
				}

				if (!r.affectedArea.isEmpty())
				{
					repaint();
				}
			};

		ScopedPointer<UndoableAction> op = t.on(document, callback);
		op->perform();

	}

	//refreshLineWidth();
	//updateViewTransform();
	translateToEnsureCaretIsVisible();
	updateSelections();

	lastInsertWasDouble = false;

	// Do not open the autocomplete if we delete a character
	if (content.isEmpty() && currentAutoComplete == nullptr)
	{
		abortAutocomplete();
	}

	diagnosticsTimer.trigger();

	return true;
}

MouseCursor mcl::TextEditor::getMouseCursor()
{
	return getMouseXYRelative().x < gutter.getGutterWidth() ? MouseCursor::NormalCursor : MouseCursor::IBeamCursor;
}


void mcl::TextEditor::renderTextUsingGlyphArrangement(juce::Graphics& g)
{
	auto c = Helpers::getEditorColour(Helpers::EditorBackgroundColour);

	g.fillAll(c);

	g.saveState();
	g.addTransform(transform);

	highlight.paintHighlight(g);



	if (enableSyntaxHighlighting)
	{
		auto rows = document.getRangeOfRowsIntersecting(g.getClipBounds().toFloat());

		auto realStart = document.getFoldableLineRangeHolder().getNearestLineStartOfAnyRange(rows.getStart());

		rows.setStart(realStart);

		auto index = Point<int>(rows.getStart(), 0);

		auto zones = Array<Selection>();

		CodeDocument::Position pos(document.getCodeDocument(), rows.getStart(), 0);
		CodeDocument::Iterator it(pos);

		Point<int> previous(it.getLine(), it.getIndexInLine());

		while (it.getLine() < rows.getEnd() && !it.isEOF())
		{
			int tokenType = -1;

			auto cpos = it.getPosition();

			for (auto dr : deactivatedLines)
			{
				if (dr->contains(cpos))
				{
					tokenType = JavascriptTokeniser::tokenType_deactivated;

					// if this hits, your colour scheme doesn't supply a colour for preprocessor

					if (!isPositiveAndBelow((int)tokenType, colourScheme.types.size()))
					{
						colourScheme.types.set((int)tokenType, { "Deactivated", Colour(0xFF444444) });
					}

					JavascriptTokeniser::readNextTokenStatic(it);
                    break;
                }
            }
            
            if(tokenType == -1)
            {
                if (tokeniser != nullptr)
                    tokenType = tokeniser->readNextToken(it);
                else
                    tokenType = JavascriptTokeniser::readNextTokenStatic(it);
            }

			Point<int> now(it.getLine(), it.getIndexInLine());

			if (previous != now)
				zones.add(Selection(previous, now).withStyle(tokenType));
			else
				break;
			
			previous = now;
		}
		
		document.clearTokens(rows);
		document.applyTokens(rows, zones);

        for (int i = rows.getStart(); i < rows.getEnd(); i++)
        {
	        document.drawWhitespaceRectangles(i, g);
        }
            
        for (int n = 0; n < colourScheme.types.size(); ++n)
        {
			g.setColour (colourScheme.types[n].colour);
            document.drawGlyphs(g, g.getClipBounds().toFloat(), n, getLanguageManager());
        }
    }
    else
    {
		g.setColour(JUCE_LIVE_CONSTANT_OFF(Colour(0xffcecece)));
        document.findGlyphsIntersecting (g.getClipBounds().toFloat()).draw (g);
    }
    g.restoreState();
}

void TextEditor::LiveDiagnosticsTimer::timerCallback()
{
	if (parent.currentAutoComplete == nullptr) flushForCompletion();
}

void TextEditor::LiveDiagnosticsTimer::flushForCompletion()
{
	if (parent.getDocument().getNumLines() == 0) return;
	jassert(diagnosticsFunction);
	diagnosticsFunction(true);

	stopTimer();
    
    parent.tokenRebuildPending = false;
    parent.repaint();
}

void TextEditor::InplaceDebugValueManager::addInplaceDebugValues(LanguageManager::InplaceDebugValue::List& inplaceDebugValues)
{
	inplaceDebugValues.addArray(currentValues);

	
}

void TextEditor::InplaceDebugValueManager::push(const UriError& e)
{
	startTimer(200);

	for (auto& m : currentValues)
	{
		if (m->originalLocation.matches(e))
		{
			m->value = e.errorMessage;
			m->numEvents++;
			return;
		}
	}

	auto ni = new LanguageManager::InplaceDebugValue();
	
	auto lineIndex = e.line - 1;
	ni->location = CodeDocument::Position(parent.getDocument(), lineIndex, 99);
	ni->location.setPositionMaintained(true);
	ni->originalLocation.fillLocation(e);
	ni->type = LanguageManager::InplaceDebugValue::Type::Value;
	ni->value = e.errorMessage;
	currentValues.add(ni);
}

}
