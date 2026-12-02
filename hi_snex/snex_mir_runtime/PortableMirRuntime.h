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

	/** Returned code remains valid until the next load or destruction. */
	void* findFunction(const juce::String& name) const;
	const PortableMirArtifact::Metadata* getMetadata() const;

private:
	struct State;
	std::unique_ptr<State> state;

	JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(PortableMirRuntime)
};

} // namespace snex::mir_runtime
