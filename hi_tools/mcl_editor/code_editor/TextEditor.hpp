/** ============================================================================
 *
 * TextEditor.hpp
 *
 * Copyright (C) Jonathan Zrake
 *
 * You may use, distribute and modify this code under the terms of the GPL3
 * license.
 * =============================================================================
 */


/**
 * 
 TODO:




 */


#pragma once




namespace mcl
{




//==============================================================================
class TextEditor : public juce::Component,
				   public CodeDocument::Listener,
				   public Selection::Listener,
				   public ScrollBar::Listener,
				   public TooltipWithArea::Client,
				   public SearchBoxComponent::Listener,
				   public ComponentWithDocumentation,
				   public ThreadedTokenCollection::Listener,
				   public Timer
{
public:

	enum class LineHighlightMode
	{
		None,
		DiffLines,
		Errors,
		numLineHighlightMode
	};

	using TokenTooltipFunction = std::function<void(TooltipWithArea::Data&)>;
	using GotoFunction = std::function<bool(const UriLocation::WithExpression&)>;

	using PopupMenuFunction = std::function<void(TextEditor&, PopupMenu&, const MouseEvent& e)>;
	using PopupMenuResultFunction = std::function<bool(TextEditor&, int)>;
	using KeyPressFunction = std::function<bool(const KeyPress& k)>;

    enum class RenderScheme {
        usingAttributedStringSingle,
        usingAttributedString,
        usingGlyphArrangement,
    };

	
	std::function<void(bool, FocusChangeType)> onFocusChange;

    TextEditor(TextDocument& doc);
    ~TextEditor();
    void setFont (juce::Font font);

	UriLocation createUriLocation(Selection s) const;
	bool matchesUriLocation(const UriLocation& location) const;
	bool gotoLocation(const UriLocation& location);

    void setText (const juce::String& text);
    void translateView (float dx, float dy);
    void scaleView (float scaleFactor, float verticalCenter);

	void scrollToLine(float centerLine, bool roundToLine);

	void timerCallback() override;

	void setHeatMap(DebugInformationBase::Ptr ptr, const std::map<int, double>* map)
	{
		for(auto p: inplaceDebugValueManager.inplaceDebugValueComponents)
		{
			if(p->value->info == ptr)
			{
				heatmap.clear();

				for(auto& i: *map)
				{
					if(i.second < 0.1)
						continue;

					heatmap.push_back({CodeDocument::Position(getDocument(), i.first-1, 0), i.second});
					heatmap.back().first.setPositionMaintained(true);
				}

				repaint();
				return;
			}
		}
	}

	static void setNewTokenCollectionForAllChildren(Component* any, const Identifier& languageId, ThreadedTokenCollection::Ptr newCollection);

	void setReadOnly(bool shouldBeReadOnly);

	int getNumDisplayedRows() const;

	void setShowNavigation(bool shouldShowNavigation);

	//==========================================================================
    void resized() override;
    void paint (juce::Graphics& g) override;
    void paintOverChildren (juce::Graphics& g) override;
    void mouseDown (const juce::MouseEvent& e) override;
    void mouseDrag (const juce::MouseEvent& e) override;
    void mouseDoubleClick (const juce::MouseEvent& e) override;
    void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& d) override;
    void mouseMagnify (const juce::MouseEvent& e, float scaleFactor) override;

	bool keyMatchesId(const KeyPress& k, const Identifier& id);

	static void initKeyPresses(Component* root);

    bool keyPressed (const juce::KeyPress& key) override;
    juce::MouseCursor getMouseCursor() override;

	void focusGained(FocusChangeType t) override;

	bool shouldSkipInactiveUpdate() const;

	void focusLost(FocusChangeType t) override;

	Font getFont() const;

	void scrollBarMoved(ScrollBar* scrollBarThatHasMoved, double newRangeStart) override;

	void codeDocumentTextDeleted(int startIndex, int endIndex) override;

	void setGotoFunction(const GotoFunction& f);

	void setDeactivatedLines(const SparseSet<int>& lines);
	

	void clearWarningsAndErrors(UriError::SourceType s = UriError::SourceType::All);

	virtual MarkdownLink getLink() const override;

	void addUriError(const UriError& e);

	void abortAutocomplete();

	void refreshLineWidth();

	void insertCodeSnippet(const String& textToInsert, Array<Range<int>> selectRanges);

	GutterComponent& getGutterComponent();

	CodeDocument& getDocument();

	TooltipWithArea::Data getTooltip(Point<float> position) override;

	void updateAutocomplete(bool forceShow = false);

    void prepareExternalInsert()
    {
        autocompleteSelection = document.getSelection(0);
    }
    
	void refreshBreakpoints();

	bool gotoDefinition(Selection s1 = {});


	void codeDocumentTextInserted(const String& newText, int insertIndex) override;
	
	struct Action : public UndoableAction
	{
		using List = Autocomplete::ParameterSelection::List;
		using Ptr = Autocomplete::ParameterSelection::Ptr;

		Action(TextEditor* te, List nl, Ptr ncp);

		bool undo() override;

		bool perform() override;

		WeakReference<TextEditor> editor;
		List oldList, newList;
		Ptr oldCurrent, newCurrent;
	};

	void setParameterSelectionInternal(Action::List l, Action::Ptr p, bool useUndo);

	void setScaleFactor(float newFactor);

	void clearParameters(bool useUndo=true);

	bool incParameter(bool useUndo=true);

	bool setParameterSelection(int index, bool useUndo=true);

	void setDiagnosticsFunction(const std::function<void(bool)>& f);
	void setLiveDiagnosticsEnabled(bool enabled) { shadowParseAfterDelay = enabled; }

	void closeAutocomplete(bool async, const String& textToInsert, Array<Range<int>> selectRanges);

    void updateLineRanges();

	void updateAfterTextChange(Range<int> rangeToInvalidate = Range<int>());

	void setPopupLookAndFeel(LookAndFeel* ownedLaf);

	void setIncludeDotInAutocomplete(bool shouldInclude);

	int getFirstLineOnScreen() const;

	void searchItemsChanged() override;

	void setFirstLineOnScreen(int firstRow);

	CodeEditorComponent::ColourScheme colourScheme;
	juce::AffineTransform transform;

	ThreadedTokenCollection::Ptr tokenCollection;

	void setTokenTooltipFunction(const TokenTooltipFunction& f);
	/** Language help when no breakpoint inspection is active. */
	std::function<TooltipWithArea::Data(const CodeDocument::Position&)> languageTooltip;

	void clearTooltip()
	{
		tooltipManager.clearDisplay();
	}

	void grabKeyboardFocusAndActivateTokenBuilding();

	bool isLiveParsingEnabled() const;
	bool isPreprocessorParsingEnabled() const;

	bool cut();
	bool copy();
	bool paste();

	void displayedLineRangeChanged(Range<int> newRange) override;

	void setEnableSyntaxHighlighting(bool shouldBeEnabled);

	void translateToEnsureCaretIsVisible();

	bool isReadOnly() const;

	void addPopupMenuFunction(const PopupMenuFunction& pf, const PopupMenuResultFunction& rf);

	void tokenListWasRebuild() override
	{
		// nothing to do here, but keep the interface
	}

	TextDocument& getTextDocument();

	bool insert(const juce::String& content);

	bool remove(TextDocument::Target target, TextDocument::Direction direction)
	{
		const auto& s = document.getSelections().getLast();

		auto l = document.getCharacter(s.head.translated(0, -1));
		auto r = document.getCharacter(s.head);
		
		if (lastInsertWasDouble && ActionHelpers::isMatchingClosure(l, r))
		{
			document.navigateSelections(TextDocument::Target::character, TextDocument::Direction::backwardCol, Selection::Part::tail);
			document.navigateSelections(TextDocument::Target::character, TextDocument::Direction::forwardCol, Selection::Part::head);
			
			insert({});
			return true;
		}

		if (s.isSingular())
			expandBack(target, direction);

		insert({});
		return true;
	};

	bool enableLiveParsing = true;
	bool enablePreprocessorParsing = true;

	void addKeyPressFunction(const KeyPressFunction& kf);

	void setLanguageManager(LanguageManager* ownedLanguageManager);

	void setEnableBreakpoint(bool shouldBeEnabled);

	void setCodeTokeniser(juce::CodeTokeniser* ownedTokeniser);

	void setLineHighlightMode(LineHighlightMode newMode)
	{
		if (lineHighlightMode != newMode)
		{
			lineHighlightMode = newMode;
			rebuildDiagnosticLines();
		}
	}

	void setEnableAutocomplete(bool shouldBeEnabled);

	struct DiffLine: public ReferenceCountedObject
	{
		using List = ReferenceCountedArray<DiffLine>;

		DiffLine(const CodeDocument::Position& p, LineDiff::ChangeType t, int l) :
		  pos(p),
		  type(t),
		  length(l)
		{};
		
		CodeDocument::Position pos;
		LineDiff::ChangeType type;
		int length = 1;
	};

	void setDiffLines(const std::map<int, LineDiff::ChangeType>& diffLineIndexes);

	ScopedPointer<CodeTokeniser> tokeniser;

    LanguageManager* getLanguageManager();

	ScrollBar& getVerticalScrollBar();

	void rebuildDiagnosticLines();

	void rebuildInplaceDebugValues();

	struct Error
	{
		
		Error(TextDocument& doc, const UriError& uri);

		Selection getSelection() const;

		static void paintLine(Line<float> l, Graphics& g, const AffineTransform& transform, Colour c);

		void paintLines(Graphics& g, const AffineTransform& transform, Colour c);

		TooltipWithArea::Data getTooltip(const AffineTransform& transform, Point<float> position);

		void rebuild();

		TextDocument& document;

		CodeDocument::Position start;
		CodeDocument::Position end;

		juce::Rectangle<float> area;
		Array<Line<float>> errorLines;

		UriError toUriError(const UriLocation& rootLocation) const
		{
			auto copy = originalError;
			copy.fillLocation(start);
			return copy;
		}

		UriError originalError;
	};

	Error* getFirstError() const
	{
		for (auto e : errors)
		{
			if (e->originalError.errorType == UriError::Error)
				return e;
		}

		return nullptr;
	}

private:

	std::map<UriError::ErrorType, RectangleList<float>> createLineHighlights() const;

	DiagnosticLines createDiagnosticLines() const;

	struct InplaceDebugValueComponent: public Component,
									   public PathFactory	
	{
		InplaceDebugValueComponent(TextEditor& parent_, const LanguageManager::InplaceDebugValue::Ptr ipv);;

		void updatePosition();

		Path createPath(const String& url) const override
		{
			Path p;
			LOAD_EPATH_IF_URL("profile", EditorIcons::profileIcon);
			LOAD_EPATH_IF_URL("graph", EditorIcons::searchIcon2);
			return p;
		}

		struct WrapperComponent: public Component,
								 public ComponentListener
		{
			static constexpr int margin = 10;

			WrapperComponent(Component* c):
			  child(c)
			{
				setVisible(true);
				addAndMakeVisible(c);
				c->addComponentListener(this);
				setSize(c->getWidth() + 2 * margin, c->getHeight() + 2 * margin);
			}

			~WrapperComponent()
			{
				getChildComponent(0)->removeComponentListener(this);
			}

			void componentMovedOrResized(Component& c, bool wasMoved, bool wasResized) override
			{
				setSize(c.getWidth() + 2 * margin, c.getHeight() + 2 * margin);
			}

			void paint(Graphics& g) override
			{
				g.fillAll(Colour(0xFF242424));
			}

			void resized() override
			{
				getChildComponent(0)->setBounds(getLocalBounds().reduced(margin));
			}

			static std::unique_ptr<Component> wrap(Component* c)
			{
				auto n = new WrapperComponent(c);

				std::unique_ptr<Component> v;
				v.reset(n);

                return v;
			}

			ScopedPointer<Component> child;
		};

		void mouseDown(const MouseEvent& e) override
		{
			if(value->info != nullptr)
			{
				if(auto c = value->info->createPopupComponent(e, this))
				{
					auto tc = TopLevelWindowWithOptionalOpenGL::findRoot(this);
					auto area = tc->getLocalArea(this, getLocalBounds());

					CallOutBox::launchAsynchronously(WrapperComponent::wrap(c), area, tc);
				}
				else
				{
					value->info->doubleClickCallback(e, this);
				}
			}
		}

		void paint(Graphics& g) override;

		Font vf;
		LanguageManager::InplaceDebugValue::Ptr value;
		TextEditor& parent;
		Path p;
	};

	struct InplaceDebugValueManager : public Timer
	{
		InplaceDebugValueManager(TextEditor& parent_) :
			parent(parent_)
		{};

		void clear()
		{
			inplaceDebugValueComponents.clear();
			currentValues.clear();
		}

		void timerCallback() override
		{
			
			parent.rebuildInplaceDebugValues();
			stopTimer();
		}

		void updatePosition()
		{
			for (auto p : inplaceDebugValueComponents)
				p->updatePosition();
		}

		void addInplaceDebugValues(LanguageManager::InplaceDebugValue::List& inplaceDebugValues);

		void push(const UriError& e);

		TextEditor& parent;

		LanguageManager::InplaceDebugValue::List currentValues;
		OwnedArray<InplaceDebugValueComponent> inplaceDebugValueComponents;
	} inplaceDebugValueManager;

    Array<int> currentTitles;
    
	ScopedPointer<LanguageManager> languageManager;

	friend class Autocomplete;

	struct LiveDiagnosticsTimer: public Timer
	{
		LiveDiagnosticsTimer(TextEditor& p) :
			parent(p)
		{};

		void timerCallback() override;
		void flushForCompletion();

		void trigger()
		{
			if(parent.shadowParseAfterDelay && diagnosticsFunction)
            {
				diagnosticsFunction(false);
                parent.tokenRebuildPending = true;
                parent.repaint();
                startTimer(1000);
            }
		}

		std::function<void(bool)> diagnosticsFunction;
		TextEditor& parent;
	} diagnosticsTimer;

    struct AutocompleteTimer: public Timer
    {
        AutocompleteTimer(TextEditor& p);

        void startAutocomplete();

        void abortAutocomplete();

        void timerCallback() override;

        TextEditor& parent;
    } autocompleteTimer;
    
	bool readOnly = false;

	void setLineBreakEnabled(bool shouldBeEnabled);

	bool expand(TextDocument::Target target);;

	bool expandBack(TextDocument::Target target, TextDocument::Direction direction);;

	bool nav(ModifierKeys mods, TextDocument::Target target, TextDocument::Direction direction);

	

	class AutofixComponent : public juce::Component,
							 public SettableTooltipClient,
							 public CodeDocument::Listener
	{
	public:
	    AutofixComponent(mcl::TextEditor& editor_, const Error& error);

		String errorMessage;
		String errorLine;

	    ~AutofixComponent()
		{
	        if (codeDoc != nullptr) {
	            codeDoc->removeListener(this);
	        }
	    }

	    void paint(juce::Graphics& g) override;
	    void resized() override;

	    void mouseEnter(const MouseEvent& e) override;
	    void mouseDown(const MouseEvent& e) override;

	    void codeDocumentTextDeleted(int startIndex, int endIndex) override
	    {
		    updatePosition();
	    }

		void codeDocumentTextInserted(const String& newText, int insertIndex) override
	    {
		    updatePosition();
	    }

		bool calculateFix();
		void updatePosition();

	private:

		String getCurrentNamespaceId() const;

	    String fixMessage;
		String correctLine;
		Selection sel;

		Path icon;

	    mcl::TextEditor& editor;
	    CodeDocument* codeDoc;
	};

	ScopedPointer<AutofixComponent> autofixButton;

	TooltipWithArea tooltipManager;
    
    ScrollbarFader sf;

	bool tokenRebuildPending = false;

	std::vector<std::pair<CodeDocument::Position, double>> heatmap;

	bool skipTextUpdate = false;
	Selection autocompleteSelection;
	ScopedPointer<Autocomplete> currentAutoComplete;
	CodeDocument& docRef;

    //==========================================================================
    
    void updateViewTransform();
    void updateSelections();

	void selectionChanged() override;
    void renderTextUsingGlyphArrangement (juce::Graphics& g);
    bool enableSyntaxHighlighting = true;
    GotoFunction gotoFunction;

	friend struct FullEditor;

    //==========================================================================
    double lastTransactionTime;
    bool tabKeyUsed = true;
    TextDocument& document;

	OwnedArray<Error> errors;

	

	Array<PopupMenuFunction> popupMenuFunctions;
	Array<PopupMenuResultFunction> popupMenuResultFunctions;

	Array<KeyPressFunction> keyPressFunctions;

    CaretComponent caret;
    GutterComponent gutter;
    HighlightComponent highlight;
	LinebreakDisplay linebreakDisplay;
	ScrollBar scrollBar;
	ScrollBar horizontalScrollBar;

    Array<Selection> tokenSelection;
    
    struct DeactivatedRange;
    
	DiffLine::List difflines;
    
    OwnedArray<DeactivatedRange> deactivatedLines;
    
	bool linebreakEnabled = true;
    float viewScaleFactor = 1.f;
	int maxLinesToShow = 0;
	bool lastInsertWasDouble = false;
	float lastGutterWidth = 0.0f;
    juce::Point<float> translation;
	bool showClosures = false;
	float xPos = 0.0f;

	bool autocompleteEnabled = true;
    bool showAutocompleteAfterDelay = false;
	bool shadowParseAfterDelay = false;
    bool showStickyLines = true;
    bool enableCmdScrollFontResize = true;
	
	Selection currentClosure[2];

	LineHighlightMode lineHighlightMode = LineHighlightMode::DiffLines;
	
	// just used in order to send a scrollbar notification
	bool scrollBarRecursion = false;

	// used for all scrolling
	bool scrollRecursion = false;
	bool includeDotInAutocomplete = false;

    StringArray multiSelection;
    
	Autocomplete::ParameterSelection::List currentParameterSelection;
	Autocomplete::ParameterSelection::Ptr currentParameter;
	CodeDocument::Position postParameterPos;

	TokenTooltipFunction tokenTooltipFunction;
	ScopedPointer<SearchBoxComponent> currentSearchBox;

	ScopedPointer<LookAndFeel> plaf;

	JUCE_DECLARE_WEAK_REFERENCEABLE(TextEditor);
};


}

