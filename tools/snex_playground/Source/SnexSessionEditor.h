#pragma once

#include <functional>
#include <memory>

/** SNEX editor attached to an externally owned session. The session owns compilation state;
 *  the retained JitFileTestCase owns test fixtures and expected-output checks.
 */
class SnexSessionEditor : public juce::Component,
	public hise::UriErrorLogger::Listener
{
public:
	SnexSessionEditor(snex::SnexSession::Ptr session_, juce::CodeDocument& document_);
	~SnexSessionEditor() override;

	// The host provides file browsing and updates the provider when a test is saved.
	std::function<void()> onSelectFile;
	std::function<void(const juce::File&)> onSavedToFile;
	const snex::SnexSession::Ptr session;
	void setSourceFile(const juce::File& file);

	void resized() override;
	void paint(juce::Graphics& g) override;
	bool keyPressed(const juce::KeyPress& key) override;

private:
	void compile(bool saveBeforeCompile = false);
	void onError(const hise::UriError& error, int numOccurrences) override;
	void onClear(hise::UriErrorLogger::SourceType sourceType) override;

	juce::File currentFile;
	juce::CodeDocument& document;
	mcl::TextDocument textDocument;
	mcl::FullEditor editor;
	juce::CodeDocument consoleDocument;
	juce::CodeEditorComponent console { consoleDocument, nullptr };
	snex::jit::SnexPathFactory factory;
	hise::HiseShapeButton fileButton { "snex", nullptr, factory };
	hise::HiseShapeButton showConsole { "console", nullptr, factory };
	hise::HiseShapeButton interpreterButton { "debug", nullptr, factory };
	juce::TextButton compileButton { "Compile" };
	juce::Label resultLabel;
	juce::Label consoleHeader;

	struct ButtonLaf : public juce::LookAndFeel_V3
	{
		void drawButtonBackground(juce::Graphics& g, juce::Button& b, const juce::Colour&,
			bool over, bool down) override;
		void drawButtonText(juce::Graphics& g, juce::TextButton& b, bool over, bool down) override;
	} buttonLaf;

	JUCE_DECLARE_WEAK_REFERENCEABLE(SnexSessionEditor);
	JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SnexSessionEditor);
};
