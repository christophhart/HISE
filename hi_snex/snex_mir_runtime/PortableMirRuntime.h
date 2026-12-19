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

/** Loads saved SNEX programs and makes their functions available as native code.

    Each instance owns its program's global variables and native nodes. Loading the
    same file into two instances gives them independent state.

    Loading and destruction may allocate memory or call native constructors/destructors
    and must not run on the audio thread. The caller must ensure that no program function
    is running while its instance is replaced or destroyed; this class does not lock
    running functions against those operations.

    File and instruction checks are not a memory sandbox. Only load programs from
    sources you trust.
*/
class PortableMirRuntime
{
public:
	/** Creates an empty instance. No functions are available until load() succeeds. */
	PortableMirRuntime();
	/** Destroys the program's native objects and releases its generated code and data.
	    All function and metadata pointers obtained from this instance become invalid.
	*/
	~PortableMirRuntime();

	/** Loads a .snob file from memory and generates its native functions.

	    channelCapacity must match the channel configuration used when the program was
	    exported. The file's format, supported operations and native dependencies are
	    checked before the new program replaces this instance's current program.

	    On success, global state is freshly initialized and pointers into the previous
	    program become invalid. On failure, the previous program remains usable.
	    Do not call this while any function from this instance is running.
	*/
	/** Controls whether debug runtime callables execute when the next artifact is loaded.
	    Disabling them removes their calls and argument evaluation before MIR generation.
	    The callable descriptors are still required to identify debug calls.
	*/
	void setEnableDebugCalls(bool shouldEnable) { enableDebugCalls = shouldEnable; }
#if HISE_INCLUDE_SNEX && SNEX_MIR_BACKEND && HISE_INCLUDE_SNEX_PREPROCESSOR
	void setRuntimeDefinitions(const var& values) { runtimeDefinitions = values; }
	void setDumpTargets(String* ast, String* mir) { astDump = ast; mirDump = mir; }
	static Result describeSource(const jit::JitObject& object, PortableMirArtifact::Metadata& metadata,
	                             std::map<String, void*>* addresses);
#endif

	Result load(const MemoryBlock& artifact, int channelCapacity);

	/** Links the saved program with this instance's live runtime callables.
	    Required class and method names and signatures must match exactly. Extra callables
	    are ignored. Receivers are copied into instance-owned storage before linking, so
	    the caller may release its list after this method returns. A failed load preserves
	    the previous instance and its bindings. Do not replace code while it is executing.
	*/
	Result load(const MemoryBlock& artifact, int channelCapacity,
	            const SnexCallableObjectBase::RuntimeCallableList& runtimeCallables);

	static std::pair<Result, PortableMirArtifact::Metadata> parseMetadata(const MemoryBlock& artifact, int channelCapacity);

	/** Checks a saved program without creating executable functions or running it.

	    Verifies the container, payload encoding, channel capacity and callback metadata.
	    Source compilation, import resolution and specialization checks happen at load time.

	    This does not create runtime node instances or replace a loaded program. It can
	    allocate memory and is not suitable for the audio thread. A successful check is
	    not a guarantee that every possible memory access by the program is safe.
	*/
	static Result validate(const MemoryBlock& artifact, int channelCapacity,
	                       PortableMirArtifact::Metadata* output = nullptr);

	/** Returns the address of a function with the given exported name, such as "test".

	    Returns nullptr if no program is loaded, the name is absent, or multiple overloads
	    have that name. Check the matching metadata function's abiSignature before casting
	    this address. An empty abiSignature means no safe native call shape is published.
	    The address remains valid until the next successful load() or this instance's destruction.
	*/
	void* findFunction(const String& name) const;
	/** Returns an overload only if its source name and native invocation ABI both match.
	    Returns nullptr for missing or ambiguous matches. The pointer has the same lifetime
	    as one returned by findFunction(name).
	*/
	void* findFunction(const String& name, const String& abiSignature) const;

	/** Returns information about the currently loaded program, or nullptr if none is loaded.

	    The returned object belongs to this instance. Its pointer remains valid until the
	    next successful load() or destruction; a failed load does not invalidate it.
	*/
	const PortableMirArtifact::Metadata* getMetadata() const;

private:
	struct Helpers;

	/** Builds a new runtime instance and publishes it only when its functions and nodes are ready.
	    mirText must come from the checked program conversion, not directly from an external file.
	*/
	Result loadInternal(PortableMirArtifact::Metadata metadata, int channelCapacity, const String& mirText,
	                    const mir::LoweringInput& input,
	                    const SnexCallableObjectBase::RuntimeCallableList* runtimeCallables = nullptr);
	struct State;
	std::unique_ptr<State> state;
	bool enableDebugCalls = true;
#if HISE_INCLUDE_SNEX && SNEX_MIR_BACKEND && HISE_INCLUDE_SNEX_PREPROCESSOR
	var runtimeDefinitions;
	String* astDump = nullptr;
	String* mirDump = nullptr;
#endif

	JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(PortableMirRuntime)
};

struct PortableMirExpression : public snex::ExpressionBase
{
	PortableMirExpression(const MemoryBlock& snobData, const UriLocation& baseLocation, UriErrorLogger* logger);

	double getValueUnchecked(double input) const final override;

	float getFloatValueWithInputUnchecked(float input, float value) const final override;

	void processUnchecked(dyn<float>& data, float value) const final override;

	bool isValid() const final override;
	Types::ID getFloatType() const final override { return valueType; }

	static std::pair<Result, MemoryBlock> exportSnob(const String& expression, Types::ID valueType);

private:

	PortableMirRuntime rt;
	Types::ID valueType = Types::ID::Void;
	void* functionPtr = nullptr;
	void* processFunctionPtr = nullptr;
};

} // namespace mir_runtime
} // namespace snex
