#pragma once

namespace snex::jit { class JitObject; }

namespace snex::mir_runtime
{

/** Compiler-side export only. Never include this API in the minimal runtime. */
struct PortableMirExporter
{
	static juce::Result write(const jit::JitObject& object, const juce::String& source,
		const juce::StringArray& optimizations, const juce::StringArray& includedLibraries,
		int numChannels, const juce::Array<jit::StaticFunctionPointer>& compilerFunctions,
		juce::MemoryBlock& artifact);
};

} // namespace snex::mir_runtime
