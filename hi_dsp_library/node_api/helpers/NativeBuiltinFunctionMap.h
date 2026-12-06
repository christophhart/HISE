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

/** Maps generated function names to the application's built-in C++ functions.

    This covers Math functions and wrappers for types such as HiseEvent and ramps;
    native DSP nodes are registered separately by NativeNodeFunctionMap. Both the
    full compiler and minimal loader use these same addresses, without requiring
    the compiler's type descriptions in the loading application.
*/
struct NativeBuiltinFunctionMap
{
	/** Returns the registered function names and their native addresses.
	    The map belongs to this object and is initially empty. Call registerStandardFunctions()
	    before reading it, and do not read it concurrently with registration.
	*/
	const std::map<String, void*>& getEntries() const
	{
		return entries;
	}

	/** Adds the standard built-in functions to this map.
	    Repeating registration retains existing entries with the same address. This is
	    setup work that may allocate memory, not an audio-thread operation.
	*/
	void registerStandardFunctions();

	/** Returns whether a standard built-in call requires an object pointer.
	    Math functions are static; the other recognised built-ins operate on an object.
	    Only use this for a name already found in getEntries(); it does not check whether
	    an arbitrary name is registered or whether a supplied object address is valid.
	*/
	bool requiresReceiver(const String& label) const
	{
		return !label.startsWith("Math_");
	}

private:
	std::map<String, void*> entries;
};

} // namespace scriptnode
