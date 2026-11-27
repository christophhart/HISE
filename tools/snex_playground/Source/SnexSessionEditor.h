#pragma once

#include <functional>
#include <memory>

/** SNEX editor attached to an externally owned session. */
class SnexSessionEditor : public juce::Component,
						  public hise::UriErrorLogger::Listener,
						  public juce::ComboBox::Listener,
						  public snex::SnexSession::BackendSelectionListener,
						  public hise::UriBreakpoint::Owner::UriBreakpointListener
{
public:
	SnexSessionEditor(snex::SnexSession::Ptr session_, juce::CodeDocument& document_);
	~SnexSessionEditor() override;

	std::function<void()> onSelectFile;
	std::function<void(const juce::String& sourceSnapshot)> onCompileRequested;
	const snex::SnexSession::Ptr session;
	void setSourceFile(const juce::File& file);

	void resized() override;
	void paint(juce::Graphics& g) override;
	bool keyPressed(const juce::KeyPress& key) override;

	void onBackendSelection(bool useInterpreter) override;
	void onUriBreakpointEvent(const hise::UriBreakpoint&, const hise::UriError& event) override;
	bool matchesUriLocation(const hise::UriLocation& location) const override;

	void comboBoxChanged(ComboBox* cb) override;
	
private:

	void updateCallstackSelector(const UriError& e);

	void compile();
	void onError(const hise::UriError& error, int numOccurrences) override;
	void onClear(hise::UriErrorLogger::SourceType sourceType) override;
	void onLocationTree(hise::UriLocationTree::Ptr tree) override;

	juce::CodeDocument& document;
	mcl::TextDocument textDocument;
	mcl::FullEditor editor;
	snex::jit::SnexPathFactory factory;
	hise::HiseShapeButton fileButton { "snex", nullptr, factory };
	hise::HiseShapeButton interpreterButton { "debug", nullptr, factory };
	juce::TextButton compileButton { "Compile" };

	GlobalHiseLookAndFeel laf;

	struct ButtonLaf : public juce::LookAndFeel_V3
	{
		void drawButtonBackground(juce::Graphics& g, juce::Button& b, const juce::Colour&,
			bool over, bool down) override;
		void drawButtonText(juce::Graphics& g, juce::TextButton& b, bool over, bool down) override;
	} buttonLaf;

	JUCE_DECLARE_WEAK_REFERENCEABLE(SnexSessionEditor);
	JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SnexSessionEditor);

	std::vector<UriLocation::WithExpression> callstack;
	ComboBox callstackSelector;
};
