/*  ===========================================================================
*
*   This file is part of HISE.
*   Copyright 2026 Christoph Hart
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
*   Commercial licences for using HISE in a closed source project are
*   available on request. Please visit the project's website to get more
*   information about commercial licensing:
*
*   http://www.hartinstruments.net/hise/
*
*   HISE is based on the JUCE library,
*   which also must be licensed for commercial applications:
*
*   http://www.juce.com
*
*   ===========================================================================
*/

#pragma once

namespace snex {
namespace snob {
using namespace juce;
using namespace hise;

struct CallableObject : public SnexCallableObjectBase
{
	CallableObject(const CreateData& cd, const MemoryBlock& mb);

#if !HISE_HEADLESS_SNEX_COMPILER
	/** Source export waits for the host to register its runtime callables. */
	explicit CallableObject(const CreateData& cd, std::unique_ptr<SnexSession::CodeProvider> source = nullptr);
#endif

	void clearRuntimeCallables() override;
	void finaliseRuntimeCallables() override;

	Result initialiseScriptnodeFunctions() override;

	void registerCallbacks() override;

	void setInitialStateTarget(jit::FunctionCollectionBase::InitialState* target)
	{
		instance.setInitialStateTarget(target);
	}

	MemoryBlock getSnobData() const { return snobData; }
	void setDumpTargets(String* ast, String* mir) { instance.setDumpTargets(ast, mir); }

private:

	CallableObject(const CreateData& cd, const MemoryBlock& mb,
	               std::pair<Result, Artifact::Metadata> parsed);
#if !HISE_HEADLESS_SNEX_COMPILER
	std::unique_ptr<SnexSession::CodeProvider> sourceProvider;
#endif
	MemoryBlock snobData;
	Runtime instance;
};

} // namespace snob
} // namespace snex
