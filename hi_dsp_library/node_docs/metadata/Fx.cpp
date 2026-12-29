namespace scriptnode::metadata
{
Result Catalogue::addFx()
{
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
