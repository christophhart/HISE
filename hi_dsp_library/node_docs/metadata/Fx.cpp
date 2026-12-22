namespace scriptnode::metadata
{
Result Catalogue::addFx()
{
	auto reverb = NodeBuilder(Factory{ "fx" }.node<fx::reverb>())
		.illegalPoly()
		.native("fx", Node::Mono | Node::Stereo)
		.callbacks({ Callback::Prepare, Callback::Reset, Callback::Process, Callback::ProcessFrame,
		             Callback::HandleHiseEvent })
		.build();
	if (auto r = docs::describeFx(reverb); r.failed()) return r;
	return add(std::move(reverb));
}
}
