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
namespace Types {
using namespace juce;

struct FilterNodeLibrary : public LibraryBuilderBase
{
	using LibraryBuilderBase::LibraryBuilderBase;
	Identifier getFactoryId() const override { RETURN_STATIC_IDENTIFIER("filters"); }
	Result registerTypes() override;
};

struct DynamicsNodeLibrary : public LibraryBuilderBase
{
	using LibraryBuilderBase::LibraryBuilderBase;
	Identifier getFactoryId() const override { RETURN_STATIC_IDENTIFIER("dynamics"); }
	Result registerTypes() override;
};

struct JuceNodeLibrary : public LibraryBuilderBase
{
	using LibraryBuilderBase::LibraryBuilderBase;
	Identifier getFactoryId() const override { RETURN_STATIC_IDENTIFIER("jdsp"); }
	Result registerTypes() override;
};

void registerProjectNodes(jit::Compiler& c, int numChannels, const std::shared_ptr<ProjectNodeProvider>& provider);

struct RoutingNodeLibrary : public LibraryBuilderBase
{
	using LibraryBuilderBase::LibraryBuilderBase;
	Identifier getFactoryId() const override { RETURN_STATIC_IDENTIFIER("routing"); }
	Result registerTypes() override;
};

struct ControlNodeLibrary : public LibraryBuilderBase
{
	using LibraryBuilderBase::LibraryBuilderBase;
	Identifier getFactoryId() const override { RETURN_STATIC_IDENTIFIER("control"); }
	Result registerTypes() override;
};

struct AnalyseNodeLibrary : public LibraryBuilderBase
{
	using LibraryBuilderBase::LibraryBuilderBase;
	Identifier getFactoryId() const override { RETURN_STATIC_IDENTIFIER("analyse"); }
	Result registerTypes() override;
};

struct CoreNodeLibrary : public LibraryBuilderBase
{
	CoreNodeLibrary(Compiler& c_, int numChannels_) :
		LibraryBuilderBase(c_, numChannels_)
	{}

	/** Override this and return a namespace. */
	Identifier getFactoryId() const override { RETURN_STATIC_IDENTIFIER("core"); }

	/** override this method and register all types. */
	Result registerTypes() override;
};

struct FxNodeLibrary : public LibraryBuilderBase
{
	FxNodeLibrary(Compiler& c_, int numChannels_) :
		LibraryBuilderBase(c_, numChannels_)
	{}

	/** Override this and return a namespace. */
	Identifier getFactoryId() const override { RETURN_STATIC_IDENTIFIER("fx"); }

	/** override this method and register all types. */
	Result registerTypes() override;
};

struct MathNodeLibrary : public LibraryBuilderBase
{
	MathNodeLibrary(Compiler& c_, int numChannels_) :
		LibraryBuilderBase(c_, numChannels_)
	{}

	/** Override this and return a namespace. */
	Identifier getFactoryId() const override { RETURN_STATIC_IDENTIFIER("math"); }

	/** override this method and register all types. */
	Result registerTypes() override;
};

}
}
