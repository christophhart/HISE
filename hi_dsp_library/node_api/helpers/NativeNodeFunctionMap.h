#pragma once

#include <map>
#include <mutex>
#include <vector>

namespace scriptnode
{

/** Fixed native callbacks and cached parameter metadata for one node specialization. */
struct NativeNodeInfo
{
	struct Parameter
	{
		juce::String name;
		void* function = nullptr;
	};

	void* findFunction(const juce::String& suffix) const
	{
		auto it = functions.find(labelRoot + "_" + suffix);
		return it != functions.end() ? it->second : nullptr;
	}

	juce::String labelRoot;
	size_t size = 0;
	size_t alignment = 0;
	std::vector<Parameter> parameters;
	std::map<juce::String, void*> functions;
};

/** Fixed native callbacks for nodes. Compiler type metadata stays in hi_snex. */
struct NativeNodeFunctionMap
{
	enum Channel : int
	{
		Mono = 1,
		Stereo = 2,
		Dynamic = 4
	};

	// Read entries only after registration finishes; concurrent registration is internally synchronized.
	const std::map<juce::String, void*>& getEntries() const { return entries; }

	/** Get immutable native metadata, constructing parameters once per specialization. */
	static const NativeNodeInfo* getNodeInfo(const juce::String& nodeId);

	/** Enumerate canonical IDs without constructing node parameters. */
	static juce::StringArray getRegisteredNodeIds();

	/** Register only the requested node. Returns false if the ID is unknown. */
	bool registerNode(const juce::String& nodeId);

	/** Register all known nodes, primarily for parity tests and legacy callers. */
	void registerStandardNodes();

private:
	std::mutex registrationMutex;
	std::map<juce::String, void*> entries;
};

} // namespace scriptnode
