namespace scriptnode::metadata
{
Result Catalogue::addMath()
{
	Factory maths{ "math" };
	constexpr int voices = NUM_POLYPHONIC_VOICES;
	using Table = wrap::data<math::table, data::external::table<0>>;
	using Pack = wrap::data<math::pack, data::external::sliderpack<0>>;
	// The mono aliases still take NV in handwritten SNEX. Only the host falls back to one voice.
	for (auto n : { maths.registeredNode<math::abs<1>>(),
	                maths.registeredNode<math::clear<1>>(),
	                maths.registeredNode<math::fill1<1>>(),
	                maths.registeredNode<math::inv<1>>(),
	                maths.registeredNode<math::mod2sig<1>>(),
	                maths.registeredNode<math::mod_inv<1>>(),
	                maths.registeredNode<math::pi<1>>(),
	                maths.registeredNode<math::rect<1>>(),
	                maths.registeredNode<math::sig2mod<1>>(),
	                maths.registeredNode<math::sin<1>>(),
	                maths.registeredNode<math::add<1>, math::add<voices>>(),
	                maths.registeredNode<math::clip<1>, math::clip<voices>>(),
	                maths.registeredNode<math::div<1>, math::div<voices>>(),
	                maths.registeredNode<math::fmod<1>, math::fmod<voices>>(),
	                maths.registeredNode<math::intensity<1>, math::intensity<voices>>(),
	                maths.registeredNode<math::mul<1>, math::mul<voices>>(),
	                maths.registeredNode<math::pow<1>, math::pow<voices>>(),
	                maths.registeredNode<math::sqrt<1>, math::sqrt<voices>>(),
	                maths.registeredNode<math::square<1>, math::square<voices>>(),
	                maths.registeredNode<math::sub<1>, math::sub<voices>>(),
	                maths.registeredNode<math::tanh<1>, math::tanh<voices>>(),
	                maths.registeredNode<math::map>(), maths.registeredNode<Table>(), maths.registeredNode<Pack>() })
	{
		using I = Callback::Implementation;
		n.processesEvents = Node::Support::No;
		const bool lut = n.factoryPath == "math.table" || n.factoryPath == "math.pack";
		n.callbacks.push_back({ Callback::Prepare, lut || n.factoryPath == "math.map" ? I::Empty : I::Active });
		n.callbacks.push_back({ Callback::Reset, I::Empty });
		n.callbacks.push_back({ Callback::HandleHiseEvent, I::Empty });
		if (lut) n.callbacks.push_back({ Callback::SetExternalData, I::Active });
		auto node = NodeBuilder(std::move(n)).native("math", Node::Mono | Node::Stereo)
			.callbacks({ Callback::Process, Callback::ProcessFrame }).build();
		if (auto r = add(std::move(node)); r.failed()) return r;
	}
	return Result::ok();
}
}
