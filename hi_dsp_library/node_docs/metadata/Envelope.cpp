namespace scriptnode::metadata
{
Result Catalogue::addEnvelope()
{
	using Outputs = parameter::list<parameter::empty, parameter::empty>;
	using Envelope = envelope::ahdsr<1, Outputs>;
	using Support = Node::Support;
	auto node = NodeBuilder(Factory{ "envelope" }.node<Envelope>())
		.callbacks({ Callback::Prepare, Callback::Reset, Callback::Process, Callback::ProcessFrame,
		             Callback::HandleHiseEvent })
		.build();
	static_assert(std::is_base_of_v<control::pimpl::parameter_node_base<Outputs>, Envelope>);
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
