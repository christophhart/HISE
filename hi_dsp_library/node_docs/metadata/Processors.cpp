namespace scriptnode::metadata
{
Result Catalogue::addProcessors()
{
	constexpr int voices = NUM_POLYPHONIC_VOICES;
	using S = Node::Support;
	using I = Callback::Implementation;
	using PolyFollower = dynamics::envelope_follower<voices>;
	for (auto n : { Factory{"filters"}.registeredNode<filters::allpass<1>, filters::allpass<voices>>(),
	                Factory{"filters"}.registeredNode<filters::biquad<1>, filters::biquad<voices>>(),
	                Factory{"filters"}.registeredNode<filters::ladder<1>, filters::ladder<voices>>(),
	                Factory{"filters"}.registeredNode<filters::linkwitzriley<1>, filters::linkwitzriley<voices>>(),
	                Factory{"filters"}.registeredNode<filters::moog<1>, filters::moog<voices>>(),
	                Factory{"filters"}.registeredNode<filters::one_pole<1>, filters::one_pole<voices>>(),
	                Factory{"filters"}.registeredNode<filters::ring_mod<1>, filters::ring_mod<voices>>(),
	                Factory{"filters"}.registeredNode<filters::svf<1>, filters::svf<voices>>(),
	                Factory{"filters"}.registeredNode<filters::svf_eq<1>, filters::svf_eq<voices>>(),
	                Factory{"dynamics"}.registeredNode<dynamics::comp, wrap::illegal_poly<dynamics::comp>>(),
	                Factory{"dynamics"}.registeredNode<dynamics::gate, wrap::illegal_poly<dynamics::gate>>(),
	                Factory{"dynamics"}.registeredNode<dynamics::limiter, wrap::illegal_poly<dynamics::limiter>>(),
	                Factory{"dynamics"}.registeredNode<dynamics::updown_comp, wrap::illegal_poly<dynamics::updown_comp>>(),
	                Factory{"dynamics"}.registeredNode<dynamics::envelope_follower<1>, PolyFollower>(),
	                Factory{"jdsp"}.registeredNode<jdsp::jchorus, wrap::illegal_poly<jdsp::jchorus>>(),
	                Factory{"jdsp"}.registeredNode<jdsp::jcompressor, wrap::illegal_poly<jdsp::jcompressor>>(),
	                Factory{"jdsp"}.registeredNode<jdsp::jdelay<1>, jdsp::jdelay<voices>>(),
	                Factory{"jdsp"}.registeredNode<jdsp::jdelay_cubic<1>, jdsp::jdelay_cubic<voices>>(),
	                Factory{"jdsp"}.registeredNode<jdsp::jdelay_thiran<1>, jdsp::jdelay_thiran<voices>>(),
	                Factory{"jdsp"}.registeredNode<jdsp::jpanner<1>, jdsp::jpanner<voices>>(),
	                Factory{"jdsp"}.node<jdsp::jlinkwitzriley, false>() })
	{
		const auto library = n.factoryPath.upToFirstOccurrenceOf(".", false, false);
		if (n.factoryPath == "jdsp.jlinkwitzriley") n.voicePolicy = Node::VoicePolicy::MonoFallback;
		if (library == "filters" || n.factoryPath == "jdsp.jlinkwitzriley") n.externalSlots["Filters"] = 1;
		if (library == "dynamics" || n.factoryPath == "jdsp.jcompressor")
		{
			n.externalSlots["DisplayBuffers"] = 1;
			n.modulationOutput = n.needsModulationWrapper = true;
			if (n.factoryPath != "dynamics.updown_comp") n.normalizedOutput = S::Yes;
			n.callbacks.push_back({ Callback::HandleModulation, I::Active });
		}
		n.processesEvents = S::No;
		if (!n.hasCallback(Callback::HandleHiseEvent)) n.callbacks.push_back({ Callback::HandleHiseEvent, I::Empty });
		if (!n.externalSlots.empty()) n.callbacks.push_back({ Callback::SetExternalData });
		const auto channels = n.factoryPath == "jdsp.jpanner" ? Node::Stereo : Node::Stereo | Node::Mono;
		NodeBuilder builder(std::move(n));
		builder.callbacks({ Callback::Prepare, Callback::Reset, Callback::Process, Callback::ProcessFrame });
		builder.native(library, channels);
		if (auto r = add(builder.build()); r.failed()) return r;
	}
	// The convolution frame entry asserts. It is not a paired block/frame SNEX import.
	using Audio = data::external::audiofile<0>;
	auto convolution = Factory{"filters"}.registeredNode<wrap::data<filters::convolution, Audio>>();
	NodeBuilder::emptyEventHandler(convolution);
	return add(NodeBuilder(std::move(convolution))
		.callbacks({ Callback::Prepare, Callback::Reset, Callback::Process, Callback::SetExternalData }).build());
}
}
