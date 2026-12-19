#include "SnexDynamicExpression.h"
/*  ===========================================================================
 *
 *   This file is part of HISE.
 *   Copyright 2016 Christoph Hart
 *
 *   HISE is free software: you can redistribute it and/or modify
 *   it under the terms of the GNU General Public License as published by
 *   the Free Software Foundation, either version 3 of the License, or
 *   (at your option) any later version.
 *
 *   HISE is distributed in the hope that it will be useful,
 *   but WITHOUT ANY WARRANTY; without even the implied warranty of
 *   MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *   GNU General Public License for more details.
 *
 *   You should have received a copy of the GNU General Public License
 *   along with HISE.  If not, see <http://www.gnu.org/licenses/>.
 *
 *   Commercial licenses for using HISE in an closed source project are
 *   available on request. Please visit the project's website to get more
 *   information about commercial licensing:
 *
 *   http://www.hise.audio/
 *
 *   HISE is based on the JUCE library,
 *   which also must be licensed for commercial applications:
 *
 *   http://www.juce.com
 *
 *   ===========================================================================
 */

namespace scriptnode
{
using namespace juce;
using namespace hise;
using namespace snex;





dynamic_expression::graph::graph(PooledUIUpdater* u, dynamic_expression* e) :
	simple_visualiser(nullptr, u),
	expr(e)
{
	thickness = 3.0f;
	drawBackground = false;
}

float dynamic_expression::graph::intersectsPath(Path& path, Rectangle<float> b)
{
	PathFlatteningIterator i(path, AffineTransform(), JUCE_LIVE_CONSTANT_OFF(0.6f));

	while (i.next())
	{
		Rectangle<float> pb({ i.x1, i.y1 }, { i.x2, i.y2 });

		if (b.intersectRectangle(pb))
		{
			auto midX = pb.getCentreX();
			return jmax<float>(Math.abs(midX - b.getX()), Math.abs(midX - b.getRight()));
		}
	}

	return 0.0f;
}

juce::NormalisableRange<double> dynamic_expression::graph::getXRange()
{
	if (expr != nullptr && expr->isMathNode)
		return NormalisableRange<double>(-1.0, 1.0);
	else
		return getParameterRange(0).rng;
}

double dynamic_expression::graph::getInputValue()
{
	if (expr != nullptr && expr->isMathNode)
		return expr->lastInput;
	else 
		return getParameter(0);
}

float dynamic_expression::graph::getValue(double x)
{
	if (expr->isMathNode)
		return expr->expr->getFloatValueWithInput(x, expr->lastValue);
	else
		return (float)expr->expr->getValue(x);
}

void dynamic_expression::graph::rebuildPath(Path& path)
{
    if(expr == nullptr)
        return;
    
	auto pRange = getXRange();

	auto v = getInputValue();

	original.clear();

	if (auto j = expr->expr)
	{
		yMin = 100000000.0;
		yMax = -100000000.0;

		auto delta = 1.0f / (float)getWidth();

		auto start = 0.0f;

		gridPath.startNewSubPath(0.0, 0.0f);
		gridPath.lineTo(0.0, 1.0f);
		gridPath.startNewSubPath(1.0, 0.0f);
		gridPath.lineTo(1.0, 1.0f);

		auto xmid = pRange.convertFrom0to1(0.5) - pRange.start / (pRange.end - pRange.start);

		gridPath.startNewSubPath(xmid, 0.0f);
		gridPath.lineTo(xmid, 1.0f);

		if (expr->isMathNode)
		{
			p.startNewSubPath(-1.0f, 0.0f);
			p.startNewSubPath(1.0f, 2.0f);
			original.startNewSubPath(-1.0f, 0.0f);
			original.startNewSubPath(1.0f, 2.0f);
		}

		for (int i = 0; i <= getWidth(); i++)
		{
			auto x = start + (double)i * delta;

			x = pRange.convertFrom0to1(x);

			auto y = getValue(x);

			FloatSanitizers::sanitizeFloatNumber(y);

			yMax = jmax(y, yMax);
			yMin = jmin(y, yMin);

			y = 1.0f - y;

			if (i == 0)
			{
				original.startNewSubPath(x, y);
				path.startNewSubPath(x, y);
			}
			else
			{
				original.lineTo(x, y);

				if (x < v)
					path.lineTo(x, y);
				else
					path.startNewSubPath(x, y);
			}
		}
	}
}

dynamic_expression::editor::editor(dynamic_expression* e, PooledUIUpdater* u, bool isMathNode) :
	ScriptnodeExtraComponent<dynamic_expression>(e, u),
	mathNode(isMathNode),
	d(u),
	eg(u, e),
	debugButton("debug", this, f),
	freezeButton("freeze", this, f)
{
	e->errorLoggerToUse->addListener(this, true);

	

	addAndMakeVisible(d);
	addAndMakeVisible(te);
	addAndMakeVisible(eg);
	addAndMakeVisible(debugButton);
	addAndMakeVisible(freezeButton);

	

	debugButton.setClickingTogglesState(true);
	debugButton.setLookAndFeel(&laf);
	debugButton.setToggleModeWithColourChange(true);
	debugButton.getToggleStateValue().referTo(getObject()->debugEnabled.asJuceValue());
	debugButton.setTooltip("Enable debug mode: Print the calculated values to the log window");
	debugButton.setToggleStateAndUpdateIcon(debugButton.getToggleStateValue().getValue(), true);

	freezeButton.setClickingTogglesState(true);
	freezeButton.setLookAndFeel(&laf);
	freezeButton.setToggleModeWithColourChange(true);
	freezeButton.getToggleStateValue().referTo(getObject()->compileToSnob.asJuceValue());
	freezeButton.setTooltip("Compiles the expression to a portable JIT blob");
	freezeButton.setToggleStateAndUpdateIcon(freezeButton.getToggleStateValue().getValue(), true);

	freezeButton.getToggleStateValue().addListener(this);

	te.setColour(TextEditor::ColourIds::textColourId, Colours::white.withAlpha(0.8f));
	te.setColour(TextEditor::ColourIds::highlightedTextColourId, Colours::black);
	te.setColour(TextEditor::ColourIds::highlightColourId, Colour(SIGNAL_COLOUR));
	te.setColour(TextEditor::ColourIds::backgroundColourId, Colours::transparentBlack);
	te.setColour(TextEditor::ColourIds::focusedOutlineColourId, Colours::transparentBlack);
	te.setColour(CaretComponent::ColourIds::caretColourId, Colours::white);

	te.addListener(this);


	te.setMultiLine(true, true);

	te.setFont(GLOBAL_MONOSPACE_FONT());
	te.getTextValue().referTo(e->code.asJuceValue());
	te.setScrollToShowCursor(true);

	addAndMakeVisible(logger);
	logger.setFont(GLOBAL_MONOSPACE_FONT());
	logger.setMultiLine(true);
	logger.setReadOnly(true);

	logger.setColour(TextEditor::ColourIds::textColourId, Colours::white);
	logger.setColour(TextEditor::ColourIds::highlightedTextColourId, Colours::black);
	logger.setColour(TextEditor::ColourIds::highlightColourId, Colour(SIGNAL_COLOUR));
	logger.setColour(TextEditor::ColourIds::backgroundColourId, Colours::transparentBlack);
	logger.setColour(TextEditor::ColourIds::focusedOutlineColourId, Colours::transparentBlack);

	setSize(300, 180 - (mathNode ? 28 : 0));

	if (e->currentError.failed())
		onError(e->currentError, 1);
}

dynamic_expression::editor::~editor()
{
	freezeButton.getToggleStateValue().removeListener(this);
	getObject()->errorLoggerToUse->removeListener(this);
}

void dynamic_expression::editor::textEditorReturnKeyPressed(TextEditor&)
{
	te.getTextValue().setValue(te.getText());
}

void dynamic_expression::editor::buttonClicked(Button* b)
{

}

String dynamic_expression::editor::getValueString(float v)
{
	v = Math.round(v * 10.0f) / 10.0f;

	return String(v, 1);
}

int dynamic_expression::editor::getYAxisLabelWidth() const
{
	auto minValue = getValueString(eg.yMin);
	auto maxValue = getValueString(eg.yMax);

	auto f = GLOBAL_BOLD_FONT();

	auto v = jmax(f.getStringWidthFloat(maxValue),
		f.getStringWidthFloat(minValue));

	return Math.ceil(v / 10.0f) * 10;
}

void dynamic_expression::editor::drawYAxisValues(Graphics& g)
{
	if (!eg.isVisible())
		return;

	auto minValue = getValueString(eg.yMin);
	auto maxValue = getValueString(eg.yMax);

	auto f = GLOBAL_BOLD_FONT();

	auto a = logger.getBounds();

	auto b = a.removeFromTop(18).removeFromRight(f.getStringWidthFloat(maxValue) + 5.0f).toFloat();

	g.setFont(f);

	g.setColour(Colours::white.withAlpha(0.4f));

	g.drawText(maxValue, b, Justification::left);

	b = a.removeFromBottom(18).removeFromRight(f.getStringWidthFloat(minValue) + 5.0f).toFloat();

	g.drawText(minValue, b, Justification::left);
}

void dynamic_expression::editor::resized()
{
	auto b = getLocalBounds();

	auto teb = b.removeFromTop(codeHeight + JUCE_LIVE_CONSTANT_OFF(8));
	teb.removeFromLeft(70);

	freezeButton.setBounds(teb.removeFromRight(28).removeFromTop(28).reduced(3));
	debugButton.setBounds(teb.removeFromRight(28).removeFromTop(28).reduced(3));
	
	if (!mathNode)
	{
		auto bottom = b.removeFromBottom(28);
		d.setBounds(bottom);
		b.removeFromBottom(UIValues::NodeMargin);
	}
	else
		d.setVisible(false);

	te.setBounds(teb);

	logger.setBounds(b.reduced(UIValues::NodeMargin));
	logger.setScrollbarsShown(false);

	auto egBounds = logger.getBounds();
	egBounds.removeFromRight(getYAxisLabelWidth());

	eg.setBounds(egBounds);
}

void dynamic_expression::editor::onClear(UriError::SourceType s)
{
	for (auto& c : messages)
		c = UriError::ok();

	currentError = {};
	currentWarning = {};

	circularIndex = 0;
}

void dynamic_expression::editor::onError(const UriError& e, int occurrences)
{
	// skip compiler noise
	if (e.sourceType == UriError::SourceType::Compilation &&
		e.errorType == UriError::ErrorType::Info)
		return;

	if (getObject()->baseLocation.sameUriAndProcessorId(e))
	{
		if (e.errorType == UriError::Reset)
		{
			onClear(e.sourceType);
			return;
		}

		if (e.errorType == UriError::Warning)
		{
			currentWarning = e;
			return;
		}

		if (e.errorType == UriError::Error)
		{
			currentError = e;
			return;
		}

		if (e.errorType == UriError::Info &&
			e.sourceType == UriError::SourceType::Runtime)
		{
			messages[circularIndex] = e;
			++circularIndex;
		}
	}
}

juce::Component* dynamic_expression::editor::createExtraComponent(void* obj, PooledUIUpdater* updater)
{
	auto t = static_cast<mothernode*>(obj);

	if (auto n = dynamic_cast<ControlNodeType*>(t))
		return new editor(&n->obj, updater, false);
	else if (auto n = dynamic_cast<MathNodeType*>(t))
		return new editor(&n->obj, updater, true);
    else
    {
        jassertfalse;
        return nullptr;
    }
}

void dynamic_expression::editor::paint(Graphics& g)
{
	auto darkBackground = getLocalBounds().toFloat().removeFromTop(logger.getBottom());

	ScriptnodeComboBoxLookAndFeel::drawScriptnodeDarkBackground(g, darkBackground, false);

	drawYAxisValues(g);

	auto b = darkBackground.removeFromTop(jmax<float>(te.getHeight(), 24 - 3.0)).toFloat();

	Colour resultColours[3] = { Colour(HISE_ERROR_COLOUR),
                                Colour(HISE_WARNING_COLOUR),
                                Colour(HISE_OK_COLOUR) };
    
	g.setColour(Colours::white.withAlpha(0.4f));
	g.setFont(GLOBAL_MONOSPACE_FONT());

	auto ta = b.removeFromLeft(65.0f).translated(0.0f, 4.5f);

    auto op = ta.removeFromTop(16.0f);
    
	g.drawText("output =", op, Justification::topRight);
    
    
    
    auto circleWidth = JUCE_LIVE_CONSTANT_OFF(10.0f);
    auto margin = JUCE_LIVE_CONSTANT_OFF(5);
    auto padding = JUCE_LIVE_CONSTANT_OFF(2);
    float noAlpha = JUCE_LIVE_CONSTANT_OFF(0.2f);
    auto xMargin = JUCE_LIVE_CONSTANT_OFF(8.5f);
    
    ta.removeFromTop(2);
    
    ta.removeFromLeft(xMargin);
    auto c1 = ta.removeFromLeft(circleWidth).withSizeKeepingCentre(circleWidth, circleWidth);
    ta.removeFromLeft(margin);
    auto c2 = ta.removeFromLeft(circleWidth).withSizeKeepingCentre(circleWidth, circleWidth);
    ta.removeFromLeft(margin);
    auto c3 = ta.removeFromLeft(circleWidth).withSizeKeepingCentre(circleWidth, circleWidth);
    
	auto isWarning = currentWarning.failed();
	auto isError = currentError.failed();
    
    g.setColour(resultColours[0].withAlpha(isError ? 0.7f : noAlpha));
    g.drawEllipse(c1, 1.0f);
    g.setColour(resultColours[1].withAlpha((!isError && isWarning) ? 0.7f : noAlpha));
    g.drawEllipse(c2, 1.0f);
    g.setColour(resultColours[2].withAlpha((!isError && !isWarning) ? 0.7f : noAlpha));
    g.drawEllipse(c3, 1.0f);
    
    g.setColour(resultColours[0].withAlpha(isError ? 1.0f : noAlpha));
    g.fillEllipse(c1.reduced(padding));
    g.setColour(resultColours[1].withAlpha((!isError && isWarning) ? 1.0f : noAlpha));
    g.fillEllipse(c2.reduced(padding));
    g.setColour(resultColours[2].withAlpha((!isError && !isWarning) ? 1.0f : noAlpha));
    g.fillEllipse(c3.reduced(padding));
}

void dynamic_expression::editor::timerCallback()
{
	repaint();

	if (getObject() == nullptr)
		return;

	showError = currentError.failed() || currentWarning.failed();

	auto showLogger = debugButton.getToggleState() || showError;

	logger.setVisible(showLogger);

	logger.setText(createMessageList(), dontSendNotification);

	eg.setVisible(!showLogger);

	auto thisHeight = te.getTextHeight();

	auto thisWidth = getYAxisLabelWidth();

	if (thisWidth != ywidth ||
		thisHeight != codeHeight)
	{
		codeHeight = thisHeight;
		ywidth = thisWidth;

		resized();
	}
}

void dynamic_expression::editor::valueChanged(Value& value)
{
	auto frozen = (bool)value.getValue();
	te.setEnabled(!frozen);
}

String dynamic_expression::editor::createMessageList() const
{
	if (currentError.failed())
		return currentError.errorMessage;

	if (currentWarning.failed())
		return currentWarning.errorMessage;

	IndexType ri((int)circularIndex);

	String s;

	for (int i = 0; i < NumMessages; i++)
	{
		auto x = messages[ri];

		if (!x.wasOk())
			s << x.errorMessage << "\n";

		++ri;
	}

	return s;
}

juce::Path dynamic_expression::editor::Factory::createPath(const String& url) const
{
	Path p;

	LOAD_EPATH_IF_URL("freeze", HnodeIcons::freezeIcon);
	LOAD_PATH_IF_URL("debug", SnexIcons::bugIcon);

	return p;
}

dynamic_expression::dynamic_expression() :
	code(PropertyIds::Code, "input"),
	debugEnabled(PropertyIds::Debug, false),
	compileToSnob(PropertyIds::Frozen, false),
	snobBase64(PropertyIds::EmbeddedData, "")
{}

void dynamic_expression::initialise(ObjectWithValueTree* n)
{
	node = dynamic_cast<NodeBase*>(n);

	auto jp = dynamic_cast<JavascriptProcessor*>(node->getScriptProcessor());

	errorLoggerToUse = &jp->errorProvider;

	baseLocation = node->getLocation();
	isMathNode = node->getPath().getParent().getIdentifier() == Identifier("math");

	code.initialise(n);
	snobBase64.initialise(n);
	compileToSnob.initialise(n);
	debugEnabled.initialise(n);

	code.setAdditionalCallback(BIND_MEMBER_FUNCTION_2(dynamic_expression::updateCode), true);
	compileToSnob.setAdditionalCallback(BIND_MEMBER_FUNCTION_2(dynamic_expression::compileSnob), true);
}

void dynamic_expression::updateCode(Identifier id, var newValue)
{
	auto thisCode = newValue.toString();

	if (thisCode == lastCode || compileToSnob.getValue())
		return;

#if HISE_INCLUDE_SNEX
	node->getRootNetwork()->checkAllowCompilationFlag(node, true);

	if (errorLoggerToUse != nullptr)
	{
		errorLoggerToUse->logUriError(UriError::SourceType::Scriptnode, UriError::reset(baseLocation));
		errorLoggerToUse->logUriError(UriError::SourceType::Runtime, UriError::reset(baseLocation));
	}

	ReferenceCountedObjectPtr<JitExpression> jitExpression = new snex::JitExpression(thisCode, baseLocation, errorLoggerToUse, isMathNode);

	if (jitExpression->isValid())
	{
		SimpleReadWriteLock::ScopedWriteLock sl(lock);

		snex::ExpressionBase::Ptr newCode = jitExpression.get();
		std::swap(newCode, expr);
		setError("");
		lastCode = thisCode;
	}
	else
	{
		setError(jitExpression->getErrorMessage());
		lastCode = "";
	}
#else
	setError("Expression compilation requires SNEX compiler");
#endif
}

void dynamic_expression::compileSnob(Identifier id, var newValue)
{
	if (errorLoggerToUse != nullptr)
	{
		errorLoggerToUse->logUriError(UriError::SourceType::Scriptnode,
			UriError::reset(baseLocation));
	}

	if (!(bool)newValue)
	{
		snobBase64.storeValue("", node->getUndoManager());
		updateCode(PropertyIds::Code, var(code.getValue()));
		return;
	}

#if HISE_INCLUDE_SNOB
	using SE = mir_runtime::PortableMirExpression;
#endif

#if USE_BACKEND
	auto mc = node->getScriptProcessor()->getMainController_();
	if (!mc->getExtraDefinitionsValue("HISE_INCLUDE_SNOB", 0) || !mc->getExtraDefinitionsValue("HISE_INCLUDE_SNEX", 0))
	{
		setError("Add HISE_INCLUDE_SNEX=1 and HISE_INCLUDE_SNOB=1 to the extra definitions");
		if (errorLoggerToUse != nullptr)
			errorLoggerToUse->logUriError(UriError::SourceType::Scriptnode, currentError);
		return;
	}

#if HISE_INCLUDE_SNOB && !HISE_HEADLESS_SNEX_COMPILER
	auto [ok, snob] = SE::exportSnob(code.getValue(), isMathNode ? Types::ID::Float : Types::ID::Double);
	
	if (!ok.wasOk())
	{
		setError(ok.getErrorMessage());
		return;
	}

	snobBase64.storeValue(snob.toBase64Encoding(), node->getUndoManager());
#else
	setError("Compile HISE with HISE_INCLUDE_SNOB=1");
#endif

#endif

#if HISE_INCLUDE_SNOB
	auto b64 = snobBase64.getValue();

	if (b64.isNotEmpty())
	{
		MemoryBlock mb;

		if (mb.fromBase64Encoding(b64))
		{
			snex::ExpressionBase::Ptr newExpression = new SE(mb, baseLocation, errorLoggerToUse);

			if (newExpression->isValid())
			{
				SimpleReadWriteLock::ScopedWriteLock sl(lock);
				std::swap(newExpression, expr);
				setError("");
				lastCode = {};
			}
		}
		else
		{
			setError("Can't load Base64 data");
		}
	}
#endif
}

double dynamic_expression::op(double input)
{
	SimpleReadWriteLock::ScopedReadLock sl(lock);

	if (expr != nullptr)
	{
		auto output = expr->getValueUnchecked(input);

		if (debugEnabled.getValue())
		{
			String s;
			s << String(input) << " -> " << String(output);
			logMessage(s);
		}

		return output;
	}
    
    return 0.0;
}

void dynamic_expression::logMessage(const String& message)
{
	auto e = UriError::info(message);
	e.fillLocation(baseLocation);
	errorLoggerToUse->logUriError(UriError::SourceType::Runtime, e);
}

void dynamic_expression::updateUIValue()
{
	if (debugEnabled.getValue() && updateCounter++ > 50)
	{
		updateCounter = 0;

		String s;
		auto output = expr->getFloatValueWithInputUnchecked(lastInput, lastValue);
		s << String(lastInput) << " -> " << String(output);
		logMessage(s);
	}
}

}

