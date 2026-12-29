namespace scriptnode::metadata
{
Result Catalogue::addFx()
{
	constexpr int voices = NUM_POLYPHONIC_VOICES;
	using Haas = wrap::fix<2, fx::haas<1>>;
	using PolyHaas = wrap::fix<2, fx::haas<voices>>;
	for (auto n : { Factory{"fx"}.registeredNode<Haas, PolyHaas>(),
	                Factory{"fx"}.registeredNode<fx::phase_delay<1>, fx::phase_delay<voices>>(),
	                Factory{"fx"}.registeredNode<fx::bitcrush<1>, fx::bitcrush<voices>>(),
	                Factory{"fx"}.registeredNode<fx::sampleandhold<1>, fx::sampleandhold<voices>>() })
	{
		n.processesEvents = Node::Support::No;
		n.callbacks.push_back({ Callback::HandleHiseEvent, Callback::Implementation::Empty });
		const auto channels = n.fixedChannels == 2 ? Node::Stereo : Node::Stereo | Node::Mono;
		NodeBuilder builder(std::move(n));
		builder.native("fx", channels)
			.callbacks({ Callback::Prepare, Callback::Reset, Callback::Process, Callback::ProcessFrame });
		if (auto r = add(builder.build()); r.failed()) return r;
	}

	auto reverb = NodeBuilder(Factory{ "fx" }.registeredNode<fx::reverb, wrap::illegal_poly<fx::reverb>>())
		.native("fx", Node::Mono | Node::Stereo)
		.callbacks({ Callback::Prepare, Callback::Reset, Callback::Process, Callback::ProcessFrame })
		.build();
	reverb.callbacks.push_back({ Callback::HandleHiseEvent, Callback::Implementation::Empty });
	reverb.processesEvents = Node::Support::No;
	if (auto r = docs::describeFx(reverb); r.failed()) return r;
	return add(std::move(reverb));
}
}
