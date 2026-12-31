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





namespace snex {
namespace mir {
using namespace juce;
using namespace hise;


MirBuilder::MirBuilder(const LoweringInput& input) :
	root(input.ast)
{
	UriErrorLogger::SimpleProfiler setup("MIR builder setup");
	currentState = new State();
	currentState->input = input;
	currentState->functionManager.input = &currentState->input;
	currentState->dataManager.setDataLayout(input.dataLayouts);

	SNEX_MIR_NODE_NAMES(REGISTER_TYPE)

    

    REGISTER_INLINER(dyn_referTo_ppii);
    REGISTER_INLINER(dyn_size_i);
	REGISTER_INLINER(heap_size_i);
	REGISTER_INLINER(heap_isEmpty_i);
	REGISTER_INLINER(heap_setSize_vi);
	REGISTER_INLINER(heap_makeCopyOf_vp);
	REGISTER_INLINER(heap_copyFrom_vp);
	REGISTER_INLINER(heap_copyTo_vp);
	REGISTER_INLINER(ProcessData_toEventData_p);
    REGISTER_INLINER(ProcessData_toChannelData_pp);
	REGISTER_INLINER(ProcessData_begin_p);
	REGISTER_INLINER(ProcessData_size_i);
	REGISTER_INLINER(ProcessData_subscript);
	REGISTER_INLINER(ProcessData_toFrameData_p);

	// The dynamic view has the same layout and channel operations as fixed process data.
	for (auto suffix : { "toEventData_p", "toChannelData_pp", "begin_p", "size_i" })
	{
		auto name = String(suffix);
		currentState->inlinerManager.registerInliner("ProcessDataDyn_" + name,
			currentState->inlinerManager.getInliner("ProcessData_" + name));
	}

	REGISTER_INLINER(FrameProcessor_next_i);
	REGISTER_INLINER(FrameProcessor_begin_p);
	REGISTER_INLINER(FrameProcessor_size_i);
	REGISTER_INLINER(FrameProcessor_subscript);

	REGISTER_INLINER(PolyData_get_i);
	REGISTER_INLINER(PolyData_get_f);
	REGISTER_INLINER(PolyData_get_d);
	REGISTER_INLINER(PolyData_get_p);
	REGISTER_INLINER(PolyData_prepare_vp);
	REGISTER_INLINER(PolyData_begin_p);
	REGISTER_INLINER(PolyData_size_i);
	
}

MirBuilder::~MirBuilder()
{
	delete currentState;
}

const RootFunctionIndex& MirBuilder::getRootFunctionIndex() const
{
	return currentState->functionManager.roots;
}

Result MirBuilder::parse()
{
	UriErrorLogger::SimpleProfiler parsing("MIR tree traversal");
	try
	{
		{
			UriErrorLogger::SimpleProfiler indexing("root function indexing");
			currentState->functionManager.roots.build(currentState->input);
		}

		currentState->rootLayout.build(currentState->input);
		for (const auto& item : currentState->rootLayout.entries)
			currentState->dataManager.addGlobalData(item.second.id, item.second.type);

		return parseInternal(root);
	}
	catch (const String& error)
	{
		return Result::fail(error);
	}
}

const RootLayout& MirBuilder::getRootLayout() const
{
	return currentState->rootLayout;
}

ValueTree MirBuilder::getGlobalData()
{
    return currentState->dataManager.getGlobalData();
}

String MirBuilder::getMirText() const
{
	UriErrorLogger::SimpleProfiler formatting("MIR text generation");
	return currentState->toString(true);
}

Result MirBuilder::parseInternal(const ValueTree& v)
{
	return currentState->processTreeElement(v);
}

bool MirBuilder::checkAndFinish(const Result& r)
{
	if (r.failed())
	{
		return true;
	}

	return r.failed();
}

}
}
