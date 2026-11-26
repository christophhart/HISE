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

namespace DebuggerIcons
{
	static const unsigned char continueIcon[] = { 110,109,0,128,7,68,175,177,43,67,108,17,99,15,68,146,207,26,67,108,0,128,69,68,54,141,149,67,108,0,128,69,68,84,111,166,67,108,17,99,15,68,56,152,238,67,108,0,128,7,68,40,39,230,67,108,0,128,7,68,175,177,43,67,99,109,109,165,17,68,170,153,81,67,108,109,
165,17,68,181,47,211,67,108,128,138,57,68,69,254,157,67,108,109,165,17,68,170,153,81,67,99,101,0,0 };

	static const unsigned char stopIcon[] = { 110,109,0,128,7,68,0,0,64,67,108,0,128,7,68,0,0,220,67,108,0,128,69,68,0,0,220,67,108,0,128,69,68,0,0,64,67,108,0,128,7,68,0,0,64,67,99,109,171,10,63,68,86,21,207,67,108,86,245,13,68,86,21,207,67,108,86,245,13,68,86,213,89,67,108,171,10,63,68,86,213,
89,67,108,171,10,63,68,86,21,207,67,99,101,0,0 };

	static const unsigned char restartIcon[] = { 110,109,125,232,61,68,210,250,157,67,98,125,232,61,68,104,253,157,67,125,232,61,68,152,2,158,67,125,232,61,68,46,5,158,67,98,125,232,61,68,160,0,183,67,250,160,51,68,62,146,203,67,245,33,39,68,62,146,203,67,98,187,40,30,68,62,146,203,67,56,252,21,68,
236,243,192,67,190,84,18,68,136,144,176,67,108,117,74,11,68,164,72,182,67,98,60,29,16,68,141,97,204,67,94,18,27,68,20,188,218,67,170,32,39,68,20,188,218,67,98,5,202,55,68,20,188,218,67,180,126,69,68,182,82,191,67,0,128,69,68,0,0,158,67,98,0,128,69,68,
0,0,158,67,0,128,69,68,0,0,158,67,0,128,69,68,0,0,158,67,98,0,128,69,68,146,90,121,67,81,203,55,68,214,135,66,67,245,33,39,68,214,135,66,67,98,153,186,29,68,214,135,66,67,25,214,20,68,128,0,84,67,130,23,15,68,62,200,113,67,108,130,23,15,68,47,167,76,
67,108,0,128,7,68,47,167,76,67,108,0,128,7,68,251,208,142,67,108,193,75,11,68,126,104,150,67,108,156,2,29,68,126,104,150,67,108,156,2,29,68,120,57,135,67,108,108,103,19,68,120,57,135,67,98,217,119,23,68,208,73,114,67,27,1,31,68,131,219,96,67,245,33,39,
68,131,219,96,67,98,250,160,51,68,131,219,96,67,125,232,61,68,96,255,132,67,125,232,61,68,210,250,157,67,99,101,0,0 };

	static const unsigned char stepIntoIcon[] = { 110,109,195,184,34,68,188,68,179,67,108,62,71,42,68,188,68,179,67,108,0,128,69,68,108,166,121,67,108,146,26,62,68,212,23,92,67,108,166,184,43,68,100,111,146,67,108,166,184,43,68,14,67,241,66,108,91,71,33,68,14,67,241,66,108,91,71,33,68,100,111,146,67,
108,111,229,14,68,212,23,92,67,108,0,128,7,68,108,166,121,67,108,195,184,34,68,188,68,179,67,99,109,161,34,52,68,240,204,227,67,98,161,34,52,68,74,24,243,67,40,215,45,68,60,175,255,67,123,49,38,68,60,175,255,67,98,206,139,30,68,60,175,255,67,85,64,24,
68,74,24,243,67,85,64,24,68,240,204,227,67,98,85,64,24,68,150,129,212,67,206,139,30,68,164,234,199,67,123,49,38,68,164,234,199,67,98,40,215,45,68,164,234,199,67,161,34,52,68,150,129,212,67,161,34,52,68,240,204,227,67,99,101,0,0 };

	static const unsigned char stepOverIcon[] = { 110,109,238,122,69,68,221,245,136,67,108,238,122,69,68,128,182,66,67,108,241,13,62,68,128,182,66,67,108,241,13,62,68,172,12,117,67,98,218,98,56,68,125,35,90,67,192,164,47,68,148,78,73,67,20,24,38,68,148,78,73,67,98,200,93,22,68,148,78,73,67,129,201,8,
68,120,253,118,67,89,153,7,68,89,25,154,67,108,0,128,7,68,43,195,156,67,108,66,238,14,68,43,195,156,67,108,36,10,15,68,86,134,154,67,98,208,22,16,68,198,202,132,67,203,240,25,68,156,7,103,67,208,22,38,68,156,7,103,67,98,228,174,46,68,156,7,103,67,5,38,
54,68,64,91,120,67,124,35,58,68,221,245,136,67,108,243,32,44,68,221,245,136,67,108,243,32,44,68,216,207,151,67,108,213,188,64,68,216,207,151,67,108,0,128,69,68,142,40,142,67,108,0,128,69,68,221,245,136,67,108,238,122,69,68,221,245,136,67,99,109,36,138,
38,68,193,164,218,67,98,102,248,43,68,193,164,218,67,203,112,48,68,246,179,209,67,203,112,48,68,114,215,198,67,98,203,112,48,68,238,250,187,67,102,248,43,68,36,10,179,67,36,138,38,68,36,10,179,67,98,226,27,33,68,36,10,179,67,124,163,28,68,238,250,187,
67,124,163,28,68,114,215,198,67,98,124,163,28,68,246,179,209,67,226,27,33,68,193,164,218,67,36,138,38,68,193,164,218,67,99,101,0,0 };

	static const unsigned char stepOutIcon[] = { 110,109,62,71,42,68,14,67,241,66,108,195,184,34,68,14,67,241,66,108,0,128,7,68,147,132,101,67,108,111,229,14,68,150,137,129,67,108,91,71,33,68,54,76,58,67,108,91,71,33,68,188,68,179,67,108,166,184,43,68,188,68,179,67,108,166,184,43,68,54,76,58,67,108,
146,26,62,68,150,137,129,67,108,0,128,69,68,147,132,101,67,108,62,71,42,68,14,67,241,66,99,109,161,34,52,68,240,204,227,67,98,161,34,52,68,74,24,243,67,40,215,45,68,60,175,255,67,123,49,38,68,60,175,255,67,98,206,139,30,68,60,175,255,67,85,64,24,68,74,
24,243,67,85,64,24,68,240,204,227,67,98,85,64,24,68,150,129,212,67,206,139,30,68,164,234,199,67,123,49,38,68,164,234,199,67,98,40,215,45,68,164,234,199,67,161,34,52,68,150,129,212,67,161,34,52,68,240,204,227,67,99,101,0,0 };

	static const unsigned char pauseIcon[] = { 110,109,0,128,7,68,109,219,10,67,108,36,201,20,68,109,219,10,67,108,36,201,20,68,74,146,246,67,108,0,128,7,68,74,146,246,67,108,0,128,7,68,109,219,10,67,99,109,0,128,69,68,109,219,10,67,108,0,128,69,68,74,146,246,67,108,220,54,56,68,74,146,246,67,108,
220,54,56,68,109,219,10,67,108,0,128,69,68,109,219,10,67,99,101,0,0 };

}


struct DebuggerComponent : public Component,
						   public PathFactory,
						   public ButtonListener
{
	static constexpr int Margin = 20;
	static constexpr int ButtonSize = 24;
	static constexpr int Spacer = 5;

	DebuggerComponent(Component* topLevel, UriBreakpoint::Owner* owner):
		stopButton("stop", this, *this),
		stepIntoButton("stepInto", this, *this),
		stepOverButton("stepOver", this, *this),
		stepOutButton("stepOut", this, *this),
		continueButton("continue", this, *this, "pause"),
		restartButton("restart", this, *this)
	{
		addAndMakeVisible(stopButton);
		addAndMakeVisible(stepIntoButton);
		addAndMakeVisible(stepOverButton);
		addAndMakeVisible(stepOutButton);
		addAndMakeVisible(continueButton);
		addAndMakeVisible(restartButton);

		stopButton.setTooltip("Stop debugging");
		stepIntoButton.setTooltip("Step into");
		stepOverButton.setTooltip("Step over");
		stepOutButton.setTooltip("Step out");
		continueButton.setTooltip("Resume");
		restartButton.setTooltip("Restart");

		continueButton.setToggleModeWithColourChange(true);

		stopButton.onColour = Colour(HISE_ERROR_COLOUR);
		stopButton.offColour = Colour(HISE_ERROR_COLOUR);

		stopButton.refreshButtonColours();

		continueButton.onColour = Colour(HISE_OK_COLOUR);

		topLevel->addAndMakeVisible(this);

		auto fullBounds = topLevel->getLocalBounds();

		auto thisBounds = fullBounds.withSizeKeepingCentre(5 * ButtonSize + 4 * Margin + 2 * Spacer, ButtonSize + 2 * Margin);
		thisBounds.setY(30);
		setBounds(thisBounds);
		setAlwaysOnTop(true);
		setMouseCursor(MouseCursor::DraggingHandCursor);
	}

	void mouseDown(const MouseEvent& e) override
	{
		dragger.startDraggingComponent(this, e);
	}

	void mouseDrag(const MouseEvent& e) override
	{
		dragger.dragComponent(this, e, nullptr);
	}

	Path createPath(const String& url) const override
	{
		Path p;

		LOAD_PATH_IF_URL("stop", DebuggerIcons::stopIcon);
		LOAD_PATH_IF_URL("stepInto", DebuggerIcons::stepIntoIcon);
		LOAD_PATH_IF_URL("stepOver", DebuggerIcons::stepOverIcon);
		LOAD_PATH_IF_URL("stepOut", DebuggerIcons::stepOutIcon);
		LOAD_PATH_IF_URL("continue", DebuggerIcons::continueIcon);
		LOAD_PATH_IF_URL("restart", DebuggerIcons::restartIcon);
		LOAD_PATH_IF_URL("pause", DebuggerIcons::pauseIcon);

		return p;
	}

	void buttonClicked(Button* b) override
	{
		std::map<String, UriBreakpoint::Owner::NextBreakpointAction> actions({
			{ "stepInto", UriBreakpoint::Owner::NextBreakpointAction::StepInto },
			{ "stepOver", UriBreakpoint::Owner::NextBreakpointAction::StepOver },
			{ "stepOut", UriBreakpoint::Owner::NextBreakpointAction::StepOut },
			{ "continue", UriBreakpoint::Owner::NextBreakpointAction::Resume },
		});

		auto t = b->getButtonText();

		if (actions.find(t) != actions.end())
		{
			auto nextAction = actions.at(t);

			if(breakpointController != nullptr)
				breakpointController->resumeExecution(nextAction);
		}
	}

	void paint(Graphics& g) override
	{
		auto tb = getLocalBounds().toFloat().reduced(10.0f);

		Path p;
		p.addRoundedRectangle(tb, tb.getHeight() * 0.5f);

		juce::DropShadow sh;
		sh.colour = Colours::black.withAlpha(0.8f);
		sh.radius = 5.0f;
		sh.drawForPath(g, p);

		g.setColour(Colour(0xFF222222));
		g.fillRoundedRectangle(tb, tb.getHeight() * 0.5f);
		g.setColour(Colour(0x33FFFFFF));
		g.drawRoundedRectangle(tb, tb.getHeight() * 0.5f, 1.0f);
	}

	void resized() override
	{
		auto b = getLocalBounds().reduced(Margin * 2, Margin);

		stopButton.setBounds(b.removeFromLeft(b.getHeight()));
		b.removeFromLeft(Spacer);
		stepIntoButton.setBounds(b.removeFromLeft(b.getHeight()));
		stepOverButton.setBounds(b.removeFromLeft(b.getHeight()));
		stepOutButton.setBounds(b.removeFromLeft(b.getHeight()));
		b.removeFromLeft(Spacer);
		continueButton.setBounds(b.removeFromLeft(b.getHeight()));
		restartButton.setBounds(b.removeFromLeft(b.getHeight()));
	}

	HiseShapeButton stopButton;
	HiseShapeButton stepIntoButton;
	HiseShapeButton stepOverButton;
	HiseShapeButton stepOutButton;
	HiseShapeButton restartButton;
	HiseShapeButton continueButton;
	ComponentDragger dragger;
	WeakReference<UriBreakpoint::Owner> breakpointController;
};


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
