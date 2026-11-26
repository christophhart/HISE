/*
  ==============================================================================

    This file was auto-generated!

  ==============================================================================
*/

#pragma once

#include "../JuceLibraryCode/JuceHeader.h"
#include "SnexSessionEditor.h"
#include "PlaygroundCodeProvider.h"
#include "PlaygroundTestController.h"
#include "PlaygroundTaskRunner.h"

#define SHOW_VALUE_TREE_GEN 1





//==============================================================================
/*
    This component lives inside our window, and this is where you should put all
    your controls and content.
*/
class MainComponent   : public Component
{
public:
    //==============================================================================
    MainComponent();
    ~MainComponent();

    //==============================================================================
    void paint (Graphics&) override;
    void resized() override;

private:
	void selectFile();
	void setSourceFile(const File& file);

	hise::GlobalHiseLookAndFeel laf;
	snex::SnexSession::Ptr session;
	PlaygroundCodeProvider* sourceProvider = nullptr;
	std::unique_ptr<PlaygroundTestController> testController;
	std::unique_ptr<PlaygroundTaskRunner> taskRunner;
	std::unique_ptr<SnexSessionEditor> sessionEditor;
	TextButton pauseButton { "Pause next test" };
	TextButton resumeButton { "Resume" };
	OpenGLContext context;
    


    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MainComponent)
};
