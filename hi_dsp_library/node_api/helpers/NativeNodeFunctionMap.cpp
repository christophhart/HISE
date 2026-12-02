#include <memory>

namespace scriptnode
{

template <typename T, int Channels>
NativeNodeInfo createNativeNodeInfo(const juce::String& factory, int voiceCount)
{
	using namespace juce;
	using namespace prototypes;

	NativeNodeInfo info;
	info.labelRoot = factory + "_" + T::getStaticId().toString();
	if (voiceCount != 0)
		info.labelRoot << "_" << voiceCount << "_";
	info.size = sizeof(T);
	info.alignment = alignof(T);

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
		info.parameters.push_back({ name, pointer });
		add("set" + name.removeCharacters("& ") + "_vd", pointer);
	}

	add(T::getStaticId().toString() + "_v", (void*)static_wrappers<T>::create);
	add("_dest" + T::getStaticId().toString() + "_v", (void*)static_wrappers<T>::destruct);
	return info;
}

template <typename T, int Channels>
const NativeNodeInfo& getCachedNativeNodeInfo(const juce::String& factory, int voiceCount)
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

using NativeNodeFactory = const NativeNodeInfo&(*)();
constexpr int StereoMono = NativeNodeFunctionMap::Mono | NativeNodeFunctionMap::Stereo;
constexpr int All = StereoMono | NativeNodeFunctionMap::Dynamic;

const std::map<juce::String, NativeNodeFactory>& getNativeNodeFactories()
{
	using namespace juce;
	using namespace snex::Types;
	using namespace scriptnode;

	static const std::map<String, NativeNodeFactory> factories = []
	{
		std::map<String, NativeNodeFactory> result;
#define REGISTER_NATIVE_POLY(factory, node, channels) \
		result.emplace(#factory "::" #node "<1>", []() -> const NativeNodeInfo& \
		{ return getCachedNativeNodeInfo<factory::node<1>, channels>(#factory, 1); }); \
		result.emplace(String(#factory "::" #node "<") + String(NUM_POLYPHONIC_VOICES) + ">", \
			[]() -> const NativeNodeInfo& \
			{ return getCachedNativeNodeInfo<factory::node<NUM_POLYPHONIC_VOICES>, channels>( \
				#factory, NUM_POLYPHONIC_VOICES); });

		// MONO denotes a node without a voice template, not an audio channel restriction.
#define REGISTER_NATIVE_MONO(factory, node, channels) \
		result.emplace(#factory "::" #node, []() -> const NativeNodeInfo& \
		{ return getCachedNativeNodeInfo<factory::node, channels>(#factory, 0); });

		REGISTER_NATIVE_POLY(core, gain, All)
		REGISTER_NATIVE_POLY(core, oscillator, NativeNodeFunctionMap::Mono)
		REGISTER_NATIVE_MONO(core, peak, StereoMono)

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

const NativeNodeInfo* NativeNodeFunctionMap::getNodeInfo(const juce::String& nodeId)
{
	const auto& factories = getNativeNodeFactories();
	auto it = factories.find(nodeId);
	return it != factories.end() ? &it->second() : nullptr;
}

juce::StringArray NativeNodeFunctionMap::getRegisteredNodeIds()
{
	juce::StringArray ids;
	for (const auto& factory : getNativeNodeFactories())
		ids.add(factory.first);
	return ids;
}

bool NativeNodeFunctionMap::registerNode(const juce::String& nodeId)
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
	for (const auto& factory : getNativeNodeFactories())
		registerNode(factory.first);
}

} // namespace scriptnode
