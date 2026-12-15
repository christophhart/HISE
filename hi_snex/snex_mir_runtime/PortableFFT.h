#pragma once

namespace snex { namespace mir_runtime
{
/** FFT imports are optional library functions, not unconditional Math or node imports.
    Only resolve them for an artifact with a compatible native engine layout. */
struct PortableFFT
{
	using Mode = jit::fft_binding::Mode;
	using Engine = scriptnode::NativeNodeInfo;
	struct Placement
	{
		String root;
		size_t offset;
		const Engine* engine;
	};

	/** Recover inline engine locations from the existing typed layouts. Never transport hook pointers. */
	std::vector<Placement> collect(const mir::LoweringInput& input, const StringArray& labels) const;

	static const PortableFFT& get()
	{
		static const PortableFFT registry;
		return registry;
	}

	std::map<String, void*> imports;
	std::map<String, Engine> engines;
	std::map<String, size_t> sessions;

private:
	PortableFFT()
	{
		addSession<jit::fft_binding::State>("FFTSession");
		addSession<jit::fft_binding::PlayerState>("FFTPlayerSession");
		addState<Mode::Inplace>("FFTState");
		addState<Mode::Analysis>("FFTAnalyserState");
		addState<Mode::Synthesis>("FFTSynthesiserState");
		addState<Mode::ExternalData>("FFTPlayerState");
	}

	template <class State> void addSession(const String& name)
	{
		using H = jit::fft_binding::NativeSession<State>;
		sessions.emplace(name, sizeof(typename H::Session));
		imports.emplace(name + "_" + name + "_v", (void*)H::construct);
		imports.emplace(name + "__dest" + name + "_v", (void*)H::destruct);
		imports.emplace(name + "_next_ip_ProcessDataDyn", (void*)H::next);
		imports.emplace(name + "_reset_i", (void*)H::reset);
		imports.emplace(name + "_spectrum_p", (void*)H::spectrum);
		if constexpr (State::isPlayer)
		{
			imports.emplace(name + "_handleEvent_ip_HiseEvent", (void*)H::handleEvent);
			imports.emplace(name + "_beginPlayback_i", (void*)H::beginPlayback);
		}
	}

	template <Mode M> void addState(const String& name)
	{
		using H = jit::fft_binding::NativeState<M>;
		using State = typename H::Engine;
		auto& engine = engines[name];
		engine.size = sizeof(State);
		engine.alignment = alignof(State);
		engine.construct = H::construct;
		engine.destruct = H::destruct;
		if constexpr (M == Mode::ExternalData) engine.labelRoot = "wrap::fft_player<";
		if constexpr (M == Mode::Inplace) engine.labelRoot = "wrap::fft<";
		if constexpr (M == Mode::Analysis) engine.labelRoot = "wrap::fft_analyser<";
		if constexpr (M == Mode::Synthesis) engine.labelRoot = "wrap::fft_synthesiser<";
		imports.emplace(name + "_" + name + "_v", (void*)H::construct);
		imports.emplace(name + "__dest" + name + "_v", (void*)H::destruct);
		imports.emplace(name + "_setFFTSize_vd", (void*)H::setFFTSize);
		imports.emplace(name + "_setWindowType_vd", (void*)H::setWindowType);
		imports.emplace(name + "_setOverlap_vd", (void*)H::setOverlap);
		imports.emplace(name + "_setDataFormat_vd", (void*)H::setDataFormat);
		imports.emplace(name + "_getFFTSize_i", (void*)H::getFFTSize);
		imports.emplace(name + "_getHopSize_i", (void*)H::getHopSize);
		imports.emplace(name + "_getLatency_i", (void*)H::getLatency);
		imports.emplace(name + "_changed_i", (void*)H::changed);
		imports.emplace(name + "_prepare_vp_PrepareSpecs", (void*)State::prepare);
		imports.emplace(name + "_specs_p", (void*)H::specs);
		imports.emplace(name + "_frame_p", (void*)State::frame);
		const auto session = State::isPlayer ? "FFTPlayerSession" : "FFTSession";
		imports.emplace(name + "_start_vp_" + session + "_i", (void*)H::start);
		if constexpr (M == Mode::Synthesis || State::isPlayer)
			imports.emplace(name + "_setOutputHopSize_vd", (void*)H::setOutputHopSize);
		if constexpr (State::isPlayer)
		{
			imports.emplace(name + "_setPosition_vd", (void*)H::setPosition);
			imports.emplace(name + "_setInputHopSize_vd", (void*)H::setInputHopSize);
			imports.emplace(name + "_setLoopEnabled_vd", (void*)H::setLoopEnabled);
			imports.emplace(name + "_setPositionMode_vd", (void*)H::setPositionMode);
			imports.emplace(name + "_getPosition_d", (void*)H::getPosition);
			imports.emplace(name + "_getCurrentSample_p", (void*)H::getCurrentSample);
			imports.emplace(name + "_setExternalData_ip_ExternalData_i", (void*)H::setExternalData);
		}
	}
};
}} // namespace snex::mir_runtime
