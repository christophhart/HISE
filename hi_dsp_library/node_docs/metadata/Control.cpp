namespace scriptnode::metadata
{
Result Catalogue::addControl()
{
	using Outputs = parameter::list<parameter::empty, parameter::empty>;
	using Fader = control::xfader<Outputs, faders::linear>;
	auto node = NodeBuilder(Factory{ "control" }.node<Fader>())
		.switchOutputs("NumParameters", 2, faders::dynamic::NumMaxFaders, 2)
		.modeProperty("Mode", faders::dynamic::getFaderModes(), "Linear", "faders")
		.build();
	static_assert(std::is_base_of_v<control::pimpl::no_processing, Fader>);
	NodeBuilder::offlineControl(node);
	node.normalizedOutput = Node::Support::Yes;
	node.polyphonic = Node::Support::No;
	if (auto r = docs::describeControl(node); r.failed()) return r;
	return add(std::move(node));
}
}
