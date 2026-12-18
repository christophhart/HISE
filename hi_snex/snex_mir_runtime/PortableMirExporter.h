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

namespace snex
{
namespace jit
{
class JitObject;
class Compiler;
} // namespace jit
} // namespace snex

namespace snex
{
namespace mir_runtime
{
using namespace juce;
using namespace hise;

/** Saves compiled SNEX programs so they can be loaded without the SNEX compiler.

    This API is available in the full compiler build. Use PortableMirRuntime to load
    the resulting data in either the full application or the minimal runtime.
*/
struct PortableMirExporter
{
	/** Creates a complete .snob file in memory from a successfully compiled SNEX program.

	    The saved program can recreate its functions, global variables and registered native
	    nodes in another process. Unsupported index operations and calls bound to objects
	    owned by the producing process cause this method to fail; those objects are not
	    silently replaced with null pointers.

	    compiler and object must belong to the same compilation. source is the original
	    source text, and the remaining settings describe that compilation. In particular,
	    numChannels must match the channel configuration used to compile the program.

	    On success, artifact is replaced with the complete file contents. On failure it is
	    unchanged. This method may allocate memory and must not run on the audio thread.
	*/
	static Result write(jit::Compiler& compiler, const jit::JitObject& object, const String& source,
	                    const StringArray& optimizations, const StringArray& includedLibraries, int numChannels,
	                    MemoryBlock& artifact,
	                    const SnexCallableObjectBase::RuntimeCallableList& runtimeCallables = {},
	                    const var& preprocessors = {},
	                    const std::vector<scriptnode::parameter::pod>& parameters = {});
};

} // namespace mir_runtime
} // namespace snex
