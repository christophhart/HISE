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
 *   which also must be licenced for commercial applications:
 *
 *   http://www.juce.com
 *
 *   ===========================================================================
 */

#pragma once

namespace scriptnode
{

using namespace hise;
using namespace juce;


#if HISE_INCLUDE_PROFILING_TOOLKIT
struct NodeProfiler: public DebugSession::ProfileDataSource::ScopedProfiler
{
	NodeProfiler(NodeBase* n, int numSamples_) :
	  ScopedProfiler(n->getRootNetwork()->getCpuProfileFlag() ? n->profileData : nullptr, dynamic_cast<ApiProviderBase::Holder*>(n->getScriptProcessor()))
	{}
};
#else
using NodeProfiler = DummyNodeProfiler;
#endif



class NodeComponent : public ComponentWithMiddleMouseDrag,
					  public DspNetwork::SelectionListener,
					  public ComponentWithDocumentation,
					  public ParameterSourceObject
{
public:

	enum class MenuActions
	{
		CompileToDsl = 1,
		ExportAsSnippet = 3,
		ExportAsTemplate,
		CreateScreenShot,
		EditProperties,
		ExplodeLocalCables,
		WrapIntoDspNetwork,
		WrapIntoChain,
		WrapIntoSplit,
		WrapIntoMulti,
		WrapIntoFrame,
		WrapIntoFix32,
		WrapIntoMidiChain,
		WrapIntoNoMidiChain,
		WrapIntoCloneChain,
		WrapIntoSoftBypass,
		WrapIntoOversample4,
		SurroundWithFeedback,
		SurroundWithMSDecoder,
		numMenuActions
	};

	using Factory = NodeComponentFactory;

	struct Header : public Component,
		public ButtonListener,
        public SettableTooltipClient,
		public DragAndDropTarget
	{
		Header(NodeComponent& parent_);

		void buttonClicked(Button* b) override;

		String getPowerButtonId(bool getOff) const;

		void updatePowerButtonState(Identifier id, var newValue);
		void updateConnectionButton(Identifier id, var newValue);

		void paint(Graphics& g) override;
		void resized() override;

		bool keyPressed(const KeyPress& key) override
		{
			return parent.keyPressed(key);
		}

		void mouseDoubleClick(const MouseEvent& event) override;
		void mouseDown(const MouseEvent& e) override;
		void mouseUp(const MouseEvent& e) override;
		void mouseDrag(const MouseEvent& e) override;
		
		bool isInterestedInDragSource(const SourceDetails&) override;

		void itemDragEnter(const SourceDetails& dragSourceDetails) override
		{
			auto b = powerButton.getLocalBounds();
			isHoveringOverBypass = b.contains(dragSourceDetails.localPosition);

			repaint();
		}

		bool isRootHeader() const
		{
			return parent.node->getRootNetwork()->getRootNode() == parent.node.get();
		}

		void updateColour(Identifier id, var value)
		{
			colour = PropertyHelpers::getColourFromVar(value);
			parent.setColour(complex_ui_laf::NodeColourId, colour);

			SafeAsyncCall::repaint(this);
		}

		void itemDragMove(const SourceDetails& dragSourceDetails) override
		{
			auto b = powerButton.getLocalBounds();
			isHoveringOverBypass = b.contains(dragSourceDetails.localPosition);

			repaint();
		}

		void itemDragExit(const SourceDetails&) override
		{
			isHoveringOverBypass = false;
			repaint();
		}

		virtual void itemDropped(const SourceDetails& dragSourceDetails)
		{
			if (isHoveringOverBypass)
			{
				parent.node->connectToBypass(dragSourceDetails.description);
			}

			isHoveringOverBypass = false;
			repaint();
		}

		void setShowRenameLabel(bool shouldShow);

		ScopedPointer<TextEditor> renameLabel;

		NodeComponent& parent;
		Factory f;

		Colour colour = Colours::transparentBlack;

		valuetree::RecursiveTypedChildListener dynamicPowerUpdater;

		valuetree::PropertyListener powerButtonUpdater;
		valuetree::PropertyListener parameterUpdater;
		valuetree::PropertyListener colourUpdater;
		HiseShapeButton powerButton;
		HiseShapeButton deleteButton;
		HiseShapeButton parameterButton;
#if HISE_DSL_EXPERIMENTAL && USE_BACKEND && HISE_INCLUDE_GRAPH_PREPROCESSOR
		std::unique_ptr<HiseShapeButton> sourceButton, graphDebugButton;
#endif

		TextButton autofixButton;

		bool isDragging = false;

		ComponentDragger d;

		bool isHoveringOverBypass = false;
	};

	NodeComponent(NodeBase* b);;
	virtual ~NodeComponent();

	struct PositionHelpers
	{
		static juce::Rectangle<int> getPositionInCanvasForStandardSliders(const NodeBase* n, Point<int> topLeft);

		static juce::Rectangle<int> createRectangleForParameterSliders(int numParameters, int numColumns);

		static juce::Rectangle<int> withExtraBoundsApplied(const NodeBase* n, Rectangle<int> sliderBounds);

		static juce::Rectangle<int> getPageBounds(int numParameters);

		static void applySliderPositions(Rectangle<int>& b, const Array<Component::SafePointer<Component>>& sliders)
		{
			auto rowHeight = 48 + 28;
			int numPerRow = jlimit(1, jmax(sliders.size(), 1), b.getWidth() / 100);
			int numColumns = jmax(1, (b.getHeight() + 10) / rowHeight);

			auto staticIntend = 0;

			if (numColumns == 2 && numPerRow > 3)
				numPerRow = (int)hmath::ceil((float)sliders.size() / 2.0f);

			staticIntend = (b.getWidth() - numPerRow * 100) / 2;

			auto intendOddRows = (sliders.size() % jmax(1, numPerRow)) != 0;

			auto rowIndex = 0;

			auto row = b.removeFromTop(rowHeight);
			row.removeFromLeft(staticIntend);
			row.removeFromRight(staticIntend);

			for (auto s : sliders)
			{
				auto sliderBounds = row.removeFromLeft(100);

				if (sliderBounds.getWidth() < 100)
				{
					rowIndex++;
					row = b.removeFromTop(rowHeight);

					auto intend = staticIntend;

					if (intendOddRows && (rowIndex % 2 != 0))
						intend += 50;

					row.removeFromLeft(intend);
					row.removeFromRight(staticIntend);

					sliderBounds = row.removeFromLeft(100);
				}

				if (b.getHeight() > 0)
					sliderBounds.removeFromBottom(10);

				s->setBounds(sliderBounds);
			}
		}
	};

	void paint(Graphics& g) override;
	void paintOverChildren(Graphics& g) override;
	void resized() override;

	double getParameterValue(int index) const override
	{
		jassert(isPositiveAndBelow(index, node->getNumParameters()));
		return node->getParameterFromIndex(index)->getValue();
	}

	InvertableParameterRange getParameterRange(int index) const override
	{
		jassert(isPositiveAndBelow(index, node->getNumParameters()));
		return RangeHelpers::getDoubleRange(node->getParameterFromIndex(index)->data);
	}

	PrepareSpecs getLastPrepareSpecs() const override { return node->getLastPrepareSpecs(); }

	ValueTree getValueTree() const override { return node->getValueTree(); }

	UndoManager* getUndoManager() const override { return node->getUndoManager(); }

	bool keyPressed(const KeyPress& key) override
	{
		if(key == KeyPress::F2Key)
		{
			header.setShowRenameLabel(true);
			return true;
		}

		return false;
	}

	MarkdownLink getLink() const override;

	void selectionChanged(const NodeBase::List& selection) override;

	struct PopupHelpers
	{
		static int isWrappable(NodeBase* n);

		static void wrapIntoNetwork(NodeBase* node, bool makeCompileable=false);

		static void wrapIntoChain(NodeBase* node, MenuActions result, String idToUse = String());
	};

	

	


	virtual void fillContextMenu(PopupMenu& m);

	virtual void handlePopupMenuResult(int result);

	virtual Colour getOutlineColour() const;

	Colour getHeaderColour() const;

	static void drawTopBodyGradient(Graphics& g, Rectangle<float> b, float alpha=0.1f, float height=15.0f);

#if HISE_DSL_EXPERIMENTAL && USE_BACKEND && HISE_INCLUDE_GRAPH_PREPROCESSOR
	bool canCompileToDsl() const;
#endif

	bool isRoot() const;
	bool isFolded() const;
	bool isDragged() const;
	bool isSelected() const;
	bool isBeingCopied() const;

	void repaintAllNodes()
	{
		repaint();

		for (int i = 0; i < getNumChildComponents(); i++)
		{
			if (auto childNode = dynamic_cast<NodeComponent*>(getChildComponent(i)))
			{
				childNode->repaintAllNodes();
			}
		}
	}

	bool wasSelected = false;
	ValueTree dataReference;

	ReferenceCountedObjectPtr<NodeBase> node;
	Header header;

	valuetree::PropertyListener repaintListener;

	JUCE_DECLARE_WEAK_REFERENCEABLE(NodeComponent);
};




struct DeactivatedComponent : public NodeComponent
{
	DeactivatedComponent(NodeBase* b);

	void paint(Graphics& g) override;
	void resized() override;
};



}
