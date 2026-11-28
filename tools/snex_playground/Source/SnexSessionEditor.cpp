#include "SnexSessionEditor.h"

using namespace juce;
using namespace hise;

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

SnexSessionEditor::SnexSessionEditor(snex::SnexSession::Ptr session_, CodeDocument& document_) :
	session(session_),
	document(document_),
	textDocument(document),
	editor(textDocument)
{
	jassert(session != nullptr);
	setSourceFile({});
	editor.editor.setLiveDiagnosticsEnabled(true);
	editor.editor.setDiagnosticsFunction([this](bool afterDelay)
	{
		if (!afterDelay)
			return;

		if (auto* manager = dynamic_cast<snex::debug::SnexLanguageManager*>(
			editor.editor.getLanguageManager()))
		{
			auto base = editor.editor.getTextDocument().getBaseLocation();
			manager->diagnosticTree = snex::jit::buildDiagnosticTree(document.getAllContent(),
				base, session->getNumChannels());
		}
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

	callstackSelector.setLookAndFeel(&laf);
	GlobalHiseLookAndFeel::setDefaultColours(callstackSelector);
	callstackSelector.setColour(HiseColourScheme::ComponentOutlineColourId, Colours::transparentBlack);

	fileButton.setLookAndFeel(&buttonLaf);
	interpreterButton.setLookAndFeel(&buttonLaf);
	compileButton.setLookAndFeel(&buttonLaf);
	interpreterButton.setToggleModeWithColourChange(true);
	interpreterButton.setToggleState(session->isUsingInterpreter(), dontSendNotification);
	fileButton.onClick = [this]() { if (onSelectFile) onSelectFile(); };
	compileButton.onClick = [this]() { compile(); };

	interpreterButton.onClick = [this]()
	{
		if (session != nullptr)
			session->setUseInterpreter(interpreterButton.getToggleState());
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
		manager->diagnosticTree = snex::jit::buildDiagnosticTree(document.getAllContent(),
			location, session->getNumChannels());

	editor.setCurrentBreakline(UriError::ok());
	fileButton.setTooltip(file.existsAsFile() ? file.getFileName() : "Load test file");
}

void SnexSessionEditor::updateCallstackSelector(const UriError& e)
{
	callstack.clear();

	callstack = e.callstack;

	callstackSelector.clear(dontSendNotification);

	callstackSelector.setVisible(!e.wasOk());

	for (int i = callstack.size(); i > 0; i--)
	{
		auto cs = callstack[i - 1];
		callstackSelector.addItem(cs.first + ": " + cs.second.toLocationString(UriLocation::UriFormat::Compact), i);
	}

	callstackSelector.setSelectedId(callstack.size(), dontSendNotification);
}

void SnexSessionEditor::compile()
{
	if (onCompileRequested)
		onCompileRequested(document.getAllContent());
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
	editor.editor.setEnableBreakpoint(useInterpreter);
	interpreterButton.setToggleStateAndUpdateIcon(useInterpreter, true);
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
		if (sessionEditor.editor.editor.matchesUriLocation(error))
			sessionEditor.editor.editor.addUriError(error);
	});
}

void SnexSessionEditor::onClear(UriErrorLogger::SourceType sourceType)
{
	SafeAsyncCall::callAsyncIfNotOnMessageThread<SnexSessionEditor>(*this,
		[sourceType](SnexSessionEditor& sessionEditor)
		{
			sessionEditor.editor.editor.clearWarningsAndErrors(sourceType);
		});
}

void SnexSessionEditor::paint(Graphics& g)
{
	g.fillAll(Colour(0xFF1D1D1D));
	auto bounds = getLocalBounds();
	GlobalHiseLookAndFeel::drawFake3D(g, bounds.removeFromTop(24));
	GlobalHiseLookAndFeel::drawFake3D(g, bounds.removeFromBottom(24));
}

void SnexSessionEditor::resized()
{
	auto area = getLocalBounds();
	auto top = area.removeFromTop(24);
	auto bottom = area.removeFromBottom(24);

	fileButton.setBounds(top.removeFromLeft(50));
	interpreterButton.setBounds(top.removeFromRight(24).reduced(2));
	compileButton.setBounds(bottom.removeFromRight(128));

	callstackSelector.setBounds(bottom.removeFromLeft(200));

	editor.setBounds(area);
}
