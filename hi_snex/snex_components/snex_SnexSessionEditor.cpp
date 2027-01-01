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
namespace ui {


void SnexSessionEditor::ButtonLaf::drawButtonBackground(Graphics& g, Button& b, const Colour&,
	bool over, bool down)
{
	float alpha = 0.0f;

	if (over)
		alpha += 0.2f;
	if (down)
		alpha += 0.2f;
	if (b.getToggleState())
	{
		g.setColour(Colours::white.withAlpha(0.5f));
		g.fillRoundedRectangle(b.getLocalBounds().toFloat(), 3.0f);
	}

	g.setColour(Colours::white.withAlpha(alpha));
	g.fillRoundedRectangle(b.getLocalBounds().toFloat(), 3.0f);
}

void SnexSessionEditor::ButtonLaf::drawButtonText(Graphics& g, TextButton& b, bool, bool)
{
	g.setColour((b.getToggleState() ? Colours::black : Colours::white).withAlpha(0.8f));
	g.setFont(GLOBAL_BOLD_FONT());
	g.drawText(b.getButtonText(), b.getLocalBounds().toFloat(), Justification::centred);
}

struct SnexSessionEditor::DiffHighlighter : public mcl::CoallescatedCodeDocumentListener, private juce::Timer
{
	DiffHighlighter(mcl::TextEditor& editor_, CodeDocument& doc, const String& saved) :
		CoallescatedCodeDocumentListener(doc), editor(editor_), baseline(saved)
	{
		refresh();
	}

	void codeChanged(bool, int, int) override { startTimer(100); }
	void timerCallback() override { refresh(); }

	void refresh()
	{
		stopTimer();
		// DiffLines and Errors are exclusive modes. Keep compilation errors visible.
		const auto text = lambdaDoc.getAllContent();
		if (text == baseline || editor.getFirstError() != nullptr)
		{
			editor.setDiffLines({});
			editor.setLineHighlightMode(mcl::TextEditor::LineHighlightMode::Errors);
			return;
		}

		LineDiff::HashedDiff diff(StringArray::fromLines(baseline), StringArray::fromLines(text));
		editor.setDiffLines(LineDiff::Change::createChangeMap(diff.createHunks()));
		editor.rebuildDiagnosticLines();
	}

	mcl::TextEditor& editor;
	String baseline;
};

#if USE_BACKEND && HISE_INCLUDE_GRAPH_PREPROCESSOR
struct SnexTokenHelp final : public mcl::TooltipWithArea::ComponentWithData
{
	explicit SnexTokenHelp(const mcl::TooltipWithArea::Data& d) : ComponentWithData(d)
	{
		addAndMakeVisible(display);
		display.backgroundColour = Colour(0xFF333333);
		display.setSize(420, 100);
		display.setResizeToFit(true);
		display.setText(d.text);
		display.setSize(420, jmin(320, display.getHeight()));
		setSize(display.getWidth(), display.getHeight());
	}

	SimpleMarkdownDisplay display;
	JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SnexTokenHelp);
};

mcl::TokenCollection::TokenPtr SnexSessionEditor::tokenAt(const CodeDocument::Position& pos)
{
	auto* manager = dynamic_cast<debug::SnexLanguageManager*>(editor.editor.getLanguageManager());
	if (!manager || !editor.editor.tokenCollection) return {};

	const int row = pos.getLineNumber();
	const int index = pos.getPosition();
	auto& graph = manager->graphCompletion;
	auto context = graph.parse(document.getAllContent(), document.getLine(row),
	                           index - pos.getIndexInLine(), index, true);
	if (context.isComment || context.input.isEmpty()) return {};

	auto end = CodeDocument::Position(document, row, context.replacementRange.getEnd());
	auto cursor = manager->createUriLocation(end);
	for (auto* token : editor.editor.tokenCollection->getTokens(cursor, context.previousExpression))
		if (token->tokenContent == context.input && (graph.active() ||
		    token->matches(context.input, context.previousExpression, row))) return token;
	return {};
}

bool SnexSessionEditor::gotoToken(const UriLocation& cursor)
{
	auto token = tokenAt(CodeDocument::Position(document, cursor.charIndex));
	if (!token || token->location.uri.isEmpty()) return false;
	auto target = token->location;
	target.processorId = cursor.processorId;
	auto* manager = dynamic_cast<debug::SnexLanguageManager*>(editor.editor.getLanguageManager());
	if (!manager || !manager->diagnosticReport) return false;
	// Graph declarations carry original character offsets; line fields can still refer to the block.
	if (manager->graphCompletion.active() && target.charIndex >= 0) target.line = target.col = -1;
	else if (target.line > 0) target.col = jmax(1, target.col);
	const auto& source = manager->diagnosticReport->source;
	if (!File::isAbsolutePath(target.uri) && target.uri != cursor.uri)
	{
		auto provider = source.sourceLibraries;
		auto libraries = provider ? provider->getOrCreate() : jit::SourceLibraries::Ptr();
		if (!libraries) return false;
		target.uri = libraries->resolvePath(target.uri);
	}
	if (target.uri == cursor.uri) return editor.editor.gotoLocation(target);
	if (!openDefinition || !File::isAbsolutePath(target.uri) || !File(target.uri).existsAsFile()) return false;
	return openDefinition(target, token->declarationContext.isEmpty() ? source.libraryOwner : token->declarationContext);
}

jit::Diagnostics::Source SnexSessionEditor::getLibrarySource()
{
	auto* manager = dynamic_cast<debug::SnexLanguageManager*>(editor.editor.getLanguageManager());
	if (!manager || !manager->diagnosticReport) return {};
	auto source = manager->diagnosticReport->source;
	if (source.libraryOwner.isNotEmpty() && source.libraryOwner != source.baseLocation.uri)
	{
		auto libraries = source.sourceLibraries->getOrCreate();
		auto code = libraries->read(libraries->libraryRoot(source.libraryOwner));
		if (!code) return {};
		source.baseLocation.uri = source.libraryOwner;
		source.code = *code;
	}
	return source;
}

String SnexSessionEditor::updatePlacements(const StringArray& ids)
{
	auto selected = placements[placementSelector.getSelectedId() - 2];
	if (ids != placements)
	{
		placements = ids;
		placementSelector.clear(dontSendNotification);
		placementSelector.addItem("All instances", 1);
		for (int i = 0; i < ids.size(); ++i)
			placementSelector.addItem("@" + ids[i], i + 2);
		if (ids.size() < 2 || !ids.contains(selected)) selected.clear();
		placementSelector.setSelectedId(selected.isEmpty() ? 1 : ids.indexOf(selected) + 2, dontSendNotification);
		placementSelector.setVisible(ids.size() > 1);
		resized();
		repaint();
	}
	return selected;
}

void SnexSessionEditor::updateProbeRows(const std::map<int, String>& rows)
{
	if (probeRows == rows) return;
	auto* manager = dynamic_cast<debug::SnexLanguageManager*>(editor.editor.getLanguageManager());
	if (!manager) return;
	probeRows = rows;
	if (!manager->probeLog) manager->probeLog = std::make_unique<SnexSession::SnexErrorLogger>(*session);
	auto& log = *manager->probeLog;
	log.clearUriErrors(UriError::Log, dontSendNotification);
	for (const auto& row : rows)
	{
		auto e = UriError::info(row.second);
		e.fillLocation(manager->baseLocation);
		e.line = row.first;
		log.logUriError(UriError::Log, e, dontSendNotification);
	}
	editor.editor.rebuildInplaceDebugValues();
}

void SnexSessionEditor::setLibraryOwner(const String& owner)
{
	if (owner.isEmpty() || libraryOwner == owner || !libraryOwners.contains(owner)) return;
	libraryOwner = owner;
	ownerSelector.setSelectedItemIndex(libraryOwners.indexOf(owner), dontSendNotification);
	refreshDiagnostics();
}
#endif

jit::Diagnostics::Report::Ptr SnexSessionEditor::analyse()
{
	auto base = textDocument.getBaseLocation();
	Diagnostics::Source input { document.getAllContent(), base, session->getNumChannels() };
#if HISE_INCLUDE_GRAPH_PREPROCESSOR
	input.sourceLibraries = session->getSourceLibraries();
#if USE_BACKEND
	input.libraryOwner = libraryOwner;
#endif
#endif
	auto report = Diagnostics::createReport(input);
#if USE_BACKEND && HISE_INCLUDE_GRAPH_PREPROCESSOR
	if (editedFile.hasFileExtension("snex") && !libraryOwners.isEmpty() &&
	    report->source.libraryOwner.isNotEmpty() && report->source.sourceLibraries)
	{
		// A previously ambiguous private file may have gained or lost owners on disk.
		if (auto libraries = report->source.sourceLibraries->getOrCreate())
			report->libraryOwners = libraries->getOwners(report->source.baseLocation.uri);
	}
	if (report->libraryOwners != libraryOwners || libraryOwner != report->source.libraryOwner)
	{
		libraryOwner = report->source.libraryOwner;
		libraryOwners = report->libraryOwners;
		ownerSelector.clear(dontSendNotification);
		ownerSelector.addItemList(libraryOwners, 1);
		ownerSelector.setSelectedItemIndex(libraryOwners.indexOf(libraryOwner), dontSendNotification);
		ownerSelector.setVisible(libraryOwners.size() > 1);
	}
#endif
	return report;
}

SnexSessionEditor::SnexSessionEditor(snex::SnexSession::Ptr session_, CodeDocument& document_, const File& f) :
	session(session_),
	document(document_),
	textDocument(document),
	editor(textDocument)
{
	editor.editor.setLineHighlightMode(mcl::TextEditor::LineHighlightMode::Errors);

	jassert(session != nullptr);
#if USE_BACKEND && HISE_INCLUDE_GRAPH_PREPROCESSOR
	addChildComponent(placementSelector);
	placementSelector.setLookAndFeel(&laf);
	GlobalHiseLookAndFeel::setDefaultColours(placementSelector);
	placementSelector.setTooltip("Filter breakpoints and live cable values by graph instance");
	addChildComponent(ownerSelector);
	ownerSelector.setTextWhenNothingSelected("Choose library release...");
	ownerSelector.onChange = [this] { setLibraryOwner(libraryOwners[ownerSelector.getSelectedItemIndex()]); };
	editor.editor.languageTooltip = [this](const CodeDocument::Position& pos)
	{
		mcl::TooltipWithArea::Data data;
		// Resolve on the tooltip timer, not on every pixel of mouse movement.
		const int index = pos.getPosition();
		data.id = "snex" + String(index);
		data.customComponentFunction = [weak = SafePointer<SnexSessionEditor>(this), index]
			(mcl::TooltipWithArea::Data d) -> mcl::TooltipWithArea::ComponentWithData*
		{
			if (!weak) return nullptr;
			auto* manager = dynamic_cast<debug::SnexLanguageManager*>(weak->editor.editor.getLanguageManager());
			if (manager && manager->diagnosticReport)
			{
				d.text = manager->diagnosticReport->testHelpAt(index).second;
				if (d.text.isNotEmpty()) return new SnexTokenHelp(d);
			}
			auto token = weak->tokenAt(CodeDocument::Position(weak->document, index));
			if (!token || token->markdownDescription.isEmpty()) return nullptr;
			d.text = token->markdownDescription;
			return new SnexTokenHelp(d);
		};
		return data;
	};
	editor.editor.setGotoFunction([this](const UriLocation::WithExpression& e) { return gotoToken(e.second); });
#endif
	setSourceFile(f);
	editor.editor.setLiveDiagnosticsEnabled(true);
	editor.editor.setDiagnosticsFunction([this](bool afterDelay)
	{
		if (afterDelay) refreshDiagnostics();
	});

#if USE_BACKEND
	if (session->getSessionType() != SessionType::DebugInstance)
#endif
		editor.editor.addKeyPressFunction([this](const KeyPress& key) { return handleDebugKeyPress(key); });

	session->errorProvider.addListener(this, true);
	

	auto& codeEditor = editor.editor;
	codeEditor.setPopupLookAndFeel(new PopupLookAndFeel());

	codeEditor.colourScheme = debug::SnexLanguageManager::createColourScheme();
	codeEditor.setShowNavigation(false);
	codeEditor.getGutterComponent().setOwner(session.get());
#if USE_BACKEND
	codeEditor.setEnableBreakpoint(session->getSessionType() != SessionType::ScriptnodeGraph &&
	                               session->isUsingInterpreter());
#else
	codeEditor.setEnableBreakpoint(session->isUsingInterpreter());
#endif
	session->addUriBreakpointListener(this);

	addAndMakeVisible(editor);
	addAndMakeVisible(fileButton);
	addAndMakeVisible(compileButton);
	addAndMakeVisible(interpreterButton);
	addAndMakeVisible(callstackSelector);
	callstackSelector.setVisible(false);

	callstackSelector.setLookAndFeel(&laf);
	GlobalHiseLookAndFeel::setDefaultColours(callstackSelector);
	callstackSelector.setColour(HiseColourScheme::ComponentOutlineColourId, Colours::transparentBlack);

	fileButton.setLookAndFeel(&buttonLaf);
	interpreterButton.setLookAndFeel(&buttonLaf);
	compileButton.setLookAndFeel(&buttonLaf);
	interpreterButton.setToggleModeWithColourChange(true);
	interpreterButton.setToggleStateAndUpdateIcon(session->isUsingInterpreter(), true);
	fileButton.onClick = [this]() { if (onSelectFile) onSelectFile(); };
	compileButton.onClick = [this]() { compile(); };
#if USE_BACKEND && HISE_INCLUDE_GRAPH_PREPROCESSOR
	if (f.getFullPathName().replaceCharacter('\\', '/').contains("/DspNetworks/Libraries/"))
	{
		compileButton.setButtonText("Save");
		interpreterButton.setEnabled(false);
		fileButton.setEnabled(false);
	}
#endif

#if USE_BACKEND
	if (session->getSessionType() == SessionType::DebugInstance)
	{
		editor.setReadOnly(true);
		// The instance snapshot never changes, so publish its inactive ranges once on load.
		jit::Preprocessor pp(document.getAllContent());
		codeEditor.setDeactivatedLines(pp.getDeactivatedLines());
		compileButton.setEnabled(false);
		fileButton.setEnabled(false);
	}
	if (session->getSessionType() == SessionType::ScriptnodeGraph)
		interpreterButton.setTooltip("Recompile with debuggable graph instances");
#endif
	interpreterButton.onClick = [this]()
	{
#if USE_BACKEND
		if (session->getSessionType() == SessionType::ScriptnodeGraph)
		{
			// The parent has no DSP callbacks. Save and rebuild via the same path as F5.
			session->setUseInterpreter(interpreterButton.getToggleState());
			compile();
			return;
		}
#endif
		if (auto th = session->getThreadRunner())
			th->toggleBackend(session.get(), interpreterButton.getToggleState() ? "interpreter" : "jit");
		else
			jassertfalse;
	};

	session->addBackendSelectionListener(this);

	callstackSelector.addListener(this);

	setWantsKeyboardFocus(true);
	setSize(1024, 768);
}

void SnexSessionEditor::refreshDiagnostics()
{
	auto* manager = dynamic_cast<debug::SnexLanguageManager*>(editor.editor.getLanguageManager());
	if (!manager) return;
	auto report = analyse();
	manager->setReport(report);
	session->checkRealtimeSafety(report);

	Diagnostics::Checks::Ptr mt(new Diagnostics::Checks::MethodTouchedCheck(
		"core::peak::processFrame", { "core::peak::prepare" }, Diagnostics::Checks::Scope::Root));
	Diagnostics::performDiagnostics(report, { mt });

	session->errorProvider.clearUriErrors(UriError::SourceType::Diagnostics);
	for (auto e : report->errors)
		session->errorProvider.logUriError(UriError::SourceType::Diagnostics, e);
	for (auto e : report->documentationWarnings)
		session->errorProvider.logUriError(UriError::SourceType::Diagnostics, e);
}

SnexSessionEditor::~SnexSessionEditor()
{
	editor.editor.setDiagnosticsFunction({});
	if (session != nullptr)
	{
		editor.editor.getGutterComponent().setOwner(nullptr);
		session->removeUriBreakpointListener(this);
		session->errorProvider.removeListener(this);
		session->removeBackendSelectionListener(this);
	}
		

#if USE_BACKEND && HISE_INCLUDE_GRAPH_PREPROCESSOR
	placementSelector.setLookAndFeel(nullptr);
#endif
	fileButton.setLookAndFeel(nullptr);
	interpreterButton.setLookAndFeel(nullptr);
	compileButton.setLookAndFeel(nullptr);
}

void SnexSessionEditor::setSourceFile(const File& file)
{
	editedFile = file;
#if USE_BACKEND && HISE_INCLUDE_GRAPH_PREPROCESSOR
	libraryOwner.clear();
	libraryOwners.clear();
	ownerSelector.setVisible(false);
#endif
	diffHighlighter.reset();
	if (file.hasFileExtension(".snex"))
		diffHighlighter = std::make_unique<DiffHighlighter>(editor.editor, document,
			file.existsAsFile() ? file.loadFileAsString() : document.getAllContent());
	else
		editor.editor.setLineHighlightMode(mcl::TextEditor::LineHighlightMode::Errors);
	hise::UriLocation location;
	location.processorId = session->getUriProcessorId();
	location.uri = file.existsAsFile() ? file.getFullPathName() : String("UnsavedTest.h");
#if USE_BACKEND
	if (session->getSessionType() == SessionType::DebugInstance) location = session->getBaseLocation();
#endif
	editor.editor.getTextDocument().setBaseLocation(location);

	if (auto* manager = dynamic_cast<snex::debug::SnexLanguageManager*>(editor.editor.getLanguageManager()))
	{
		manager->scopeTree = nullptr;
		manager->setReport(nullptr);
		manager->baseLocation = location;
	}
	else
	{
		auto manager2 = new snex::debug::SnexLanguageManager(document, session->getGlobalScope());
		manager2->baseLocation = location;
		editor.editor.setLanguageManager(manager2);
	}

	// Loading a file does not go through the editor's keystroke debounce.
	if (auto* manager = dynamic_cast<snex::debug::SnexLanguageManager*>(
		editor.editor.getLanguageManager()))
	{
		manager->setReport(analyse());
	}

	editor.setCurrentBreakline(UriError::ok());
	fileButton.setTooltip(file.existsAsFile() ? file.getFileName() : "Load test file");
}

void SnexSessionEditor::updateCallstackSelector(const UriError& e)
{
	callstack.clear();

	callstack = e.callstack;

	callstackSelector.clear(dontSendNotification);

	callstackSelector.setVisible(!e.wasOk() && !callstack.empty());

	for (int i = callstack.size(); i > 0; i--)
	{
		auto cs = callstack[i - 1];
		callstackSelector.addItem(cs.first + ": " + cs.second.toLocationString(UriLocation::UriFormat::Compact), i);
	}

	callstackSelector.setSelectedId(callstack.size(), dontSendNotification);
}

void SnexSessionEditor::compile(bool fromF5)
{
#if USE_BACKEND
	if (session->getSessionType() == SessionType::DebugInstance) return;
#endif
	const auto snapshot = document.getAllContent();
	const bool saved = session->getCodeProvider().saveCode(snapshot);
	if (saved && diffHighlighter)
	{
		diffHighlighter->baseline = snapshot;
		diffHighlighter->refresh();
	}
	if (onCompileRequested)
		onCompileRequested(snapshot, fromF5);
}

bool SnexSessionEditor::handleDebugKeyPress(const KeyPress& key)
{
	using Action = UriBreakpoint::Owner::NextBreakpointAction;
	using Keys = TopLevelWindowWithKeyMappings;
	Action action;
	if (Keys::matches(&editor, key, TextEditorShortcuts::breakpoint_step_into))
		action = Action::StepInto;
	else if (Keys::matches(&editor, key, TextEditorShortcuts::breakpoint_step_out))
		action = Action::StepOut;
	else if (Keys::matches(&editor, key, TextEditorShortcuts::breakpoint_step_resume))
		action = Action::Resume;
	else if (Keys::matches(&editor, key, TextEditorShortcuts::breakpoint_step_over))
		action = Action::StepOver;
	else if (Keys::matches(&editor, key, TextEditorShortcuts::breakpoint_resume))
		action = Action::Resume;
	else
		return false;

	if (!session->getThreadRunner(false)) return false;
	session->resumeExecution(action);
	return true;
}

bool SnexSessionEditor::keyPressed(const KeyPress& key)
{
#if USE_BACKEND
	// Read-only editors pass shortcuts to the parent instead of invoking key callbacks.
	if (session->getSessionType() == SessionType::DebugInstance && handleDebugKeyPress(key)) return true;
#endif
	if (key.getKeyCode() == KeyPress::F5Key && !key.getModifiers().isShiftDown())
	{
		compile(true);
		return true;
	}

	return false;
}

void SnexSessionEditor::onBackendSelection(bool useInterpreter)
{
	SafeAsyncCall::callAsyncIfNotOnMessageThread<SnexSessionEditor>(*this,
		[useInterpreter](SnexSessionEditor& e)
		{
#if USE_BACKEND
			if (e.session->getSessionType() == SessionType::ScriptnodeGraph)
			{
				e.interpreterButton.setToggleStateAndUpdateIcon(useInterpreter, true);
				return;
			}
#endif
			if (!useInterpreter)
			{
				e.session->clearBreakpoints(sendNotificationAsync);
				e.session->resumeExecution(UriBreakpoint::NextBreakpointAction::Resume);
			}

			e.editor.editor.setEnableBreakpoint(useInterpreter);
			e.interpreterButton.setToggleStateAndUpdateIcon(useInterpreter, true);
		});
}

bool SnexSessionEditor::matchesUriLocation(const UriLocation& location) const
{
	return editor.editor.matchesUriLocation(location);
}

void SnexSessionEditor::comboBoxChanged(ComboBox* cb)
{
	auto idx = cb->getSelectedId() - 1;
	if (isPositiveAndBelow(idx, callstack.size()))
	{
		auto loc = callstack[idx].second;
		editor.editor.gotoLocation(loc);
	}
}

void SnexSessionEditor::onUriBreakpointEvent(const UriBreakpoint&, const UriError& event)
{
	SafeAsyncCall::callAsyncIfNotOnMessageThread<SnexSessionEditor>(*this,
	[event](SnexSessionEditor& sessionEditor)
	{
		sessionEditor.updateCallstackSelector(event);
		sessionEditor.resized();
		sessionEditor.repaint();
		sessionEditor.editor.setCurrentBreakline(event);
	});
}

void SnexSessionEditor::onLocationTree(UriLocationTree::Ptr tree)
{
	SafeAsyncCall::callAsyncIfNotOnMessageThread<SnexSessionEditor>(*this,
		[tree](SnexSessionEditor& sessionEditor)
		{
			if (auto* manager = dynamic_cast<snex::debug::SnexLanguageManager*>(
				sessionEditor.editor.editor.getLanguageManager()))
			{
				if (tree == nullptr || tree->sameUriAndProcessorId(
					sessionEditor.editor.editor.getTextDocument().getBaseLocation()))
					manager->scopeTree = tree;
			}
		});
}

void SnexSessionEditor::onError(const UriError& error, int numOccurrences)
{
	if (numOccurrences != 1)
		return;

	SafeAsyncCall::callAsyncIfNotOnMessageThread<SnexSessionEditor>(*this,
	[error](SnexSessionEditor& sessionEditor)
	{
		auto& text = sessionEditor.editor.editor;
		if (text.matchesUriLocation(error))
		{
			text.addUriError(error);
			if (sessionEditor.diffHighlighter && error.errorType == UriError::Error)
				text.setLineHighlightMode(mcl::TextEditor::LineHighlightMode::Errors);
		}
	});
}

void SnexSessionEditor::onClear(UriErrorLogger::SourceType sourceType)
{
	SafeAsyncCall::callAsyncIfNotOnMessageThread<SnexSessionEditor>(*this,
		[sourceType](SnexSessionEditor& sessionEditor)
		{
			sessionEditor.editor.editor.clearWarningsAndErrors(sourceType);
			if (sessionEditor.diffHighlighter) sessionEditor.diffHighlighter->refresh();
		});
}

void SnexSessionEditor::paint(Graphics& g)
{
	g.fillAll(Colour(0xFF1D1D1D));
	auto bounds = getLocalBounds();

	auto topbar = bounds.removeFromTop(24);

	GlobalHiseLookAndFeel::drawFake3D(g, topbar);
	GlobalHiseLookAndFeel::drawFake3D(g, bounds.removeFromBottom(24));

	topbar.removeFromLeft(fileButton.getRight() + 10);
	g.setColour(Colours::white.withAlpha(0.3f));
	g.setFont(GLOBAL_MONOSPACE_FONT());

	String text;
	text << session->getBaseLocation().processorId;
#if USE_BACKEND
	if (session->displayName.isNotEmpty()) text << " : " << session->displayName;
	else
#endif
		text << " : " << session->getBaseLocation().uri;
	
#if USE_BACKEND && HISE_INCLUDE_GRAPH_PREPROCESSOR
	if (placementSelector.isVisible()) topbar.setRight(placementSelector.getX() - 4);
#endif
	g.drawText(text, topbar.toFloat(), Justification::left);
}

void SnexSessionEditor::resized()
{
	auto area = getLocalBounds();
	auto top = area.removeFromTop(24);
	auto bottom = area.removeFromBottom(24);

	interpreterButton.setBounds(top.removeFromLeft(24).reduced(2));
	fileButton.setBounds(top.removeFromLeft(50));
	
	compileButton.setBounds(bottom.removeFromRight(128));

#if USE_BACKEND && HISE_INCLUDE_GRAPH_PREPROCESSOR
	placementSelector.setBounds(top.removeFromRight(jmin(200, top.getWidth() / 2)));
	ownerSelector.setBounds(callstackSelector.isVisible() ? bottom.withTrimmedLeft(200) : bottom);
#endif
	callstackSelector.setBounds(bottom.removeFromLeft(200));

	editor.setBounds(area);
}

} // namespace ui
} // namespace snex