/*
  ==============================================================================

    This file was auto-generated!

  ==============================================================================
*/

#include "MainComponent.h"
#include "PlaygroundCodeProvider.cpp"
#include "PlaygroundTestController.cpp"
#include "PlaygroundTaskRunner.cpp"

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
	snex::SnexCallableObjectBase::CreateData cd;
	cd.url.first = source->getInstanceId().toString();
	cd.url.second.processorId = "SnexPlayground";
	cd.url.second.uri = source->getUri();
	session = new snex::SnexSession(cd, std::move(source));
	testController = std::make_unique<PlaygroundTestController>(session, *sourceProvider);
	taskRunner = std::make_unique<PlaygroundTaskRunner>(session, *sourceProvider, *testController);
	sessionEditor = std::make_unique<snex::ui::SnexSessionEditor>(session, sourceProvider->getDocument(), File());
	sessionEditor->onSelectFile = [this]() { selectFile(); };
	sessionEditor->onCompileRequested = [this](const String& snapshot, bool) { taskRunner->compile(snapshot); };
	addAndMakeVisible(*sessionEditor);
	context.attachTo(*sessionEditor);
	setSize(1024, 768);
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
	sessionEditor->setBounds(area);
}
