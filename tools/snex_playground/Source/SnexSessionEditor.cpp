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
	session->addListener(this, true);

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

	console.setColour(CodeEditorComponent::lineNumberBackgroundId, Colour(0xFF555555));
	console.setFont(GLOBAL_MONOSPACE_FONT());
	console.setColour(CodeEditorComponent::backgroundColourId, Colour(0x22000000));
	console.setColour(CodeEditorComponent::lineNumberTextId, Colours::white);
	console.setColour(CodeEditorComponent::defaultTextColourId, Colour(0xFFBBBBBB));
	console.setColour(CaretComponent::caretColourId, Colours::white);
	console.setOpaque(false);
	console.setReadOnly(true);
	console.setLineNumbersShown(false);

	resultLabel.setFont(GLOBAL_MONOSPACE_FONT());
	resultLabel.setColour(Label::backgroundColourId, Colour(0x22444444));
	resultLabel.setColour(Label::textColourId, Colours::white);
	consoleHeader.setText("Console", dontSendNotification);
	consoleHeader.setFont(GLOBAL_BOLD_FONT());
	consoleHeader.setColour(Label::textColourId, Colours::white.withAlpha(0.8f));

	addAndMakeVisible(editor);
	addAndMakeVisible(console);
	addAndMakeVisible(consoleHeader);
	addAndMakeVisible(fileButton);
	addAndMakeVisible(showConsole);
	addAndMakeVisible(compileButton);
	addAndMakeVisible(interpreterButton);
	addAndMakeVisible(resultLabel);

	fileButton.setLookAndFeel(&buttonLaf);
	showConsole.setLookAndFeel(&buttonLaf);
	interpreterButton.setLookAndFeel(&buttonLaf);
	compileButton.setLookAndFeel(&buttonLaf);
	showConsole.setToggleModeWithColourChange(true);
	interpreterButton.setToggleModeWithColourChange(true);
	interpreterButton.setToggleState(session->isUsingInterpreter(), dontSendNotification);
	console.setVisible(false);
	consoleHeader.setVisible(false);
	fileButton.onClick = [this]() { if (onSelectFile) onSelectFile(); };
	compileButton.onClick = [this]() { compile(); };
	showConsole.onClick = [this]()
	{
		console.setVisible(showConsole.getToggleState());
		consoleHeader.setVisible(showConsole.getToggleState());
		resized();
	};
	interpreterButton.onClick = [this]()
	{
		if (session != nullptr)
			session->setUseInterpreter(interpreterButton.getToggleState());
	};

	setWantsKeyboardFocus(true);
	setSize(1024, 768);
}

SnexSessionEditor::~SnexSessionEditor()
{
	if (session != nullptr)
		session->removeListener(this);

	fileButton.setLookAndFeel(nullptr);
	showConsole.setLookAndFeel(nullptr);
	interpreterButton.setLookAndFeel(nullptr);
	compileButton.setLookAndFeel(nullptr);
}

void SnexSessionEditor::setSourceFile(const File& file)
{
	currentFile = file;
	editor.editor.getTextDocument().setBaseLocation(session->getBaseLocation());
	editor.editor.setLanguageManager(new snex::debug::SnexLanguageManager(document, session->getGlobalScope()));
	fileButton.setTooltip(file.existsAsFile() ? file.getFileName() : "Load test file");
	resultLabel.setText({}, dontSendNotification);
	consoleDocument.replaceAllContent({});
}

void SnexSessionEditor::compile(bool saveBeforeCompile)
{
	const auto sourceSnapshot = document.getAllContent();

	if (saveBeforeCompile)
	{
		snex::jit::JitFileTestCase fileTest(session->getGlobalScope(), sourceSnapshot);
		auto saved = fileTest.save();

		if (!saved.existsAsFile())
			return;

		if (!onSavedToFile)
			return;

		onSavedToFile(saved);
	}

	consoleDocument.replaceAllContent({});
	session->setUseInterpreter(interpreterButton.getToggleState());

	std::unique_ptr<snex::jit::JitFileTestCase> test;

	if (currentFile.existsAsFile() || sourceSnapshot.contains("BEGIN_TEST_DATA"))
	{
		test = std::make_unique<snex::jit::JitFileTestCase>(session->getGlobalScope(), sourceSnapshot);
		auto preparation = test->prepareSessionCompilation();

		if (preparation.failed())
		{
			resultLabel.setText(preparation.getErrorMessage(), dontSendNotification);
			return;
		}
	}

	const auto result = session->compile(sourceSnapshot);

	if (test != nullptr)
	{
		const auto testResult = test->testWithCompiledObject(session->getObject(), result);

		resultLabel.setText(testResult.wasOk() ? "Session test OK" : testResult.getErrorMessage(),
			dontSendNotification);
	}
	else
	{
		resultLabel.setText(result.wasOk() ? "Session compile OK" : result.getErrorMessage(),
			dontSendNotification);
	}
}

bool SnexSessionEditor::keyPressed(const KeyPress& key)
{
	if (key.getKeyCode() == KeyPress::F5Key)
	{
		compile(key.getModifiers().isShiftDown());
		return true;
	}

	return false;
}

void SnexSessionEditor::onError(const UriError& error, int numOccurrences)
{
	if (numOccurrences != 1)
		return;

	if (error.sourceType == UriError::Log)
	{
		SafeAsyncCall::callAsyncIfNotOnMessageThread<SnexSessionEditor>(*this,
		[message = error.errorMessage](SnexSessionEditor& sessionEditor)
		{
			sessionEditor.consoleDocument.insertText(sessionEditor.consoleDocument.getNumCharacters(), message + "\n");
		});
	}
	if (error.sourceType == UriError::Compilation || error.sourceType == UriError::Runtime || error.sourceType == UriError::Log)
	{
		SafeAsyncCall::callAsyncIfNotOnMessageThread<SnexSessionEditor>(*this,
			[error](SnexSessionEditor& sessionEditor)
			{
				if (sessionEditor.editor.editor.matchesUriLocation(error))
					sessionEditor.editor.editor.addUriError(error);
			});
	}
}

void SnexSessionEditor::onClear(UriErrorLogger::SourceType sourceType)
{
	SafeAsyncCall::callAsyncIfNotOnMessageThread<SnexSessionEditor>(*this,
		[sourceType](SnexSessionEditor& sessionEditor)
		{
			if (sourceType & UriError::Compilation)
				sessionEditor.editor.editor.clearWarningsAndErrors(UriError::Compilation);

			if (sourceType & UriError::Runtime)
				sessionEditor.editor.editor.clearWarningsAndErrors(UriError::Runtime);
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
	showConsole.setBounds(top.removeFromRight(24).reduced(2));
	compileButton.setBounds(bottom.removeFromRight(128));
	bottom.removeFromRight(10);
	resultLabel.setBounds(bottom);

	if (console.isVisible())
	{
		auto right = area.removeFromRight(480);
		consoleHeader.setBounds(right.removeFromTop(20));
		console.setBounds(right);
	}

	editor.setBounds(area);
}
