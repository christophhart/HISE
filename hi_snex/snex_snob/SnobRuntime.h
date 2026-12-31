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
namespace mir { struct CompiledProgram; }
namespace snob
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
class Runtime
{
public:
	/** Borrows a generated entry point and its hidden instance argument. */
	struct BoundFunction
	{
		void* object = nullptr;
		void* function = nullptr;

		explicit operator bool() const noexcept { return object != nullptr && function != nullptr; }
		bool operator==(const BoundFunction& other) const noexcept
		{
			return object == other.object && function == other.function;
		}
		bool operator!=(const BoundFunction& other) const noexcept { return !(*this == other); }
		bool operator==(std::nullptr_t) const noexcept { return !*this; }
		bool operator!=(std::nullptr_t) const noexcept { return static_cast<bool>(*this); }
		friend bool operator==(std::nullptr_t, BoundFunction f) noexcept { return f == nullptr; }
		friend bool operator!=(std::nullptr_t, BoundFunction f) noexcept { return f != nullptr; }

		/** R and Args must match the published abiSignature, without the hidden instance. */
		template <typename R, typename... Args> R call(Args... args) const
		{
			jassert(*this);
			return reinterpret_cast<R(*)(void*, Args...)>(function)(object, args...);
		}
	};

	/** Creates an empty instance. No functions are available until load() succeeds. */
	Runtime();
	/** Destroys the program's native objects and releases its generated code and data.
	    All function and metadata pointers obtained from this instance become invalid.
	*/
	~Runtime();

	/** Invalidate borrowed entries and destroy live roots before releasing receiver classes.
	    The caller must stop processing and disconnect runtime targets first. */
	void clear();

	/** Construct fresh state with this exact specialization, without parsing or compiling again.
	    Off the audio thread only. On failure the destination is unchanged. */
	Result instantiate(Runtime& destination) const;

	struct ProgramMemory
	{
		size_t codeUsed = 0, codeReserved = 0, rootBytes = 0;
	};

	/** Executable storage (including alignment) and logical root image, not total heap usage. */
	ProgramMemory getProgramMemory() const;

	/** Controls whether debug runtime callables execute when the next artifact is loaded.
	    Disabling them removes their calls and argument evaluation before MIR generation.
	    The callable descriptors are still required to identify debug calls.
	*/
	void setEnableDebugCalls(bool shouldEnable) { enableDebugCalls = shouldEnable; }

	/** Opt out of automatic acquisition and publication on subsequent loads. */
	void setProgramReuseEnabled(bool enabled) { reuseEnabled = enabled; }
	/** True only if the current state came from an automatic live-program hit. */
	bool didReuseProgram() const;
	void setRuntimeDefinitions(const var& values) { runtimeDefinitions = values; }
	void setProjectNodes(std::shared_ptr<ProjectNodeProvider> provider) { projectNodes = std::move(provider); }
	void setDumpTargets(String* ast, String* mir) { astDump = ast; mirDump = mir; }
	static Result describeSource(const jit::JitObject& object, Artifact::Metadata& metadata,
	                             std::map<String, BoundFunction>* bindings);

	/** Recompile the embedded source against local types and verify its public interface.
	    The channel capacity must match the exported configuration. A successful load replaces
	    all state and invalidates previous pointers. A failed load preserves the old instance.
	    Do not call this while any function from this instance is running.
	*/
	Result load(const MemoryBlock& artifact, int channelCapacity);

	/** Links the saved program with this instance's live runtime callables.
	    Required class and method names and signatures must match exactly. Extra callables
	    are ignored. Receivers are copied into instance-owned storage before linking, so
	    the caller may release its list after this method returns. A failed load preserves
	    the previous instance and its bindings. Do not replace code while it is executing.
	*/
	Result load(const MemoryBlock& artifact, int channelCapacity,
	            const SnexCallableObjectBase::RuntimeCallableList& runtimeCallables);

	static std::pair<Result, Artifact::Metadata> parseMetadata(const MemoryBlock& artifact, int channelCapacity);

	/** Checks that two published voice specializations expose the same node interface. */
	static Result checkVoicePair(const Artifact::Metadata& mono, const Artifact::Metadata& poly);

	/** Validate already decoded metadata without constructing a program. */
	static Result checkMetadata(const Artifact::Metadata& metadata, int channelCapacity);

	/** Checks a saved program without creating executable functions or running it.

	    Verifies the container, payload encoding, channel capacity and callback metadata.
	    Source compilation, import resolution and specialization checks happen at load time.

	    This does not create runtime node instances or replace a loaded program. It can
	    allocate memory and is not suitable for the audio thread. A successful check is
	    not a guarantee that every possible memory access by the program is safe.
	*/
	static Result validate(const MemoryBlock& artifact, int channelCapacity,
	                       Artifact::Metadata* output = nullptr);

	/** Returns an empty binding for absent or ambiguous names. Check the exported
	    abiSignature before calling. Bindings expire on successful load() or destruction.
	*/
	BoundFunction findFunction(const String& name) const;
	/** Like findFunction(name), but resolves an overload by its nonempty public ABI. */
	BoundFunction findFunction(const String& name, const String& abiSignature) const;

	/** Returns information about the currently loaded program, or nullptr if none is loaded.

	    The returned object belongs to this instance. Its pointer remains valid until the
	    next successful load() or destruction; a failed load does not invalidate it.
	*/
	const Artifact::Metadata* getMetadata() const;
	void setInitialStateTarget(jit::FunctionCollectionBase::InitialState* target) { initialState = target; }

private:
	struct Helpers;
	static ProgramMemory measureProgram(const jit::JitObject& object);
	using Program = std::shared_ptr<const mir::CompiledProgram>;
	static Program shareableProgram(const jit::JitObject& object);
	static Result instantiateProgram(const Program& program, jit::JitObject& object);

	struct State;
	std::unique_ptr<State> state;
	bool enableDebugCalls = true;
	bool reuseEnabled = true;
	var runtimeDefinitions;
	std::shared_ptr<ProjectNodeProvider> projectNodes;
	jit::FunctionCollectionBase::InitialState* initialState = nullptr;
	String* astDump = nullptr;
	String* mirDump = nullptr;

	JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(Runtime)
};

struct Expression : public snex::ExpressionBase
{
	Expression(const MemoryBlock& snobData, const UriLocation& baseLocation, UriErrorLogger* logger);

	double getValueUnchecked(double input) const final override;

	float getFloatValueWithInputUnchecked(float input, float value) const final override;

	void processUnchecked(dyn<float>& data, float value) const final override;

	bool isValid() const final override;
	Types::ID getFloatType() const final override { return valueType; }

#if !HISE_HEADLESS_SNEX_COMPILER
	static std::pair<Result, MemoryBlock> exportSnob(const String& expression, Types::ID valueType);
#endif

private:

	Runtime rt;
	Types::ID valueType = Types::ID::Void;
	Runtime::BoundFunction getFunction;
	Runtime::BoundFunction processFunction;
};

} // namespace snob
} // namespace snex
