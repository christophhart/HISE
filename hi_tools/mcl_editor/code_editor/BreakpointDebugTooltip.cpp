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
		SafeAsyncCall::callAsyncIfNotOnMessageThread<Content>(*r, [](Content& c)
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
	owner->removeUriBreakpointListener(this);
}

void BreakpointDebugTooltip::Content::triggerEvaluation()
{
	if (owner.get() != nullptr)
	{
		Component::SafePointer<Content> safeThis(this);

		message = {};
		message.path = "pending";

		owner->evaluateExpressionOnBreakpoint({ data.text, currentBreakpointLocation }, [safeThis](const var& v)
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