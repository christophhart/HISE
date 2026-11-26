#include "PlaygroundCodeProvider.h"

using namespace juce;

String PlaygroundCodeProvider::getUri() const
{
	return activeFile.existsAsFile() ? activeFile.getFullPathName() : String("UnsavedTest.h");
}

void PlaygroundCodeProvider::activateSourceFile(const File& file, const String& snapshot)
{
	activeFile = file;
	activeContent = snapshot;
}

std::pair<bool, String> PlaygroundCodeProvider::getContent(const String& requestedUri) const
{
	if (requestedUri == getUri())
		return { true, activeContent };

	return { false, "Unknown SNEX source: " + requestedUri };
}

bool PlaygroundCodeProvider::saveCode(const String& text)
{
	document.replaceAllContent(text);
	return true;
}

Identifier PlaygroundCodeProvider::getInstanceId() const
{
	return activeFile.existsAsFile() ? Identifier(activeFile.getFileNameWithoutExtension())
		: Identifier("UnsavedTest");
}

void PlaygroundCodeProvider::loadFile(const File& file)
{
	jassert(file.existsAsFile());
	document.replaceAllContent(file.loadFileAsString().removeCharacters("\r"));
	document.clearUndoHistory();
	setSourceFile(file);
}
