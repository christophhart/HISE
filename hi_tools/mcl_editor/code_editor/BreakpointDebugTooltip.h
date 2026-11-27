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


#pragma once

namespace mcl
{

struct DebuggerComponent : public Component,
						   public PathFactory,
						   public ButtonListener,
						   public UriBreakpoint::Owner::UriBreakpointListener
{
	static constexpr int Margin = 20;
	static constexpr int ButtonSize = 22;
	static constexpr int Spacer = 10;

	DebuggerComponent(Component* topLevel, UriBreakpoint::Owner* owner_);
	~DebuggerComponent();

	void onUriBreakpointEvent(const UriBreakpoint& knownBreakpoint, const UriError& breakpointEvent) override;;
	bool matchesUriLocation(const UriLocation& bp) const override;
	void mouseDown(const MouseEvent& e) override;
	void mouseDrag(const MouseEvent& e) override;

	Path createPath(const String& url) const override;

	void buttonClicked(Button* b) override;
	void paint(Graphics& g) override;
	void resized() override;

	bool keyPressed(const KeyPress& k) override;

	void setActive(bool shouldBeActive);

	HiseShapeButton stopButton;
	HiseShapeButton stepIntoButton;
	HiseShapeButton stepOverButton;
	HiseShapeButton stepOutButton;
	HiseShapeButton restartButton;
	HiseShapeButton continueButton;
	ComponentDragger dragger;
	WeakReference<UriBreakpoint::Owner> breakpointController;
	
	bool isActive = false;

	JUCE_DECLARE_WEAK_REFERENCEABLE(DebuggerComponent);
};

struct BreakpointDebugTooltip : public TooltipWithArea::ComponentWithData,
								public PathFactory
{
	struct RowData
	{
		String path;
		String value;
		Colour extraColour;
		int valuePadding = 0;

		int getMessageWidth() const;
		int getPathWidth() const;
		void paint(Graphics& g, Rectangle<float> b);
	};

	static bool isComplexItem(const var& obj);
	static Colour getColourFromVar(const var& value);
	static RowData toDisplayString(const String& path, const var& value);

	struct VarTreeViewItem : public juce::TreeViewItem
	{
		VarTreeViewItem(Component* rootComponent_, const var& value_, const String& path_);

		bool mightContainSubItems() override;
		String getUniqueName() const override;
		int getItemWidth() const override;
		void itemOpennessChanged(bool isNowOpen) override;
		void paintItem(Graphics& g, int width, int height) override;

		RowData message;
		String path;
		var value;

		Component* rootComponent;
	};

	struct Content : public Component,
					 public UriBreakpoint::Owner::UriBreakpointListener
	{
		Content(BreakpointDebugTooltip& parent, UriBreakpoint::Owner* owner_);;
		~Content();

		void triggerEvaluation();
		void resizeTreeView();

		void onUriBreakpointChange(const UriBreakpoint& bp, ChangeType changeType) override {};
		void onUriBreakpointClear() override {};
		void onUriBreakpointAttachTypeChange(const UriBreakpoint& bp, UriBreakpoint::Owner::AttachState newAttachState) override {};
		void onUriBreakpointEvent(const UriBreakpoint& knownBreakpoint, const UriError& breakpointEvent);;

		bool matchesUriLocation(const UriLocation& bp) const override;
		bool matchesUriBreakpointEvent(const UriError& e) const override;
		void resized() override;
		void onEvaluation();
		void paint(Graphics& g) override;

		RowData message;

		mcl::TooltipWithArea::Data data;
		WeakReference<UriBreakpoint::Owner> owner;
		Result r;
		bool pending = true;
		var evaluatedValue;

		ScopedPointer<juce::TreeView> complexViewer;
		UriLocation currentBreakpointLocation;

		JUCE_DECLARE_WEAK_REFERENCEABLE(Content);
	};

	struct PersistentParent : public mcl::TooltipWithArea::ComponentWithData
	{
		PersistentParent(ScopedPointer<Content>& t);

		void paint(Graphics& g) override;
		void resized() override;

		void mouseDown(const MouseEvent& e) override;
		void mouseDrag(const MouseEvent& e) override;

		HiseShapeButton closeButton;
		ScopedPointer<Content> content;
		ComponentDragger dragger;
	};

	BreakpointDebugTooltip(const mcl::TooltipWithArea::Data& d, UriBreakpoint::Owner* owner_);

	Path createPath(const String& url) const override;
	void resized() override;
	void paint(Graphics& g) override;

	ScopedPointer<Content> content;
	HiseShapeButton stickyButton;
};


} // namespace mcl
