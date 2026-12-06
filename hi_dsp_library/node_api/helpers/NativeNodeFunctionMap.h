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

namespace scriptnode
{
using namespace juce;
using namespace hise;

/** Describes the native functions and storage requirements of one concrete DSP node type.

    For example, core::gain<1> and core::gain<NUM_POLYPHONIC_VOICES> have separate
    descriptions. Registered descriptions are cached for the application's lifetime
    and do not depend on a SNEX compiler instance remaining alive.
*/
struct NativeNodeInfo
{
	/** A parameter name and its native setter callback, taking the node pointer and a double value. */
	struct Parameter
	{
		String name;
		void* function = nullptr;
	};

	/** Returns a registered callback by its suffix, eg. "reset_v", or nullptr if it is absent.
	    The node's labelRoot is added automatically; do not include it in suffix.
	*/
	void* findFunction(const String& suffix) const
	{
		auto it = functions.find(labelRoot + "_" + suffix);
		return it != functions.end() ? it->second : nullptr;
	}

	/** Constructs a node in caller-owned storage of at least size bytes and the required alignment.
	    The storage must not already contain a live node. The wrapper does not allocate the
	    storage block; the node's own constructor may allocate resources.
	*/
	void (*construct)(void*) = nullptr;
	/** Destroys a previously constructed node without freeing its enclosing storage block.
	    Call exactly once for each successful construction, before releasing the storage.
	*/
	void (*destruct)(void*) = nullptr;

	String labelRoot;
	size_t size = 0;
	size_t alignment = 0;
	std::vector<Parameter> parameters;
	std::map<String, void*> functions;
};

/** Supplies the C++ functions used to call registered DSP nodes from generated code.

    Static lookups provide cached node descriptions without registering every node.
    An instance can collect the function entries needed by selected node types.
    Saved programs identify these types and functions by name; this registry supplies
    the actual addresses and C++ storage requirements in the loading process.
*/
struct NativeNodeFunctionMap
{
	enum Channel : int
	{
		Mono = 1,
		Stereo = 2,
		Dynamic = 4
	};

	/** Returns the function entries collected by registerNode() or registerStandardNodes().
	    The map belongs to this object and is initially empty. Finish registration before
	    reading it; the returned reference is not safe for concurrent reads and registration.
	*/
	const std::map<String, void*>& getEntries() const
	{
		return entries;
	}

	/** Returns the description for an exact registered node type name, or nullptr if unknown.

	    The result is immutable and remains valid for the application's lifetime. Its
	    parameter descriptions are created on first use and cached for that type. First
	    use can construct a temporary node and allocate memory, so keep it off the audio thread.
	*/
	static const NativeNodeInfo* getNodeInfo(const String& nodeId);

	/** Finds a native callback using its full generated function name.
	    Returns nullptr if the name is not supplied by a registered node. On success,
	    factoryId, if non-null, receives the node type name; it is unchanged on failure.
	    The matching node's cached description may be created by this call.
	*/
	static void* findRegisteredFunction(const String& label, String* factoryId = nullptr);

	/** Returns all registered concrete node type names.
	    This does not construct their parameter descriptions or register their functions
	    in this instance. Use getNodeInfo() or registerNode() for the types actually needed.
	*/
	static StringArray getRegisteredNodeIds();

	/** Adds the callbacks for one registered node type to this instance's function map.
	    Returns false for an unknown type name. Repeating a registration keeps existing
	    identical entries. Concurrent registration is serialized, but getEntries() must
	    only be read after registration has finished. This method may allocate memory.
	*/
	bool registerNode(const String& nodeId);

	/** Adds callbacks for every known node type to this instance's function map.
	    This also creates any node descriptions that have not yet been cached. Prefer
	    registerNode() when only a few types are needed, to avoid unnecessary setup work.
	*/
	void registerStandardNodes();

private:
	struct Helpers;

	std::mutex registrationMutex;
	std::map<String, void*> entries;
};

} // namespace scriptnode
