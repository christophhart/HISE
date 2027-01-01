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

namespace scriptnode
{
using namespace juce;
using namespace hise;

#if HI_RUN_UNIT_TESTS
struct TracedConnection : runtime_target::connection
{
	mutable int forwards = 0;
};

std::unique_ptr<runtime_target::connection> NativeRuntimeCable::createTracedConnection(const int*& forwards)
{
	auto c = std::make_unique<TracedConnection>();
	forwards = &c->forwards;
	return c;
}
#endif

void NativeRuntimeCable::connect(void* p, int add, const runtime_target::connection* c, int hash)
{
#if HI_RUN_UNIT_TESTS
	// Only the original borrowed object can update the caller's counter, not a copy.
	if (auto traced = dynamic_cast<const TracedConnection*>(c)) ++traced->forwards;
#endif
	auto& cable = *static_cast<Cable*>(p);
	cable.getIndex().hash = hash;
	cable.connectToRuntimeTarget(add != 0, *c);
}

void NativeBuiltinFunctionMap::registerStandardFunctions()
{
	const auto add = [this](const String& label, void* pointer)
	{
		auto result = entries.emplace(label, pointer);

		jassert(result.second || result.first->second == pointer);
	};

	auto addCursor = [&](auto* cursor, const String& channels)
	{
		using Cursor = std::remove_pointer_t<decltype(cursor)>;
		auto id = "BlockCursor" + channels;
		add(id + "_" + id + "_v", (void*)Cursor::construct);
		add(id + "__dest" + id + "_v", (void*)Cursor::destroy);
		add(id + "_start_vp_ProcessData_" + channels + "__i", (void*)Cursor::start);
		add(id + "_next_i", (void*)Cursor::next);
		add(id + "_block_p", (void*)Cursor::block);
		add(id + "_event_p", (void*)Cursor::event);
	};
	addCursor(static_cast<NativeBlockCursor<1>*>(nullptr), "1");
	addCursor(static_cast<NativeBlockCursor<2>*>(nullptr), "2");

	add("RuntimeCable_RuntimeCable_v", (void*)NativeRuntimeCable::construct);
	add("RuntimeCable__destRuntimeCable_v", (void*)NativeRuntimeCable::destroy);
	add("RuntimeCable_bind_vp_CableBinding", (void*)NativeRuntimeCable::bind);
	add("RuntimeCable_setValue_vd", (void*)NativeRuntimeCable::setValue);
	add("RuntimeCable_prepare_vp_PrepareSpecs_i", (void*)NativeRuntimeCable::prepare);
	add("RuntimeCable_connectToRuntimeTarget_vip_runtime_target_connection_i", (void*)NativeRuntimeCable::connect);

	add("DataReadLock_DataReadLock_vpi", (void*)NativeDataReadLock::Wrappers::constructor);
	add("DataReadLock_DataReadLock_vp_ExternalData_i", (void*)NativeDataReadLock::Wrappers::constructor);
	add("DataReadLock__destDataReadLock_v", (void*)NativeDataReadLock::Wrappers::destructor);
	add("DataReadLock_isLocked_i", (void*)NativeDataReadLock::Wrappers::isLocked);

	add("ModValue_getChangedValue_id", (void*)snex::NativeModValueWrappers::getChangedValue);
	add("ModValue_getModValue_d", (void*)snex::NativeModValueWrappers::getModValue);
	add("ModValue_setModValue_vd", (void*)snex::NativeModValueWrappers::setModValue);
	add("ModValue_setModValueIfChanged_vd", (void*)snex::NativeModValueWrappers::setModValueIfChanged);

	add("HiseEvent_clear_v", (void*)NativeHiseEventWrappers::clear);
	add("HiseEvent_getChannel_i", (void*)NativeHiseEventWrappers::getChannel);
	add("HiseEvent_delayEvent_vi", (void*)NativeHiseEventWrappers::delayEvent);
	add("HiseEvent_getCoarseDetune_i", (void*)NativeHiseEventWrappers::getCoarseDetune);
	add("HiseEvent_getControllerNumber_i", (void*)NativeHiseEventWrappers::getControllerNumber);
	add("HiseEvent_getControllerValue_i", (void*)NativeHiseEventWrappers::getControllerValue);
	add("HiseEvent_getEventId_i", (void*)NativeHiseEventWrappers::getEventId);
	add("HiseEvent_getFineDetune_i", (void*)NativeHiseEventWrappers::getFineDetune);
	add("HiseEvent_getFrequency_d", (void*)NativeHiseEventWrappers::getFrequency);
	add("HiseEvent_getGain_i", (void*)NativeHiseEventWrappers::getGain);
	add("HiseEvent_getMonophonicAftertouchPressure_i", (void*)NativeHiseEventWrappers::getMonophonicAftertouchPressure);
	add("HiseEvent_getNoteNumber_i", (void*)NativeHiseEventWrappers::getNoteNumber);
	add("HiseEvent_getPolyAfterTouchNoteNumber_i", (void*)NativeHiseEventWrappers::getPolyAfterTouchNoteNumber);
	add("HiseEvent_getPolyAfterTouchPressureValue_i", (void*)NativeHiseEventWrappers::getPolyAfterTouchPressureValue);
	add("HiseEvent_getProgramChangeNumber_i", (void*)NativeHiseEventWrappers::getProgramChangeNumber);
	add("HiseEvent_getStartOffset_i", (void*)NativeHiseEventWrappers::getStartOffset);
	add("HiseEvent_getTimeStamp_i", (void*)NativeHiseEventWrappers::getTimeStamp);
	add("HiseEvent_getTimestamp_i", (void*)NativeHiseEventWrappers::getTimestamp);
	add("HiseEvent_getTransposeAmount_i", (void*)NativeHiseEventWrappers::getTransposeAmount);
	add("HiseEvent_getVelocity_i", (void*)NativeHiseEventWrappers::getVelocity);
	add("HiseEvent_ignoreEvent_vi", (void*)NativeHiseEventWrappers::ignoreEvent);
	add("HiseEvent_isArtificial_i", (void*)NativeHiseEventWrappers::isArtificial);
	add("HiseEvent_isController_i", (void*)NativeHiseEventWrappers::isController);
	add("HiseEvent_isEmpty_i", (void*)NativeHiseEventWrappers::isEmpty);
	add("HiseEvent_isMonophonicAfterTouch_i", (void*)NativeHiseEventWrappers::isMonophonicAfterTouch);
	add("HiseEvent_isNoteOff_i", (void*)NativeHiseEventWrappers::isNoteOff);
	add("HiseEvent_isNoteOn_i", (void*)NativeHiseEventWrappers::isNoteOn);
	add("HiseEvent_isPolyAftertouch_i", (void*)NativeHiseEventWrappers::isPolyAftertouch);
	add("HiseEvent_isProgramChange_i", (void*)NativeHiseEventWrappers::isProgramChange);
	add("HiseEvent_setChannel_vi", (void*)NativeHiseEventWrappers::setChannel);
	add("HiseEvent_setCoarseDetune_vi", (void*)NativeHiseEventWrappers::setCoarseDetune);
	add("HiseEvent_setControllerNumber_vi", (void*)NativeHiseEventWrappers::setControllerNumber);
	add("HiseEvent_setControllerValue_vi", (void*)NativeHiseEventWrappers::setControllerValue);
	add("HiseEvent_setFineDetune_vi", (void*)NativeHiseEventWrappers::setFineDetune);
	add("HiseEvent_setGain_vi", (void*)NativeHiseEventWrappers::setGain);
	add("HiseEvent_setMonophonicAfterTouchPressure_vi", (void*)NativeHiseEventWrappers::setMonophonicAfterTouchPressure);
	add("HiseEvent_setNoteNumber_vi", (void*)NativeHiseEventWrappers::setNoteNumber);
	add("HiseEvent_setPolyAfterTouchNoteNumberAndPressureValue_vii",
		(void*)NativeHiseEventWrappers::setPolyAfterTouchNoteNumberAndPressureValue);
	add("HiseEvent_setStartOffset_vi", (void*)NativeHiseEventWrappers::setStartOffset);
	add("HiseEvent_setTimestamp_vi", (void*)NativeHiseEventWrappers::setTimestamp);
	add("HiseEvent_setTransposeAmount_vi", (void*)NativeHiseEventWrappers::setTransposeAmount);
	add("HiseEvent_setType_vi", (void*)NativeHiseEventWrappers::setType);
	add("HiseEvent_setVelocity_vi", (void*)NativeHiseEventWrappers::setVelocity);

#define REGISTER_RAMP(name, type, code)                                                                                \
	add(name "_advance_" code, (void*)snex::NativeRampWrappers<type>::advance);                                        \
	add(name "_get_" code, (void*)snex::NativeRampWrappers<type>::get);                                                \
	add(name "_isActive_i", (void*)snex::NativeRampWrappers<type>::isActive);                                          \
	add(name "_prepare_vdd", (void*)snex::NativeRampWrappers<type>::prepare);                                          \
	add(name "_reset_v", (void*)snex::NativeRampWrappers<type>::reset);                                                \
	add(name "_set_v" code, (void*)snex::NativeRampWrappers<type>::set);

	REGISTER_RAMP("sfloat", float, "f")
	REGISTER_RAMP("sdouble", double, "d")
#undef REGISTER_RAMP

	add("ExternalData_getMonoSample_ipp", (void*)snex::ExternalData::getXYZData<1>);
	add("ExternalData_getStereoSample_ipp", (void*)snex::ExternalData::getXYZData<2>);
	add("ExternalData_referBlockTo_vpi", (void*)snex::NativeExternalDataWrappers::referTo);
	add("ExternalData_referBlockTo_vp_dyn_float__i", (void*)snex::NativeExternalDataWrappers::referTo);
	add("ExternalData_setDisplayedValue_vd", (void*)snex::NativeExternalDataWrappers::setDisplayValueStatic);

	add("MonoSample_clear_v", (void*)snex::NativeSampleDataWrappers::clear<1>);
	add("MonoSample_fromHiseEvent_vp", (void*)snex::NativeSampleDataWrappers::fromHiseEventStatic<1>);
	add("StereoSample_clear_v", (void*)snex::NativeSampleDataWrappers::clear<2>);
	add("StereoSample_fromHiseEvent_vp", (void*)snex::NativeSampleDataWrappers::fromHiseEventStatic<2>);

	add("ProcessDataDyn_getNumChannels_i", (void*)snex::Types::NativeProcessDataWrappers::getDynamicNumChannels);

	add("ExternalFunction_init_vpi", (void*)snex::NativeExternalFunctionWrappers::init);
	add("ExternalFunction_ping_vd", (void*)snex::NativeExternalFunctionWrappers::ping<double>);
	add("ExternalFunction_ping_vf", (void*)snex::NativeExternalFunctionWrappers::ping<float>);
	add("ExternalFunction_ping_vi", (void*)snex::NativeExternalFunctionWrappers::ping<int>);
	add("ExternalFunction_ping_vp", (void*)snex::NativeExternalFunctionWrappers::pingVoid);

#define MATH_1(T, C, N) add("Math_" #N "_" C C, (void*)static_cast<T (*)(T)>(snex::hmath::N));
#define MATH_2(T, C, N) add("Math_" #N "_" C C C, (void*)static_cast<T (*)(T, T)>(snex::hmath::N));
#define MATH_3(T, C, N) add("Math_" #N "_" C C C C, (void*)static_cast<T (*)(T, T, T)>(snex::hmath::N));
#define MATH_PRED(T, C, N) add("Math_" #N "_i" C, (void*)static_cast<int (*)(T)>(snex::hmath::N));

	add("Math_peak_fp", (void*)snex::hmath::peakStatic);

	MATH_1(int, "i", abs)
	MATH_2(int, "i", min)
	MATH_2(int, "i", max)
	MATH_2(int, "i", fmod)
	MATH_2(int, "i", wrap)
	MATH_3(int, "i", range)

#define MATH_REAL(T, C)                                                                                                \
	MATH_1(T, C, sin)                                                                                                  \
	MATH_1(T, C, asin)                                                                                                 \
	MATH_1(T, C, cos) MATH_1(T, C, acos) MATH_1(T, C, sinh) MATH_1(T, C, cosh) MATH_1(T, C, tan) MATH_1(T, C, tanh)    \
	    MATH_1(T, C, atan) MATH_1(T, C, atanh) MATH_1(T, C, log) MATH_1(T, C, log10) MATH_1(T, C, exp)                 \
	        MATH_1(T, C, sqr) MATH_1(T, C, sqrt) MATH_1(T, C, ceil) MATH_1(T, C, floor) MATH_1(T, C, round)            \
	            MATH_1(T, C, sanitize) MATH_1(T, C, fastsin) MATH_1(T, C, fastsinh) MATH_1(T, C, fastcos)              \
	                MATH_1(T, C, fastcosh) MATH_1(T, C, fasttanh) MATH_1(T, C, fasttan) MATH_1(T, C, fastexp)          \
	                    MATH_1(T, C, db2gain) MATH_1(T, C, gain2db) MATH_1(T, C, sign) MATH_1(T, C, abs)               \
	                        MATH_1(T, C, sig2mod) MATH_1(T, C, mod2sig) MATH_PRED(T, C, isinf) MATH_PRED(T, C, isnan)  \
	                            MATH_2(T, C, pow) MATH_2(T, C, fmod) MATH_2(T, C, min) MATH_2(T, C, max)               \
	                                MATH_2(T, C, wrap) MATH_3(T, C, map) MATH_3(T, C, norm) MATH_3(T, C, range)        \
	                                    MATH_3(T, C, smoothstep)

	MATH_REAL(double, "d")
	MATH_REAL(float, "f")
	add("Math_randomDouble_d", (void*)snex::hmath::randomDouble);
	add("Math_random_f", (void*)snex::hmath::random);

	using ScalarFunc = void* (*)(void*, float);
	using VectorFunc = void* (*)(void*, void*);
#define MATH_SCALAR(N) add("Math_" #N "_ppf", (void*)(ScalarFunc)snex::hmath::N);
#define MATH_VECTOR(N) add("Math_" #N "_ppp", (void*)(VectorFunc)snex::hmath::N);
	MATH_SCALAR(vmuls)
	MATH_SCALAR(vadds)
	MATH_SCALAR(vmovs)
	MATH_VECTOR(vmul)
	MATH_VECTOR(vadd)
	MATH_VECTOR(vsub)
	MATH_VECTOR(vmov)
#undef MATH_VECTOR
#undef MATH_SCALAR

	// Math block references use pointer arguments and pointer returns in MIR.
#define MATH_BLOCK(N, SIG) add("Math_" #N "_" #SIG, (void*)snex::hmath::N);
	MATH_BLOCK(vcomplex2magphase, vpp)
	MATH_BLOCK(vmagphase2complex, vpp)
	MATH_BLOCK(vcmul, vpppp)
	MATH_BLOCK(vcmulconj, vpppp)
	MATH_BLOCK(vcnormalise, vpp)
	MATH_BLOCK(vcmagsq, pppp)
	MATH_BLOCK(vatan2, ppp)
	MATH_BLOCK(vhypot, ppp)
	MATH_BLOCK(vsincos, vppp)
	MATH_BLOCK(vwrapphase, pp)
	MATH_BLOCK(vdiv, ppp)
	MATH_BLOCK(vsqrt, pp)
	MATH_BLOCK(vaddmul, pppp)
	MATH_BLOCK(vaddmuls, pppf)
	MATH_BLOCK(vramp, ppff)
	MATH_BLOCK(vthresh, ppf)
	MATH_BLOCK(vmax, ppp)
	MATH_BLOCK(venergy, fp)
	MATH_BLOCK(vdot, fpp)
#undef MATH_BLOCK
#undef MATH_REAL
#undef MATH_PRED
#undef MATH_3
#undef MATH_2
#undef MATH_1
}

} // namespace scriptnode
