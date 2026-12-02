#pragma once

#include <cstdint>
#include <vector>

namespace snex::mir_runtime
{

/** Platform-independent metadata stored ahead of the compressed MIR binary. */
struct PortableMirArtifact
{
	struct CallableRequirement
	{
		juce::String id;
		juce::String signature;
	};

	struct NodeRequirement
	{
		juce::String id;
		uint32_t size = 0;
		uint32_t alignment = 0;
	};

	struct ExportedFunction
	{
		juce::String id;
		juce::String signature;
		juce::String mirName;
	};

	struct Metadata
	{
		juce::String sourceHash;
		juce::StringArray optimizations;
		juce::StringArray includedLibraries;
		std::vector<CallableRequirement> callables;
		std::vector<NodeRequirement> nodes;
		juce::StringArray nativeImports;
		std::vector<ExportedFunction> functions;
		juce::MemoryBlock rootDataLayout;
		uint32_t numChannels = 0;
		uint32_t abiVersion = 1;
		uint32_t mirBinaryVersion = 1;
		uint32_t pointerSize = sizeof(void*);
	};

	static constexpr size_t maxMetadataBytes = 1024 * 1024;
	static constexpr size_t maxMirBytes = 64 * 1024 * 1024;
	static constexpr size_t maxCompressedBytes = 64 * 1024 * 1024;

	/** Write a complete .snob artifact. No compiler types or native pointers are stored. */
	static juce::Result write(const Metadata& metadata, const juce::MemoryBlock& mir,
		juce::MemoryBlock& output);

	/** Validate and read a complete artifact before passing any bytes to MIR_read. */
	static juce::Result read(const juce::MemoryBlock& input, Metadata& metadata,
		juce::MemoryBlock& mir);

	static juce::String hashSource(const juce::String& source);
};

} // namespace snex::mir_runtime
