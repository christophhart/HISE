#include "PlaygroundCodeProvider.h"

using namespace juce;

String PlaygroundCodeProvider::getUri() const
{
	return currentFile.existsAsFile() ? currentFile.getFullPathName() : String("UnsavedTest.h");
}

std::pair<bool, String> PlaygroundCodeProvider::getContent(const String& requestedUri) const
{
	if (requestedUri == getUri())
		return { true, document.getAllContent() };

	return { false, "Unknown SNEX source: " + requestedUri };
}

bool PlaygroundCodeProvider::saveCode(const String& text)
{
	document.replaceAllContent(text);
	return true;
}

Identifier PlaygroundCodeProvider::getInstanceId() const
{
	return currentFile.existsAsFile() ? Identifier(currentFile.getFileNameWithoutExtension())
		: Identifier("UnsavedTest");
}

void PlaygroundCodeProvider::loadFile(const File& file)
{
	jassert(file.existsAsFile());
	document.replaceAllContent(file.loadFileAsString().removeCharacters("\r"));
	document.clearUndoHistory();
	setSourceFile(file);
}
