/*
  ==============================================================================

    This file was auto-generated!

  ==============================================================================
*/

#include "MainComponent.h"
#include "PlaygroundCodeProvider.cpp"
#include "PlaygroundTestController.cpp"
#include "PlaygroundTaskRunner.cpp"
#include "SnexSessionEditor.cpp"

using namespace juce;

namespace
{
void addTestFiles(PopupMenu& menu, Array<File>& files, const File& directory, const File& selected)
{
	for (const auto& child : directory.findChildFiles(File::findFilesAndDirectories, false))
	{
		if (child.isDirectory())
		{
			if (child.getFileName() == "CppTest")
				continue;

			PopupMenu submenu;
			addTestFiles(submenu, files, child, selected);
			menu.addSubMenu(child.getFileName(), submenu);
		}
		else if (child.getFileExtension() == ".h")
		{
			files.add(child);
			menu.addItem(files.size(), child.getFileNameWithoutExtension(), true, child == selected);
		}
	}
}
}

MainComponent::MainComponent()
{
	setLookAndFeel(&laf);
	auto source = std::make_unique<PlaygroundCodeProvider>();
	auto& document = source->getDocument();
	document.replaceAllContent("/*\nBEGIN_TEST_DATA\n  f: main\n  ret: int\n  args: int\n"
		"  input: 12\n  output: 12\n  error: \"\"\n  filename: \"\"\nEND_TEST_DATA\n*/\n"
		"int main(int input)\n{\n\treturn input;\n}\n");
	document.clearUndoHistory();

	sourceProvider = source.get();
	session = new snex::SnexSession("SnexPlayground", std::move(source));
	testController = std::make_unique<PlaygroundTestController>(session, *sourceProvider);
	taskRunner = std::make_unique<PlaygroundTaskRunner>(session, *sourceProvider, *testController);
	sessionEditor = std::make_unique<SnexSessionEditor>(session, sourceProvider->getDocument());
	sessionEditor->onSelectFile = [this]() { selectFile(); };
	sessionEditor->onCompileRequested = [this](const String& snapshot) { taskRunner->compile(snapshot); };
	pauseButton.onClick = [this]() { taskRunner->pauseBeforeNextTest(); };
	resumeButton.onClick = [this]() { taskRunner->resume(); };
	addAndMakeVisible(*sessionEditor);
	addAndMakeVisible(pauseButton);
	addAndMakeVisible(resumeButton);
	context.attachTo(*sessionEditor);
	setSize(1024, 768);

	new DebuggerComponent(sessionEditor.get(), nullptr);
}

void MainComponent::setSourceFile(const File& file)
{
	sourceProvider->setSourceFile(file);
	taskRunner->sourceChanged(file, sourceProvider->getDocument().getAllContent());
	sessionEditor->setSourceFile(file);
}

void MainComponent::selectFile()
{
	PopupLookAndFeel plaf;
	PopupMenu menu;
	menu.setLookAndFeel(&plaf);
	Array<File> files;
	auto root = snex::jit::JitFileTestCase::getTestFileDirectory();
	addTestFiles(menu, files, root, sourceProvider->getSourceFile());

	const auto selection = menu.show();

	if (isPositiveAndBelow(selection - 1, files.size()))
	{
		const auto file = files[selection - 1];
		sourceProvider->loadFile(file);
		setSourceFile(file);
	}
}

MainComponent::~MainComponent()
{
	context.detach();
	taskRunner.reset();
	setLookAndFeel(nullptr);
}

void MainComponent::paint(Graphics& g)
{
	g.fillAll(Colour(0xFF333336));
}

void MainComponent::resized()
{
	auto area = getLocalBounds();
	auto toolbar = area.removeFromTop(28);
	resumeButton.setBounds(toolbar.removeFromRight(90).reduced(2));
	pauseButton.setBounds(toolbar.removeFromRight(132).reduced(2));
	sessionEditor->setBounds(area);
}
