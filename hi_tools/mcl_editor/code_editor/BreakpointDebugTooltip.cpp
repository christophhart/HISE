#include "BreakpointDebugTooltip.h"
/** ============================================================================
 *
 * MCL Text Editor JUCE module 
 *
 * Copyright (C) Jonathan Zrake, Christoph Hart
 *
 * You may use, distribute and modify this code under the terms of the GPL3
 * license.
 * =============================================================================
 */

namespace mcl { using namespace juce;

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

DebuggerComponent::DebuggerComponent(Component* topLevel, UriBreakpoint::Owner* owner_) :
	stopButton("stop", this, *this),
	stepIntoButton("stepInto", this, *this),
	stepOverButton("stepOver", this, *this),
	stepOutButton("stepOut", this, *this),
	continueButton("continue", this, *this, "pause"),
	restartButton("restart", this, *this),
	breakpointController(owner_)
{
	breakpointController->addUriBreakpointListener(this);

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

	auto thisBounds = fullBounds.withSizeKeepingCentre(6 * ButtonSize + 4 * Margin + 3 * Spacer, ButtonSize + 2 * Margin);
	thisBounds.setY(30);
	setBounds(thisBounds);
	setAlwaysOnTop(true);
	setMouseCursor(MouseCursor::DraggingHandCursor);
}

DebuggerComponent::~DebuggerComponent()
{
	if (breakpointController != nullptr)
		breakpointController->removeUriBreakpointListener(this);
}

void DebuggerComponent::onUriBreakpointEvent(const UriBreakpoint& knownBreakpoint, const UriError& breakpointEvent)
{
	auto isBreak = !breakpointEvent.wasOk();

	SafeAsyncCall::callAsyncIfNotOnMessageThread<DebuggerComponent>(*this, [isBreak](DebuggerComponent& d)
	{
		d.setActive(isBreak);
	});
}

bool DebuggerComponent::matchesUriLocation(const UriLocation& bp) const
{
	return breakpointController->getUriProcessorId() == bp.processorId;
}

void DebuggerComponent::mouseDown(const MouseEvent& e)
{
	dragger.startDraggingComponent(this, e);
}

void DebuggerComponent::mouseDrag(const MouseEvent& e)
{
	dragger.dragComponent(this, e, nullptr);
}

Path DebuggerComponent::createPath(const String& url) const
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

void DebuggerComponent::buttonClicked(Button* b)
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

		if (breakpointController != nullptr)
			breakpointController->resumeExecution(nextAction);
	}
}

void DebuggerComponent::paint(Graphics& g)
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
	g.setColour(isActive ? Colour(HISE_BREAKPOINT_COLOUR) : Colour(0x33FFFFFF));
	g.drawRoundedRectangle(tb, tb.getHeight() * 0.5f, 1.0f);
}

void DebuggerComponent::resized()
{
	auto b = getLocalBounds().reduced(Margin * 2, Margin);

	stopButton.setBounds(b.removeFromLeft(b.getHeight()));
	b.removeFromLeft(Spacer);
	restartButton.setBounds(b.removeFromLeft(b.getHeight()));
	b.removeFromLeft(Spacer);
	stepIntoButton.setBounds(b.removeFromLeft(b.getHeight()));
	stepOverButton.setBounds(b.removeFromLeft(b.getHeight()));
	stepOutButton.setBounds(b.removeFromLeft(b.getHeight()));
	b.removeFromLeft(Spacer);
	continueButton.setBounds(b.removeFromLeft(b.getHeight()));
}

bool DebuggerComponent::keyPressed(const KeyPress& k)
{
	if (k == KeyPress::F11Key)
	{
		if (k.getModifiers().isShiftDown())
			stepOutButton.triggerClick();
		else
			stepIntoButton.triggerClick();

		return true;
	}
	if (k == KeyPress::F10Key)
	{
		stepOverButton.triggerClick();
		return true;
	}
	if (k == KeyPress::F9Key)
	{
		continueButton.triggerClick();
		return true;
	}
	if (k == KeyPress::F5Key)
	{
		if (k.getModifiers().isShiftDown())
			stopButton.triggerClick();
		else
			restartButton.triggerClick();
		
		return true;
	}

	return false;
}

void DebuggerComponent::setActive(bool shouldBeActive)
{
	isActive = shouldBeActive;
	continueButton.setToggleStateAndUpdateIcon(shouldBeActive);

	stepIntoButton.setEnabled(isActive);
	stepOverButton.setEnabled(isActive);
	stepOutButton.setEnabled(isActive);

	repaint();
}

int mcl::BreakpointDebugTooltip::RowData::getMessageWidth() const
{
	String message;

	int w = 0;

	if (valuePadding != 0)
	{
		w = valuePadding;
		message << value;
	}
	else
		message << "path: " << value;

	w += GLOBAL_MONOSPACE_FONT().getStringWidth(message);

	if (!extraColour.isTransparent())
		w += 24;

	w += 24;

	return w;
}

int BreakpointDebugTooltip::RowData::getPathWidth() const
{
	return GLOBAL_MONOSPACE_FONT().getStringWidth(path + ": ");
}

void BreakpointDebugTooltip::RowData::paint(Graphics& g, Rectangle<float> b)
{
	g.setFont(GLOBAL_MONOSPACE_FONT());
	g.setColour(Colour(0xFF444444));

	if (valuePadding)
	{
		g.drawText(path + ":", b.removeFromLeft(valuePadding), Justification::left);
	}
	else
	{
		auto thisPadding = getPathWidth();
		g.drawText(path + ":", b.removeFromLeft(thisPadding), Justification::left);
	}

	g.setColour(Colour(0xFF222222));
	g.drawText(value, b, Justification::left);

	if (!extraColour.isTransparent())
	{
		b = b.removeFromRight(b.getHeight());
		g.setColour(extraColour);
		g.fillRect(b.reduced(4));
		g.setColour(Colours::black);
		g.drawRect(b.reduced(4), 1);
	}
}

bool BreakpointDebugTooltip::isComplexItem(const var& obj)
{
	auto useComplexViewer = false;

	useComplexViewer |= obj.isArray();
	useComplexViewer |= obj.getDynamicObject() != nullptr;
	useComplexViewer |= dynamic_cast<DebugableObjectBase*>(obj.getObject()) != nullptr;

	return useComplexViewer;
}

Colour BreakpointDebugTooltip::getColourFromVar(const var& value)
{
	int64 colourValue = 0;

	if (value.isInt64() || value.isInt())
		colourValue = (int64)value;
	else if (value.isString())
	{
		auto string = value.toString();

		if (string.startsWith("0x"))
			colourValue = string.getHexValue64();
		else
			colourValue = string.getLargeIntValue();
	}

	return Colour((uint32)colourValue);
}

BreakpointDebugTooltip::RowData BreakpointDebugTooltip::toDisplayString(const String& path, const var& value)
{
	RowData rd;

	auto f = GLOBAL_MONOSPACE_FONT();

	auto pathColour = Colour(0xFF555555);
	auto valueColour = Colour(0xFF222222);

	rd.path = path.replace("%PARENT%", "");

	if (auto obj = dynamic_cast<DebugableObjectBase*>(value.getObject()))
	{
		String v;
		v << obj->getDebugName() << " - ";
		v << obj->getDebugValue();
		v << " (" << obj->getDebugDataType() << ")";
		rd.value = v;
	}
	else
	{
		String v;

		if (value.isString())
			v << value.toString().quoted() << " (String)";
		else if (value.isArray())
			v << "Array[" << String(value.size()) << "]";
		else if (auto obj = value.getDynamicObject())
			v << "JSON";
		else
		{
			if (path.toLowerCase().contains("colour"))
			{
				auto c = getColourFromVar(value);
				v << "#" << c.toDisplayString(true);
				rd.extraColour = c;
			}
			else
			{
				v << value.toString();
				//auto wt = VarTypeChecker::getType(value);
				//v << " (" << VarTypeChecker::getTypeName(wt) << ")";
			}
		}

		rd.value = v;
	}

	return rd;
}

BreakpointDebugTooltip::BreakpointDebugTooltip(const mcl::TooltipWithArea::Data& d, UriBreakpoint::Owner* owner_) :
	ComponentWithData(d),
	stickyButton("pin", nullptr, *this),
	content(new Content(*this, owner_))
{
	addAndMakeVisible(content);
	addAndMakeVisible(stickyButton);
	stickyButton.setColours(Colours::black.withAlpha(0.5f),
		Colours::black.withAlpha(0.7f),
		Colours::black.withAlpha(0.8f));

	stickyButton.onClick = [this]()
	{
		auto p = findParentComponentOfClass<mcl::TextEditor>();

		auto nc = new PersistentParent(content);

		auto pos = getPosition();

		p->addAndMakeVisible(nc);
		nc->setTopLeftPosition(pos);

		p->clearTooltip();
	};

	setSize(content->getWidth() + 24, 24);
}

Path BreakpointDebugTooltip::createPath(const String& url) const
{
	Path p;
	LOAD_EPATH_IF_URL("pin", ScriptnodeIcons::pinIcon);
	LOAD_EPATH_IF_URL("close", HiBinaryData::ProcessorEditorHeaderIcons::closeIcon);
	return p;
}

void BreakpointDebugTooltip::resized()
{
	auto b = getLocalBounds();
	auto topRight = b.removeFromRight(24).removeFromTop(24).reduced(4);
	stickyButton.setBounds(topRight);

	if (content != nullptr)
		content->setBounds(b);
}

void BreakpointDebugTooltip::paint(Graphics& g)
{
	this->drawBackground(g);
}

BreakpointDebugTooltip::VarTreeViewItem::VarTreeViewItem(Component* rootComponent_, const var& value_, const String& path_) :
	TreeViewItem(),
	value(value_),
	path(path_),
	rootComponent(rootComponent_)
{
	message = toDisplayString(path, value);
}

bool BreakpointDebugTooltip::VarTreeViewItem::mightContainSubItems()
{
	return isComplexItem(value);
}

String BreakpointDebugTooltip::VarTreeViewItem::getUniqueName() const
{
	return path;
}

int BreakpointDebugTooltip::VarTreeViewItem::getItemWidth() const
{
	return message.getMessageWidth();
}

void BreakpointDebugTooltip::VarTreeViewItem::itemOpennessChanged(bool isNowOpen)
{
	if (isNowOpen)
	{
		clearSubItems();

		int valuePadding = 0;

		if (value.isArray())
		{
			for (int i = 0; i < value.size(); i++)
			{
				auto c = value[i];
				auto cp = path + "[" + String(i) + "]";
				auto ni = new VarTreeViewItem(rootComponent, c, cp);
				valuePadding = jmax(valuePadding, ni->message.getPathWidth());
				addSubItem(ni);
			}
		}
		else if (auto obj = value.getDynamicObject())
		{
			for (auto& nv : obj->getProperties())
			{
				auto ni = new VarTreeViewItem(rootComponent, nv.value, path + "." + nv.name.toString());
				valuePadding = jmax(valuePadding, ni->message.getPathWidth());
				addSubItem(ni);
			}

		}
		else if (auto dobj = dynamic_cast<DebugableObjectBase*>(value.getObject()))
		{
			auto numDebugObjects = dobj->getNumChildElements();

			for (int i = 0; i < numDebugObjects; i++)
			{
				auto di = dobj->getChildElement(i);
				auto n = di->getTextForName();
				auto v = di->getVariantCopy();
				auto ni = new VarTreeViewItem(rootComponent, v, path + "." + n);
				valuePadding = jmax(valuePadding, ni->message.getPathWidth());
				addSubItem(ni);
			}
		}

		for (int i = 0; i < getNumSubItems(); i++)
			dynamic_cast<VarTreeViewItem*>(getSubItem(i))->message.valuePadding = valuePadding;
	}

	if (auto r = dynamic_cast<Content*>(rootComponent))
	{
		SafeAsyncCall::call<Content>(*r, [](Content& c)
		{
			c.resizeTreeView();
		});
	}
}
void BreakpointDebugTooltip::VarTreeViewItem::paintItem(Graphics& g, int width, int height)
{
	Rectangle<int> b(0, 0, width, height);
	message.paint(g, b.toFloat());
}
;

BreakpointDebugTooltip::Content::Content(BreakpointDebugTooltip& parent, UriBreakpoint::Owner* owner_) :
	data(parent.data),
	owner(owner_),
	r(Result::ok())
{
	owner->addUriBreakpointListener(this);

	triggerEvaluation();
	setSize(150, 24);

	setInterceptsMouseClicks(false, true);
}

BreakpointDebugTooltip::Content::~Content()
{
	if (complexViewer != nullptr)
		complexViewer->deleteRootItem();
	owner->removeUriBreakpointListener(this);
}

void BreakpointDebugTooltip::Content::triggerEvaluation()
{
	if (owner.get() != nullptr)
	{
		Component::SafePointer<Content> safeThis(this);

		message = {};
		message.path = "pending";

		owner->triggerEvaluation({ data.text, currentBreakpointLocation }, [safeThis](const var& v)
		{
			jassert(MessageManager::getInstanceWithoutCreating()->isThisTheMessageThread());

			if (auto* content = safeThis.getComponent())
			{
				content->evaluatedValue = v;
				content->onEvaluation();
			}
		});
	}
}

void BreakpointDebugTooltip::Content::resizeTreeView()
{
	if (complexViewer != nullptr)
	{
		auto w = message.getMessageWidth();

		auto vw = complexViewer->getViewport()->getViewedComponent()->getWidth();
		auto vh = complexViewer->getViewport()->getViewedComponent()->getHeight();

		auto h = 24;
		h = jmin(h + vh, 400);
		w = jlimit(w, 800, vw);

		getParentComponent()->setSize(w + 24, h);
		repaint();
	}
}

void BreakpointDebugTooltip::Content::onUriBreakpointEvent(const UriBreakpoint&, const UriError& breakpointEvent)
{
	SafeAsyncCall::callAsyncIfNotOnMessageThread<Content>(*this, [breakpointEvent](Content& content)
	{
		if (breakpointEvent.wasOk())
		{
			content.currentBreakpointLocation = {};
			return;
		}

		content.currentBreakpointLocation.fillLocation(breakpointEvent);
		content.triggerEvaluation();
	});
}

bool BreakpointDebugTooltip::Content::matchesUriLocation(const UriLocation& bp) const
{
	return bp.processorId == owner->getUriProcessorId();
}

bool BreakpointDebugTooltip::Content::matchesUriBreakpointEvent(const UriError& e) const
{
	return e.processorId == owner->getUriProcessorId();
}

void BreakpointDebugTooltip::Content::resized()
{
	if (complexViewer != nullptr)
	{
		auto b = getLocalBounds();
		b.removeFromTop(24);
		complexViewer->setBounds(b);
	}
}

void BreakpointDebugTooltip::Content::onEvaluation()
{
	if (r.wasOk())
	{
		message = toDisplayString(data.text, evaluatedValue);

		int h = 24;

		auto useComplexViewer = isComplexItem(evaluatedValue);

		if (useComplexViewer)
		{
			if (complexViewer == nullptr)
			{
				addAndMakeVisible(complexViewer = new TreeView());
				complexViewer->setRootItemVisible(false);
				complexViewer->setMultiSelectEnabled(false);
			}

			auto state = complexViewer->getOpennessState(true);

			complexViewer->deleteRootItem();
			complexViewer->setRootItem(new VarTreeViewItem(this, evaluatedValue, data.text));

			if (state != nullptr)
				complexViewer->restoreOpennessState(*state, false);

			resizeTreeView();
		}
		else
		{
			auto w = message.getMessageWidth();
			getParentComponent()->setSize(w + 24 + 50, h);
			repaint();
		}
	}
}

void BreakpointDebugTooltip::Content::paint(Graphics& g)
{
	auto b = getLocalBounds().toFloat();
	b = b.removeFromTop(24.0f);
	b.removeFromLeft(20.0f);
	message.paint(g, b);
}

BreakpointDebugTooltip::PersistentParent::PersistentParent(ScopedPointer<Content>& t) :
	ComponentWithData(t->data),
	closeButton("close", nullptr, *t->findParentComponentOfClass<BreakpointDebugTooltip>())
{
	content = t.release();
	auto oldParent = content->getParentComponent();
	oldParent->removeChildComponent(content);
	addChildComponent(content);
	setSize(content->getWidth() + 24, content->getHeight());

	addAndMakeVisible(closeButton);
	closeButton.setColours(Colours::black.withAlpha(0.5f),
		Colours::black.withAlpha(0.7f),
		Colours::black.withAlpha(0.8f));

	closeButton.onClick = [this]()
		{
			auto p = findParentComponentOfClass<mcl::TextEditor>();
			p->removeChildComponent(this);
			delete this;
		};
}

void BreakpointDebugTooltip::PersistentParent::paint(Graphics& g)
{
	this->drawBackground(g);
}

void BreakpointDebugTooltip::PersistentParent::mouseDown(const MouseEvent& e)
{
	dragger.startDraggingComponent(this, e);
}

void BreakpointDebugTooltip::PersistentParent::mouseDrag(const MouseEvent& e)
{
	dragger.dragComponent(this, e, nullptr);
}

void BreakpointDebugTooltip::PersistentParent::resized()
{
	auto b = getLocalBounds();
	auto topRight = b.removeFromRight(24).removeFromTop(24).reduced(4);
	closeButton.setBounds(topRight);

	if (content != nullptr)
		content->setBounds(b);
}



} // namespace mcl