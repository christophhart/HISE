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

#if HISE_DSL_EXPERIMENTAL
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
#endif

SnexSessionEditor::SnexSessionEditor(snex::SnexSession::Ptr session_, CodeDocument& document_, const File& f) :
	session(session_),
	document(document_),
	textDocument(document),
	editor(textDocument)
{
	editor.editor.setLineHighlightMode(mcl::TextEditor::LineHighlightMode::Errors);

	jassert(session != nullptr);
	setSourceFile(f);
	editor.editor.setLiveDiagnosticsEnabled(true);
	editor.editor.setDiagnosticsFunction([this](bool afterDelay)
	{
		if (!afterDelay)
			return;

		if (auto* manager = dynamic_cast<snex::debug::SnexLanguageManager*>(
			editor.editor.getLanguageManager()))
		{
			auto base = editor.editor.getTextDocument().getBaseLocation();

			auto report = Diagnostics::createReport({ document.getAllContent(),
				base, session->getNumChannels() });

			manager->diagnosticTree = report->rootScope;

			session->checkRealtimeSafety(report);

			Diagnostics::Checks::Ptr mt(new Diagnostics::Checks::MethodTouchedCheck("core::peak::processFrame", { "core::peak::prepare" }, Diagnostics::Checks::Scope::Root));

			Diagnostics::performDiagnostics(report, { mt });

			session->errorProvider.clearUriErrors(UriError::SourceType::Diagnostics);

			for (auto e : report->errors)
			{
				session->errorProvider.logUriError(UriError::SourceType::Diagnostics, e);
			}
		}
	});

	editor.editor.addKeyPressFunction([this](const KeyPress& k)
	{
		if (TopLevelWindowWithKeyMappings::matches(&getEditor(), k, TextEditorShortcuts::breakpoint_step_into))
		{
			session->resumeExecution(UriBreakpoint::Owner::NextBreakpointAction::StepInto);
			return true;
		}
		if (TopLevelWindowWithKeyMappings::matches(&getEditor(), k, TextEditorShortcuts::breakpoint_step_out))
		{
			session->resumeExecution(UriBreakpoint::Owner::NextBreakpointAction::StepOut);
			return true;
		}
		if (TopLevelWindowWithKeyMappings::matches(&getEditor(), k, TextEditorShortcuts::breakpoint_step_resume))
		{
			session->resumeExecution(UriBreakpoint::Owner::NextBreakpointAction::Resume);
			return true;
		}
		if (TopLevelWindowWithKeyMappings::matches(&getEditor(), k, TextEditorShortcuts::breakpoint_step_over))
		{
			session->resumeExecution(UriBreakpoint::Owner::NextBreakpointAction::StepOver);
			return true;
		}
		if (TopLevelWindowWithKeyMappings::matches(&getEditor(), k, TextEditorShortcuts::breakpoint_resume))
		{
			session->resumeExecution(UriBreakpoint::Owner::NextBreakpointAction::Resume);
			return true;
		}

		return false;
	});

	session->errorProvider.addListener(this, true);
	

	auto& codeEditor = editor.editor;
	codeEditor.setPopupLookAndFeel(new PopupLookAndFeel());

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
	scheme.set("Deactivated", Colour(0xFF777777));
	codeEditor.colourScheme = scheme;
	codeEditor.setShowNavigation(false);
	codeEditor.getGutterComponent().setOwner(session.get());
	codeEditor.setEnableBreakpoint(session->isUsingInterpreter());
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

	interpreterButton.onClick = [this]()
	{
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
		

	fileButton.setLookAndFeel(nullptr);
	interpreterButton.setLookAndFeel(nullptr);
	compileButton.setLookAndFeel(nullptr);
}

void SnexSessionEditor::setSourceFile(const File& file)
{
	editedFile = file;
#if HISE_DSL_EXPERIMENTAL
	diffHighlighter.reset();
	if (file.hasFileExtension(".snex"))
		diffHighlighter = std::make_unique<DiffHighlighter>(editor.editor, document,
			file.existsAsFile() ? file.loadFileAsString() : document.getAllContent());
	else
		editor.editor.setLineHighlightMode(mcl::TextEditor::LineHighlightMode::Errors);
#endif
	hise::UriLocation location;
	location.processorId = session->getUriProcessorId();
	location.uri = file.existsAsFile() ? file.getFullPathName() : String("UnsavedTest.h");
	editor.editor.getTextDocument().setBaseLocation(location);

	if (auto* manager = dynamic_cast<snex::debug::SnexLanguageManager*>(editor.editor.getLanguageManager()))
	{
		manager->scopeTree = nullptr;
		manager->diagnosticTree = nullptr;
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
		manager->diagnosticTree = snex::Diagnostics::buildDiagnosticTree({ document.getAllContent(),
			location, session->getNumChannels() });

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

void SnexSessionEditor::compile()
{
	const auto snapshot = document.getAllContent();
	const bool saved = session->getCodeProvider().saveCode(snapshot);
#if HISE_DSL_EXPERIMENTAL
	if (saved && diffHighlighter)
	{
		diffHighlighter->baseline = snapshot;
		diffHighlighter->refresh();
	}
#else
	ignoreUnused(saved);
#endif
	if (onCompileRequested)
		onCompileRequested(snapshot);
}

bool SnexSessionEditor::keyPressed(const KeyPress& key)
{
	if (key.getKeyCode() == KeyPress::F5Key && !key.getModifiers().isShiftDown())
	{
		compile();
		return true;
	}

	return false;
}

void SnexSessionEditor::onBackendSelection(bool useInterpreter)
{
	SafeAsyncCall::callAsyncIfNotOnMessageThread<SnexSessionEditor>(*this,
		[useInterpreter](SnexSessionEditor& e)
		{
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
#if HISE_DSL_EXPERIMENTAL
			if (sessionEditor.diffHighlighter && error.errorType == UriError::Error)
				text.setLineHighlightMode(mcl::TextEditor::LineHighlightMode::Errors);
#endif
		}
	});
}

void SnexSessionEditor::onClear(UriErrorLogger::SourceType sourceType)
{
	SafeAsyncCall::callAsyncIfNotOnMessageThread<SnexSessionEditor>(*this,
		[sourceType](SnexSessionEditor& sessionEditor)
		{
			sessionEditor.editor.editor.clearWarningsAndErrors(sourceType);
#if HISE_DSL_EXPERIMENTAL
			if (sessionEditor.diffHighlighter) sessionEditor.diffHighlighter->refresh();
#endif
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
	text << " : " << session->getBaseLocation().uri;
	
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

	callstackSelector.setBounds(bottom.removeFromLeft(200));

	editor.setBounds(area);
}

} // namespace ui
} // namespace snex