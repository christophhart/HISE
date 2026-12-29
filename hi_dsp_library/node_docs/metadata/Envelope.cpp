namespace scriptnode::metadata
{
Result Catalogue::addEnvelope()
{
	using Outputs = parameter::list<parameter::empty, parameter::empty>;
	using Envelope = envelope::ahdsr<1, Outputs>;
	using Support = Node::Support;
	constexpr int voices = NUM_POLYPHONIC_VOICES;
	using PolyAR = envelope::simple_ar<voices, Outputs>;
	using PolyFlex = envelope::flex_ahdsr<voices, Outputs>;
	for (auto n : { Factory{"envelope"}.registeredNode<envelope::simple_ar<1, Outputs>, PolyAR>(),
	                Factory{"envelope"}.registeredNode<envelope::flex_ahdsr<1, Outputs>, PolyFlex>() })
	{
		n.controlNode = n.polyphonic = n.processesAudio = n.processesEvents = Support::Yes;
		n.outsideSignalPath = Support::No;
		n.modulationOutput = true;
		n.callbacks.push_back({ Callback::HandleHiseEvent, Callback::Implementation::Active });
		n.callbacks.push_back({ Callback::Reset, Callback::Implementation::Active });
		n.callbacks.push_back({ Callback::Process, Callback::Implementation::Active });
		n.callbacks.push_back({ Callback::ProcessFrame });
		n.outputNames = Envelope::modulationOutputNames();
		n.externalSlots["DisplayBuffers"] = 1;
		if (auto r = add(std::move(n)); r.failed()) return r;
	}
	using PolyGate = envelope::global_mod_gate<voices>;
	using PolyExtra = envelope::extra_mod_gate<voices>;
	using PolyKiller = envelope::silent_killer<voices>;
	for (auto n : { Factory{"envelope"}.registeredNode<envelope::global_mod_gate<1>, PolyGate>(),
	                Factory{"envelope"}.registeredNode<envelope::extra_mod_gate<1>, PolyExtra>(),
	                Factory{"envelope"}.registeredNode<envelope::silent_killer<1>, PolyKiller>() })
	{
		n.processesEvents = Support::Yes;
		n.callbacks.push_back({ Callback::HandleHiseEvent, Callback::Implementation::Active });
		if (n.factoryPath == "envelope.silent_killer")
		{
			n.callbacks.push_back({ Callback::Process, Callback::Implementation::Active });
			n.callbacks.push_back({ Callback::ProcessFrame, Callback::Implementation::Empty });
		}
		else
		{
			n.modulationOutput = n.needsModulationWrapper = true;
			n.callbacks.push_back({ Callback::HandleModulation, Callback::Implementation::Active });
		}
		if (auto r = add(std::move(n)); r.failed()) return r;
	}
	auto node = NodeBuilder(Factory{ "envelope" }.node<Envelope>())
		.callbacks({ Callback::Prepare, Callback::Reset, Callback::Process, Callback::ProcessFrame,
		             Callback::HandleHiseEvent })
		.build();
	static_assert(std::is_base_of_v<control::pimpl::parameter_node_base<Outputs>, Envelope>);
	node.voicePolicy = Node::VoicePolicy::Separate;
	node.externalSlots["DisplayBuffers"] = 1;
	node.controlNode = Support::Yes;
	node.polyphonic = Support::Yes;
	node.outsideSignalPath = Support::No;
	node.processesAudio = Support::Yes;
	node.processesEvents = Envelope::isProcessingHiseEvent() ? Support::Yes : Support::No;
	node.modulationOutput = true;
	node.normalizedOutput = Support::Yes;
	node.outputNames = Envelope::modulationOutputNames();
	if (auto r = docs::describeEnvelope(node); r.failed()) return r;
	return add(std::move(node));
}
}
