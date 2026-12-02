#include <memory>

namespace scriptnode
{

template <typename T, int Channels>
void NativeNodeFunctionMap::registerNode(const juce::String& factory, int voiceCount)
{
	using namespace juce;
	using namespace prototypes;

	String root = factory + "_" + T::getStaticId().toString();
	if (voiceCount != 0)
		root << "_" << voiceCount << "_";

	const auto add = [this, &root](const String& name, void* pointer)
	{
		const auto label = root + "_" + name;
		auto result = entries.emplace(label, pointer);
		jassert(result.second || result.first->second == pointer);
	};

	add("prepare_vp_PrepareSpecs", (void*)static_wrappers<T>::prepare);
	add("handleHiseEvent_vp_HiseEvent", (void*)static_wrappers<T>::handleHiseEvent);
	add("reset_v", (void*)static_wrappers<T>::reset);

	if constexpr (prototypes::check::setExternalData<T>::value)
		add("setExternalData_vp_ExternalData_i", (void*)static_wrappers<T>::setExternalData);

	if constexpr (prototypes::check::handleModulation<T>::value)
		add("handleModulation_id", (void*)static_wrappers<T>::handleModulation);

	if constexpr (Channels & Mono)
	{
		add("process_vp_ProcessData_1_", (void*)static_wrappers<T>::template process_ref<ProcessData<1>>);
		add("processFrame_vp_span_float_1_", (void*)static_wrappers<T>::template processFrame_ref<span<float, 1>>);
	}

	if constexpr (Channels & Stereo)
	{
		add("process_vp_ProcessData_2_", (void*)static_wrappers<T>::template process_ref<ProcessData<2>>);
		add("processFrame_vp_span_float_2_", (void*)static_wrappers<T>::template processFrame_ref<span<float, 2>>);
	}

	if constexpr (Channels & Dynamic)
	{
		add("process_vp_ProcessDataDyn", (void*)static_wrappers<T>::template process_ref<ProcessDataDyn>);
		add("processFrame_vp_dyn_float_", (void*)static_wrappers<T>::template processFrame_ref<dyn<float>>);
	}

	// ParameterDataList contains references into the temporary T. Retain only IDs and static pointers.
	auto node = std::make_unique<T>();
	ParameterDataList parameters;
	node->createParameters(parameters);

	for (auto& parameter : parameters)
	{
		auto name = Types::Helpers::getValidCppVariableName(parameter.info.getId());
		name = name.removeCharacters("& "); // Match MIR identifier sanitization after the compiler builds the setter ID.
		add("set" + name + "_vd", (void*)parameter.callback.getFunction());
	}

	add(T::getStaticId().toString() + "_v", (void*)static_wrappers<T>::create);
	add("_dest" + T::getStaticId().toString() + "_v", (void*)static_wrappers<T>::destruct);
}

#if HI_EXPORT_DSP_LIBRARY
inline
#endif
void NativeNodeFunctionMap::registerStandardNodes()
{
	constexpr int StereoMono = Mono | Stereo;
	constexpr int All = Mono | Stereo | Dynamic;

#define REGISTER_NATIVE_POLY(factory, node, channels) \
	registerNode<factory::node<1>, channels>(#factory, 1); \
	registerNode<factory::node<NUM_POLYPHONIC_VOICES>, channels>(#factory, NUM_POLYPHONIC_VOICES);

	// MONO means no voice template, not a restriction to one audio channel.
#define REGISTER_NATIVE_MONO(factory, node, channels) registerNode<factory::node, channels>(#factory);

	REGISTER_NATIVE_POLY(core, gain, All)
	REGISTER_NATIVE_POLY(core, oscillator, Mono)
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

	REGISTER_NATIVE_POLY(fx, haas, Stereo)
	REGISTER_NATIVE_MONO(fx, reverb, StereoMono)
	REGISTER_NATIVE_POLY(fx, phase_delay, StereoMono)
	REGISTER_NATIVE_POLY(fx, bitcrush, StereoMono)
	REGISTER_NATIVE_POLY(fx, sampleandhold, StereoMono)
#undef REGISTER_NATIVE_MONO
#undef REGISTER_NATIVE_POLY
}

} // namespace scriptnode
