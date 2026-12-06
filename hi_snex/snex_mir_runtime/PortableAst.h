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
namespace mir_runtime
{
using namespace juce;
using namespace hise;

/** Saves and restores the description of a compiled SNEX program.

    The description contains the program's syntax tree and the type, function and
    memory-layout information already worked out by the compiler. Restoring it does
    not require parsing SNEX source or including the compiler in the application.

    Ordinary compilation and portable loading convert this description into MIR,
    the intermediate code used to generate native machine code. These methods are
    the building blocks used by PortableMirExporter and PortableMirRuntime; they do
    not, by themselves, make an arbitrary program safe to execute.
*/
struct PortableAst
{
	/** Writes a compiled program's description into a binary memory block.

	    The result contains the syntax tree, type/function descriptions and initial values,
	    not executable code. Calls to native functions are saved by name rather than by
	    their address in this process. Referenced objects owned by this process cannot be
	    saved as portable bindings.

	    bytes is replaced only on success. Use PortableMirArtifact::write to package
	    these bytes as a complete .snob file. No functions are executed by this method.
	*/
	static Result encodeLoweringInput(const mir::LoweringInput& input, MemoryBlock& bytes);

	/** Restores a program description written by encodeLoweringInput().

	    Returns a failure for an unsupported format, unknown instruction names, incomplete
	    data or exceeded size limits. input is unchanged if decoding fails.

	    This checks the encoded representation, not whether all of the program's memory
	    accesses are safe. It neither generates nor executes machine code.
	*/
	static Result decodeLoweringInput(const MemoryBlock& bytes, mir::LoweringInput& input);

	/** Prepares a program's global native-node instances to be recreated when it is loaded.

	    Registered C++ nodes are described by their type and instance names so that the
	    loader can construct fresh objects, rather than copying the original C++ objects.
	    Initial values for ordinary SNEX variables remain part of the description.

	    source is not modified. output is replaced only if preparation succeeds.
	*/
	static Result prepareLoweringInput(const mir::LoweringInput& source, mir::LoweringInput& output);

	/** Generates MIR intermediate code and lists the functions and native code it requires.

	    Converts input using the same code generator as ordinary SNEX compilation. Returns
	    a failure for unsupported operations or native functions that the host cannot supply.
	    It does not link the program, generate machine code or execute its functions.

	    On success, text receives the MIR code and metadata's function, native-node and
	    import lists describe that code. Other metadata fields are left unchanged. These
	    lists may be partly updated on failure; text is replaced only on success.
	*/
	static Result lower(const mir::LoweringInput& input, PortableMirArtifact::Metadata& metadata, String& text);

	static constexpr size_t maxBytes = 4 * 1024 * 1024;
	static constexpr int maxDepth = 64;
	static constexpr int maxNodes = 32768;
	static constexpr int maxStringBytes = 512;

private:
	struct Wire;
	struct InputWire;
	struct Helpers;
};
} // namespace mir_runtime
} // namespace snex
