/*  ===========================================================================
*
*   This file is part of HISE.
*   Copyright 2016 Christoph Hart
*
*   HISE is free software: you can redistribute it and/or modify
*   it under the terms of the GNU General Public License as published by
*   the Free Software Foundation, either version 3 of the License, or
*   (at your option any later version.
*
*   HISE is distributed in the hope that it will be useful,
*   but WITHOUT ANY WARRANTY; without even the implied warranty of
*   MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
*   GNU General Public License for more details.
*
*   You should have received a copy of the GNU General Public License
*   along with HISE.  If not, see <http://www.gnu.org/licenses/>.
*
*   Commercial licences for using HISE in an closed source project are
*   available on request. Please visit the project's website to get more
*   information about commercial licencing:
*
*   http://www.hartinstruments.net/hise/
*
*   HISE is based on the JUCE library,
*   which also must be licenced for commercial applications:
*
*   http://www.juce.com
*
*   ===========================================================================
*/


#pragma once

namespace snex {
namespace ui {

using namespace juce;
using namespace hise;

/** SNEX editor attached to an externally owned session. */
class SnexSessionEditor : public juce::Component,
						  public hise::UriErrorLogger::Listener,
						  public juce::ComboBox::Listener,
						  public snex::SnexSession::BackendSelectionListener,
						  public hise::UriBreakpoint::Owner::UriBreakpointListener
{
public:
	SnexSessionEditor(snex::SnexSession::Ptr session_, juce::CodeDocument& document_, const File& f);
	~SnexSessionEditor() override;

	std::function<void()> onSelectFile;
#if USE_BACKEND && HISE_INCLUDE_GRAPH_PREPROCESSOR
	std::function<bool(const UriLocation&, const String&)> openDefinition;
	void setLibraryOwner(const String& owner);
	String navigationProcessorId;
	jit::Diagnostics::Source getLibrarySource();
	String getLibraryOwner() const { return libraryOwner; }
	String updatePlacements(const StringArray& ids);
	void updateProbeRows(const std::map<int, String>& rows);
#endif
	std::function<void(const juce::String& sourceSnapshot, bool fromF5)> onCompileRequested;
	const snex::SnexSession::Ptr session;
	void setSourceFile(const juce::File& file);
	juce::File getSourceFile() const { return editedFile; }

	void resized() override;
	void paint(juce::Graphics& g) override;
	bool keyPressed(const juce::KeyPress& key) override;

	void onBackendSelection(bool useInterpreter) override;
	void onUriBreakpointEvent(const hise::UriBreakpoint&, const hise::UriError& event) override;
	bool matchesUriLocation(const hise::UriLocation& location) const override;

	void comboBoxChanged(ComboBox* cb) override;
	
	mcl::FullEditor& getEditor() { return editor; }
	void refreshDiagnostics();

private:

	void updateCallstackSelector(const UriError& e);

	jit::Diagnostics::Report::Ptr analyse();
#if USE_BACKEND && HISE_INCLUDE_GRAPH_PREPROCESSOR
	mcl::TokenCollection::TokenPtr tokenAt(const CodeDocument::Position& position);
	bool gotoToken(const UriLocation& cursor);
	String libraryOwner;
	StringArray libraryOwners;
	ComboBox ownerSelector, placementSelector;
	StringArray placements;
	std::map<int, String> probeRows;
#endif
	void compile(bool fromF5 = false);
	bool handleDebugKeyPress(const KeyPress& key);
#if USE_BACKEND
	using SessionType = SnexSession::SessionType;
#endif
	void onError(const hise::UriError& error, int numOccurrences) override;
	void onClear(hise::UriErrorLogger::SourceType sourceType) override;
	void onLocationTree(hise::UriLocationTree::Ptr tree) override;

	File editedFile;
	juce::CodeDocument& document;
	mcl::TextDocument textDocument;
	mcl::FullEditor editor;
	struct DiffHighlighter;
	std::unique_ptr<DiffHighlighter> diffHighlighter;
	snex::jit::SnexPathFactory factory;
	hise::HiseShapeButton fileButton { "snex", nullptr, factory };
	hise::HiseShapeButton interpreterButton { "debug", nullptr, factory };
	juce::TextButton compileButton { "Compile" };

	GlobalHiseLookAndFeel laf;

	struct ButtonLaf : public juce::LookAndFeel_V3
	{
		void drawButtonBackground(juce::Graphics& g, juce::Button& b, const juce::Colour&,
			bool over, bool down) override;
		void drawButtonText(juce::Graphics& g, juce::TextButton& b, bool over, bool down) override;
	} buttonLaf;

	JUCE_DECLARE_WEAK_REFERENCEABLE(SnexSessionEditor);
	JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(SnexSessionEditor);

	std::vector<UriLocation::WithExpression> callstack;
	ComboBox callstackSelector;
};

} // namespace ui
} // namespace snex