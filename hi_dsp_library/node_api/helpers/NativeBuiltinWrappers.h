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


/** Fixed native callbacks for the SNEX HiseEvent type. */
struct NativeHiseEventWrappers
{
#define NATIVE_EVENT_GET(R, N) static R N(void* obj) { return static_cast<HiseEvent*>(obj)->N(); }
#define NATIVE_EVENT_SET(N) static void N(void* obj, int value) { static_cast<HiseEvent*>(obj)->N(value); }
	NATIVE_EVENT_GET(int, getNoteNumber)
	NATIVE_EVENT_GET(int, getVelocity)
	NATIVE_EVENT_GET(int, getChannel)
	NATIVE_EVENT_SET(setVelocity)
	NATIVE_EVENT_SET(setChannel)
	NATIVE_EVENT_SET(setNoteNumber)
	NATIVE_EVENT_GET(int, getTimeStamp)
	NATIVE_EVENT_GET(int, isNoteOn)
	NATIVE_EVENT_GET(double, getFrequency)
	NATIVE_EVENT_GET(int, isEmpty)
	NATIVE_EVENT_GET(void, clear)
	NATIVE_EVENT_GET(int, getEventId)
#undef NATIVE_EVENT_SET
#undef NATIVE_EVENT_GET
};

} // namespace scriptnode
