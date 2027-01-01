namespace scriptnode::metadata
{
Result Catalogue::addSources()
{
	constexpr int voices = NUM_POLYPHONIC_VOICES;
	using S = Node::Support;
	using V = Node::VoicePolicy;
	using Index = runtime_target::indexers::fix_hash<1>;
	using Global = core::global_mod<1, Index, modulation::config::dynamic>;
	using GlobalPoly = core::global_mod<voices, Index, modulation::config::dynamic>;
	for (auto n : { Factory{"core"}.registeredNode<Global, GlobalPoly>(),
	                Factory{"core"}.registeredNode<core::extra_mod<1>, core::extra_mod<voices>>(),
	                Factory{"core"}.registeredNode<core::pitch_mod<1>, core::pitch_mod<voices>>(),
	                Factory{"core"}.registeredNode<core::matrix_mod<1>, core::matrix_mod<voices>>(),
	                Factory{"core"}.registeredNode<core::ramp<1, true>, core::ramp<voices, true>>(),
	                Factory{"core"}.registeredNode<core::clock_ramp<1, true>, core::clock_ramp<voices, true>>(),
	                Factory{"core"}.registeredNode<core::table>() })
	{
		n.modulationOutput = n.needsModulationWrapper = true;
		n.callbacks.push_back({ Callback::Reset, Callback::Implementation::Active });
		n.callbacks.push_back({ Callback::HandleModulation, Callback::Implementation::Active });
		if (n.native.fixedTarget != Node::Native::Target::Undefined || n.factoryPath == "core.clock_ramp")
		{
			n.processesEvents = S::Yes;
			n.callbacks.push_back({ Callback::HandleHiseEvent, Callback::Implementation::Active });
		}
		else
			NodeBuilder::emptyEventHandler(n); // ramp and table
		if (n.factoryPath == "core.table") n.externalSlots["Tables"] = 1;
		else n.externalSlots["DisplayBuffers"] = 1;
		if (n.native.ringBuffer || n.factoryPath == "core.table" || n.factoryPath == "core.matrix_mod")
			n.normalizedOutput = S::Yes;
		if (n.factoryPath == "core.global_mod" || n.factoryPath == "core.extra_mod"
		    || n.factoryPath == "core.pitch_mod" || n.factoryPath == "core.ramp")
			n = NodeBuilder(std::move(n)).native("core", Node::Mono | Node::Stereo).build();
		if (auto r = add(std::move(n)); r.failed()) return r;
	}
	using Reader = routing::event_data_reader<voices>;
	using Writer = routing::event_data_writer<voices>;
	for (auto n : { Factory{"core"}.registeredNode<core::fm>(),
	                Factory{"core"}.registeredNode<core::granulator>(),
	                Factory{"core"}.registeredNode<core::recorder>(),
	                Factory{"routing"}.registeredNode<routing::public_mod>(),
	                Factory{"routing"}.registeredNode<routing::event_data_reader<1>, Reader>(),
	                Factory{"routing"}.registeredNode<routing::event_data_writer<1>, Writer>(),
	                Factory{"routing"}.registeredNode<routing::selector<1>, routing::selector<voices>>() })
	{
		if (n.factoryPath == "core.granulator" || n.factoryPath == "core.recorder")
		{
			n.externalSlots["AudioFiles"] = 1;
			n.callbacks.push_back({ Callback::Reset, Callback::Implementation::Active });
		}
		if (n.factoryPath == "core.fm")
		{
			n.callbacks.push_back({ Callback::Reset, Callback::Implementation::Active });
			n = NodeBuilder(std::move(n)).native("core", Node::Mono).build();
		}
		if (n.factoryPath == "core.granulator") n = NodeBuilder(std::move(n)).native("core", Node::Stereo).build();
		if (n.factoryPath == "routing.selector")
			n = NodeBuilder(std::move(n)).native("routing", Node::Mono | Node::Stereo).build();
		if (n.factoryPath.startsWith("routing.event_data_") || n.factoryPath == "core.fm"
		    || n.factoryPath == "core.granulator")
		{
			n.processesEvents = S::Yes;
			n.callbacks.push_back({ Callback::HandleHiseEvent, Callback::Implementation::Active });
		}
		else
			NodeBuilder::emptyEventHandler(n); // recorder, public_mod and selector
		if (n.factoryPath == "routing.event_data_reader")
		{
			n.modulationOutput = n.needsModulationWrapper = true;
			n.normalizedOutput = S::Yes;
		}
		if (auto r = add(std::move(n)); r.failed()) return r;
	}
	// analyse_base has no createParameters and owns an AsyncUpdater. Do not construct it here.
	for (auto n : { Factory::declaration("analyse.fft"), Factory::declaration("analyse.oscilloscope"),
	                Factory::declaration("analyse.goniometer") })
	{
		n.voicePolicy = V::MonoFallback;
		n.externalSlots["DisplayBuffers"] = 1;
		n.processesEvents = n.factoryPath == "analyse.oscilloscope" ? S::Yes : S::No;
		using I = Callback::Implementation;
		n.callbacks.push_back({ Callback::HandleHiseEvent, n.processesEvents == S::Yes ? I::Active : I::Empty });
		n.callbacks.push_back({ Callback::Reset, I::Active });
		n.callbacks.push_back({ Callback::Process, I::Active });
		n.callbacks.push_back({ Callback::ProcessFrame, I::Empty });
		if (auto r = add(std::move(n)); r.failed()) return r;
	}
	using Probe = analyse::cable_probe;
	auto probe = Factory{"analyse"}.registeredNode<Probe, Probe>();
	probe.parameters.front().unscaled = true;
	probe.processesAudio = probe.processesEvents = S::No;
	probe.controlNode = S::No;
	probe.callbacks.push_back({ Callback::Process, Callback::Implementation::Empty });
	probe.callbacks.push_back({ Callback::ProcessFrame, Callback::Implementation::Empty });
	probe.callbacks.push_back({ Callback::HandleHiseEvent, Callback::Implementation::Empty });
	probe.callbacks.push_back({ Callback::HandleModulation, Callback::Implementation::Empty });
	probe = NodeBuilder(std::move(probe)).native("analyse", Node::Mono | Node::Stereo).build();
	if (auto r = add(std::move(probe)); r.failed()) return r;

	auto specs = Factory::declaration("analyse.specs");
	specs.voicePolicy = V::Shared;
	NodeBuilder::emptyEventHandler(specs);
	return add(std::move(specs));
}
}
