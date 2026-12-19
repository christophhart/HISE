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
namespace mir_runtime {
using namespace juce;
using namespace hise;

struct PortableMirSnexObject : public SnexCallableObjectBase
{
	PortableMirSnexObject(const CreateData& cd, const MemoryBlock& mb);

#if HISE_INCLUDE_SNEX
	/** Source export waits for the host to register its runtime callables. */
	explicit PortableMirSnexObject(const CreateData& cd);
#endif

	void finaliseRuntimeCallables() override;

	Result initialiseScriptnodeFunctions() override;

	void registerCallbacks() override;

	MemoryBlock getSnobData() const { return snobData; }
#if HISE_INCLUDE_SNEX && SNEX_MIR_BACKEND && HISE_INCLUDE_SNEX_PREPROCESSOR
	void setDumpTargets(String* ast, String* mir) { instance.setDumpTargets(ast, mir); }
#endif

private:

	PortableMirSnexObject(const CreateData& cd, const MemoryBlock& mb,
	                      std::pair<Result, PortableMirArtifact::Metadata> parsed);
	MemoryBlock snobData;
	snex::mir_runtime::PortableMirRuntime instance;
};

} // namespace mir_runtime
} // namespace snex
