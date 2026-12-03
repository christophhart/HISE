#pragma once

#include "PortableMirArtifact.h"
#include <memory>

namespace snex::mir_runtime
{

/** An instance-owned binary MIR linker. Call load off the audio thread. */
class PortableMirRuntime
{
public:
	PortableMirRuntime();
	~PortableMirRuntime();

	/** The capacity must match the one used while exporting. */
	juce::Result load(const juce::MemoryBlock& artifact, int channelCapacity);

#if SNEX_MIR_LOWERING_TESTS
	/** Trusted M1 test input only. This is not an external portable-artifact loader. */
	juce::Result loadLoweringInputForTesting(const mir::LoweringInput& input,
		const PortableMirArtifact::Metadata& metadata, int channelCapacity, juce::String& mirText,
		const juce::String& expectedMir = {});
#endif

	/** Returned code remains valid until the next load or destruction. */
	void* findFunction(const juce::String& name) const;
	const PortableMirArtifact::Metadata* getMetadata() const;

private:
	juce::Result loadInternal(PortableMirArtifact::Metadata metadata, const juce::MemoryBlock& binary,
		int channelCapacity, const juce::String* mirText);
	struct State;
	std::unique_ptr<State> state;

	JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(PortableMirRuntime)
};

} // namespace snex::mir_runtime
