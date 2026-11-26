#pragma once

/** Source provider for the standalone SNEX test-file browser. It owns the
 *  document shared by the session and its editor.
 */
class PlaygroundCodeProvider : public snex::SnexSession::CodeProvider
{
public:
	juce::CodeDocument& getDocument() { return document; }

	juce::String getUri() const override;
	std::pair<bool, juce::String> getContent(const juce::String& requestedUri) const override;
	bool saveCode(const juce::String& text) override;
	juce::Identifier getInstanceId() const override;

	void loadFile(const juce::File& file);
	void setSourceFile(const juce::File& file) { currentFile = file; }
	const juce::File& getSourceFile() const { return currentFile; }

private:
	juce::CodeDocument document;
	juce::File currentFile;
};
