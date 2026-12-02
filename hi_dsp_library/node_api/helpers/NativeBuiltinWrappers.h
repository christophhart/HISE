#pragma once

namespace scriptnode
{

/** Fixed native callbacks for the SNEX HiseEvent type. */
struct NativeHiseEventWrappers
{
#define NATIVE_EVENT_GET(R, N) static R N(void* obj) { return static_cast<hise::HiseEvent*>(obj)->N(); }
#define NATIVE_EVENT_SET(N) static void N(void* obj, int value) { static_cast<hise::HiseEvent*>(obj)->N(value); }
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
