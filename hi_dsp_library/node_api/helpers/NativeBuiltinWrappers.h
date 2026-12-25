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
#define NATIVE_EVENT_READ(R, N, F) static R N(void* obj) { return static_cast<HiseEvent*>(obj)->F(); }
#define NATIVE_EVENT_WRITE(N, F) static void N(void* obj, int value) { static_cast<HiseEvent*>(obj)->F(value); }
#define NATIVE_EVENT_GET(R, N) NATIVE_EVENT_READ(R, N, N)
#define NATIVE_EVENT_SET(N) NATIVE_EVENT_WRITE(N, N)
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
	NATIVE_EVENT_GET(int, isNoteOff)
	NATIVE_EVENT_GET(int, isArtificial)
	NATIVE_EVENT_GET(int, isProgramChange)
	NATIVE_EVENT_GET(int, getControllerNumber)
	NATIVE_EVENT_GET(int, getGain)
	NATIVE_EVENT_SET(setGain)
	NATIVE_EVENT_GET(int, getTransposeAmount)
	NATIVE_EVENT_SET(setTransposeAmount)
	NATIVE_EVENT_GET(int, getCoarseDetune)
	NATIVE_EVENT_SET(setCoarseDetune)
	NATIVE_EVENT_GET(int, getFineDetune)
	NATIVE_EVENT_SET(setFineDetune)
	NATIVE_EVENT_GET(int, getStartOffset)
	NATIVE_EVENT_SET(setStartOffset)
	NATIVE_EVENT_SET(ignoreEvent)
	NATIVE_EVENT_READ(int, getTimestamp, getTimeStamp)
	NATIVE_EVENT_WRITE(setTimestamp, setTimeStamp)
	NATIVE_EVENT_WRITE(delayEvent, addToTimeStamp)
	NATIVE_EVENT_READ(int, isMonophonicAfterTouch, isChannelPressure)
	NATIVE_EVENT_READ(int, getMonophonicAftertouchPressure, getChannelPressureValue)
	NATIVE_EVENT_WRITE(setMonophonicAfterTouchPressure, setChannelPressureValue)
	NATIVE_EVENT_READ(int, isPolyAftertouch, isAftertouch)
	NATIVE_EVENT_READ(int, getPolyAfterTouchNoteNumber, getAfterTouchNumber)
	NATIVE_EVENT_READ(int, getPolyAfterTouchPressureValue, getAfterTouchValue)
#undef NATIVE_EVENT_SET
#undef NATIVE_EVENT_GET
#undef NATIVE_EVENT_WRITE
#undef NATIVE_EVENT_READ

	static void setType(void* obj, int type)
	{
		if (isPositiveAndBelow(type, (int)HiseEvent::Type::numTypes))
			static_cast<HiseEvent*>(obj)->setType((HiseEvent::Type)type);
	}

	static int getProgramChangeNumber(void* obj)
	{
		auto e = static_cast<HiseEvent*>(obj);
		return e->isProgramChange() ? e->getProgramChangeNumber() : -1;
	}

	static int isController(void* obj)
	{
		auto e = static_cast<HiseEvent*>(obj);
		return e->isController() || e->isPitchWheel() || e->isAftertouch();
	}

	static void setControllerNumber(void* obj, int number)
	{
		auto e = static_cast<HiseEvent*>(obj);

		if (number == HiseEvent::AfterTouchCCNumber)
			e->setType(HiseEvent::Type::Aftertouch);
		else if (number == HiseEvent::PitchWheelCCNumber)
			e->setType(HiseEvent::Type::PitchBend);
		else
			e->setControllerNumber(number);
	}

	static int getControllerValue(void* obj)
	{
		auto e = static_cast<HiseEvent*>(obj);
		return e->isPitchWheel() ? e->getPitchWheelValue() : e->getControllerValue();
	}

	static void setControllerValue(void* obj, int value)
	{
		auto e = static_cast<HiseEvent*>(obj);

		if (e->isPitchWheel())
			e->setPitchWheelValue(value);
		else
			e->setControllerValue(value);
	}

	static void setPolyAfterTouchNoteNumberAndPressureValue(void* obj, int noteNumber, int pressure)
	{
		static_cast<HiseEvent*>(obj)->setAfterTouchValue(noteNumber, pressure);
	}
};

} // namespace scriptnode
