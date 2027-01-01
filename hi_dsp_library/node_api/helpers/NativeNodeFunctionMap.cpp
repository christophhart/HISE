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

struct NativeNodeFunctionMap::Helpers
{
	template <typename T, int Channels>
	static NativeNodeInfo createNativeNodeInfo(const String& factory, int voiceCount)
	{
		using namespace prototypes;

		NativeNodeInfo info;
		info.labelRoot = factory + "_" + T::getStaticId().toString();
		if (voiceCount != 0)
			info.labelRoot << "_" << voiceCount << "_";
		info.size = sizeof(T);
		info.alignment = alignof(T);
		// Reuse the registered wrappers for every specialization, without creating a second object factory.
		info.construct = [](void* storage)
		{
			static_wrappers<T>::create(storage);
		};
		info.destruct = static_wrappers<T>::destruct;

		const auto add = [&info](const String& name, void* pointer)
		{
			const auto label = info.labelRoot + "_" + name;
			auto result = info.functions.emplace(label, pointer);

			jassert(result.second || result.first->second == pointer);
		};

		add("prepare_vp_PrepareSpecs", (void*)static_wrappers<T>::prepare);
		add("handleHiseEvent_vp_HiseEvent", (void*)static_wrappers<T>::handleHiseEvent);
		add("reset_v", (void*)static_wrappers<T>::reset);

		if constexpr (prototypes::check::setExternalData<T>::value)
			add("setExternalData_vp_ExternalData_i", (void*)static_wrappers<T>::setExternalData);

		if constexpr (prototypes::check::connectToRuntimeTarget<T>::value)
		{
			add("connectToRuntimeTarget_vip_runtime_target_connection", (void*)+[](void* p, int add, void* c)
			{
				static_cast<T*>(p)->connectToRuntimeTarget(add != 0, *static_cast<const runtime_target::connection*>(c));
			});
		}

		if constexpr (prototypes::check::handleModulation<T>::value)
			add("handleModulation_id", (void*)static_wrappers<T>::handleModulation);

		if constexpr (Channels & NativeNodeFunctionMap::Mono)
		{
			add("process_vp_ProcessData_1_", (void*)static_wrappers<T>::template process_ref<ProcessData<1>>);
			add("processFrame_vp_span_float_1_", (void*)static_wrappers<T>::template processFrame_ref<span<float, 1>>);
		}

		if constexpr (Channels & NativeNodeFunctionMap::Stereo)
		{
			add("process_vp_ProcessData_2_", (void*)static_wrappers<T>::template process_ref<ProcessData<2>>);
			add("processFrame_vp_span_float_2_", (void*)static_wrappers<T>::template processFrame_ref<span<float, 2>>);
		}

		if constexpr (Channels & NativeNodeFunctionMap::Dynamic)
		{
			add("process_vp_ProcessDataDyn", (void*)static_wrappers<T>::template process_ref<ProcessDataDyn>);
			add("processFrame_vp_dyn_float_", (void*)static_wrappers<T>::template processFrame_ref<dyn<float>>);
		}

		// Do not retain ParameterDataList entries: they may reference the temporary node.
		auto node = std::make_unique<T>();
		ParameterDataList parameters;

		node->createParameters(parameters);

		for (auto& parameter : parameters)
		{
			auto name = Types::Helpers::getValidCppVariableName(parameter.info.getId());
			auto pointer = (void*)parameter.callback.getFunction();

			info.parameters.push_back({ name, pointer, parameter.info.index });
			add("set" + name.removeCharacters("& ") + "_vd", pointer);
		}

		if constexpr (std::is_same_v<T, analyse::cable_probe>)
		{
			info.harnessParameters = {
				{ "Tolerance", (void*)T::template setParameterStatic<1>, 1 },
				{ "TestIndex", (void*)T::template setParameterStatic<2>, 2 },
				{ "Expected", (void*)T::template setParameterStatic<3>, 3 }
			};
			for (const auto& p : info.harnessParameters)
				add("set" + p.name + "_vd", p.function);
		}

		// Match the registered void(void*) signature rather than calling T*(void*) as void.
		add(T::getStaticId().toString() + "_v", (void*)info.construct);
		add("_dest" + T::getStaticId().toString() + "_v", (void*)static_wrappers<T>::destruct);
		return info;
	}

	template <typename T, int Channels>
	static const NativeNodeInfo& getCachedNativeNodeInfo(const String& factory, int voiceCount)
	{
		if (voiceCount == 0)
		{
			static const NativeNodeInfo mono = createNativeNodeInfo<T, Channels>(factory, 0);
			return mono;
		}

		if (voiceCount == 1)
		{
			static const NativeNodeInfo oneVoice = createNativeNodeInfo<T, Channels>(factory, 1);
			return oneVoice;
		}

		static const NativeNodeInfo poly = createNativeNodeInfo<T, Channels>(factory, NUM_POLYPHONIC_VOICES);
		return poly;
	}

	using NativeNodeFactory = const NativeNodeInfo& (*)();

	static const std::map<String, NativeNodeFactory>& getNativeNodeFactories()
	{
		using namespace snex::Types;
		using namespace scriptnode;

		static const std::map<String, NativeNodeFactory> factories = []
		{
			std::map<String, NativeNodeFactory> result;
#define REGISTER_NATIVE_POLY(factory, node, channels)                                                                  \
	result.emplace(#factory "::" #node "<1>",                                                                          \
	               []() -> const NativeNodeInfo&                                                                       \
	               {                                                                                                   \
		               return getCachedNativeNodeInfo<factory::node<1>, channels>(#factory, 1);                        \
	               });                                                                                                 \
	result.emplace(String(#factory "::" #node "<") + String(NUM_POLYPHONIC_VOICES) + ">",                              \
	               []() -> const NativeNodeInfo&                                                                       \
	               {                                                                                                   \
		               return getCachedNativeNodeInfo<factory::node<NUM_POLYPHONIC_VOICES>, channels>(                 \
		                   #factory, NUM_POLYPHONIC_VOICES);                                                           \
	               });

			// MONO denotes a node without a voice template, not an audio channel restriction.
#define REGISTER_NATIVE_MONO(factory, node, channels)                                                                  \
	result.emplace(#factory "::" #node,                                                                                \
	               []() -> const NativeNodeInfo&                                                                       \
	               {                                                                                                   \
		               return getCachedNativeNodeInfo<factory::node, channels>(#factory, 0);                           \
	               });

			result.emplace("core::global_mod<1>", []() -> const NativeNodeInfo&
			{
				return getCachedNativeNodeInfo<GlobalMod<1>, StereoMono>("core", 1);
			});
			result.emplace("core::global_mod<" + String(NUM_POLYPHONIC_VOICES) + ">", []() -> const NativeNodeInfo&
			{
				return getCachedNativeNodeInfo<GlobalMod<NUM_POLYPHONIC_VOICES>, StereoMono>("core", NUM_POLYPHONIC_VOICES);
			});
			REGISTER_NATIVE_POLY(core, extra_mod, StereoMono)
			REGISTER_NATIVE_POLY(core, pitch_mod, StereoMono)
			REGISTER_NATIVE_POLY(core, gain, All)
			REGISTER_NATIVE_POLY(core, oscillator, NativeNodeFunctionMap::Mono)
			REGISTER_NATIVE_POLY(core, phasor, NativeNodeFunctionMap::Mono)
			REGISTER_NATIVE_POLY(core, phasor_fm, NativeNodeFunctionMap::Mono)
			REGISTER_NATIVE_POLY(core, smoother, NativeNodeFunctionMap::Mono)
			REGISTER_NATIVE_MONO(core, fix_delay, StereoMono)
			REGISTER_NATIVE_MONO(core, fm, NativeNodeFunctionMap::Mono)
			REGISTER_NATIVE_POLY(core, ramp, StereoMono)
			REGISTER_NATIVE_POLY(core, file_player, NativeNodeFunctionMap::Stereo)
			REGISTER_NATIVE_MONO(core, granulator, NativeNodeFunctionMap::Stereo)
			REGISTER_NATIVE_MONO(core, mono2stereo, NativeNodeFunctionMap::Stereo)
			REGISTER_NATIVE_MONO(core, peak, StereoMono)
			REGISTER_NATIVE_MONO(core, peak_unscaled, StereoMono)
			REGISTER_NATIVE_MONO(analyse, cable_probe, StereoMono)

			REGISTER_NATIVE_POLY(math, mul, StereoMono)
			REGISTER_NATIVE_POLY(math, add, StereoMono)
			REGISTER_NATIVE_POLY(math, fill1, StereoMono)
			REGISTER_NATIVE_POLY(math, sin, StereoMono)
			REGISTER_NATIVE_POLY(math, pi, StereoMono)
			REGISTER_NATIVE_POLY(math, rect, StereoMono)
			REGISTER_NATIVE_POLY(math, sig2mod, StereoMono)
			REGISTER_NATIVE_POLY(math, mod2sig, StereoMono)
			REGISTER_NATIVE_POLY(math, mod_inv, StereoMono)
			REGISTER_NATIVE_POLY(math, inv, StereoMono)
			REGISTER_NATIVE_POLY(math, abs, StereoMono)
			REGISTER_NATIVE_POLY(math, clear, StereoMono)
			REGISTER_NATIVE_POLY(math, sub, StereoMono)
			REGISTER_NATIVE_POLY(math, div, StereoMono)
			REGISTER_NATIVE_POLY(math, tanh, StereoMono)
			REGISTER_NATIVE_POLY(math, fmod, StereoMono)
			REGISTER_NATIVE_POLY(math, clip, StereoMono)
			REGISTER_NATIVE_POLY(math, square, StereoMono)
			REGISTER_NATIVE_POLY(math, intensity, StereoMono)
			REGISTER_NATIVE_POLY(math, sqrt, StereoMono)
			REGISTER_NATIVE_POLY(math, pow, StereoMono)
			REGISTER_NATIVE_MONO(math, map, StereoMono)
			REGISTER_NATIVE_MONO(math, table, StereoMono)
			REGISTER_NATIVE_MONO(math, pack, StereoMono)

			REGISTER_NATIVE_POLY(routing, selector, StereoMono)
			REGISTER_NATIVE_MONO(routing, ms_encode, NativeNodeFunctionMap::Stereo)
			REGISTER_NATIVE_MONO(routing, ms_decode, NativeNodeFunctionMap::Stereo)

			REGISTER_NATIVE_POLY(filters, allpass, StereoMono)
			REGISTER_NATIVE_POLY(filters, biquad, StereoMono)
			REGISTER_NATIVE_POLY(filters, ladder, StereoMono)
			REGISTER_NATIVE_POLY(filters, linkwitzriley, StereoMono)
			REGISTER_NATIVE_POLY(filters, moog, StereoMono)
			REGISTER_NATIVE_POLY(filters, one_pole, StereoMono)
			REGISTER_NATIVE_POLY(filters, ring_mod, StereoMono)
			REGISTER_NATIVE_POLY(filters, svf, StereoMono)
			REGISTER_NATIVE_POLY(filters, svf_eq, StereoMono)

			REGISTER_NATIVE_MONO(dynamics, comp, StereoMono)
			REGISTER_NATIVE_POLY(dynamics, envelope_follower, StereoMono)
			REGISTER_NATIVE_MONO(dynamics, gate, StereoMono)
			REGISTER_NATIVE_MONO(dynamics, limiter, StereoMono)
			REGISTER_NATIVE_MONO(dynamics, updown_comp, StereoMono)

			REGISTER_NATIVE_MONO(jdsp, jchorus, StereoMono)
			REGISTER_NATIVE_MONO(jdsp, jcompressor, StereoMono)
			REGISTER_NATIVE_MONO(jdsp, jlinkwitzriley, StereoMono)
			REGISTER_NATIVE_POLY(jdsp, jdelay, StereoMono)
			REGISTER_NATIVE_POLY(jdsp, jdelay_cubic, StereoMono)
			REGISTER_NATIVE_POLY(jdsp, jdelay_thiran, StereoMono)
			REGISTER_NATIVE_POLY(jdsp, jpanner, NativeNodeFunctionMap::Stereo)

			REGISTER_NATIVE_POLY(fx, haas, NativeNodeFunctionMap::Stereo)
			REGISTER_NATIVE_MONO(fx, reverb, StereoMono)
			REGISTER_NATIVE_POLY(fx, phase_delay, StereoMono)
			REGISTER_NATIVE_POLY(fx, bitcrush, StereoMono)
			REGISTER_NATIVE_POLY(fx, sampleandhold, StereoMono)
#undef REGISTER_NATIVE_MONO
#undef REGISTER_NATIVE_POLY
			return result;
		}();

		return factories;
	}

	static constexpr int StereoMono = NativeNodeFunctionMap::Mono | NativeNodeFunctionMap::Stereo;
	static constexpr int All = StereoMono | NativeNodeFunctionMap::Dynamic;
};

const NativeNodeInfo* NativeNodeFunctionMap::getNodeInfo(const String& nodeId)
{
	const auto& factories = Helpers::getNativeNodeFactories();
	auto it = factories.find(nodeId);
	return it != factories.end() ? &it->second() : nullptr;
}

void* NativeNodeFunctionMap::findRegisteredFunction(const String& label, String* factoryId)
{
	for (const auto& factory : Helpers::getNativeNodeFactories())
	{
		auto prefix = factory.first.replace("::", "_").replace("<", "_").replace(">", "_");
		if (!label.startsWith(prefix + "_"))
			continue;
		const auto& info = factory.second();
		auto function = info.functions.find(label);
		if (function == info.functions.end())
			continue;
		if (factoryId != nullptr)
			*factoryId = factory.first;
		return function->second;
	}

	return nullptr;
}

StringArray NativeNodeFunctionMap::getRegisteredNodeIds()
{
	StringArray ids;
	for (const auto& factory : Helpers::getNativeNodeFactories())
		ids.add(factory.first);
	return ids;
}

bool NativeNodeFunctionMap::registerNode(const String& nodeId)
{
	if (const auto* info = getNodeInfo(nodeId))
	{
		const std::lock_guard<std::mutex> lock(registrationMutex);

		for (const auto& entry : info->functions)
		{
			auto result = entries.emplace(entry);

			jassert(result.second || result.first->second == entry.second);
		}

		return true;
	}

	return false;
}

void NativeNodeFunctionMap::registerStandardNodes()
{
	for (const auto& factory : Helpers::getNativeNodeFactories())
		registerNode(factory.first);
}

} // namespace scriptnode
