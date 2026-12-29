namespace scriptnode::metadata
{
Result Catalogue::addControl()
{
	using Outputs = parameter::list<parameter::empty, parameter::empty>;
	using Fader = control::xfader<Outputs, faders::linear>;
	using P = parameter::empty;
	constexpr int voices = NUM_POLYPHONIC_VOICES;
	// No live list or parameter connections are needed by createParameters().
	struct List : parameter::empty_list
	{
		void initialise(ObjectWithValueTree*) { jassertfalse; }
		void callWithRuntimeIndex(int, double) { jassertfalse; }
	};
	using PolyBranch = control::branch_cable<voices, List>;
	for (auto n : { Factory{"control"}.registeredNode<control::blend<1, P>, control::blend<voices, P>>(),
	                Factory{"control"}.registeredNode<control::change<1, P>, control::change<voices, P>>(),
	                Factory{"control"}.registeredNode<control::compare<1, P>, control::compare<voices, P>>(),
	                Factory{"control"}.registeredNode<control::delay_cable<1, P>, control::delay_cable<voices, P>>(),
	                Factory{"control"}.registeredNode<control::intensity<1, P>, control::intensity<voices, P>>(),
	                Factory{"control"}.registeredNode<control::logic_op<1, P>, control::logic_op<voices, P>>(),
	                Factory{"control"}.registeredNode<control::branch_cable<1, List>, PolyBranch>(),
	                Factory{"control"}.registeredNode<control::locked_mod<P>>(),
	                Factory{"control"}.registeredNode<control::locked_mod_unscaled<P>>(),
	                Factory{"control"}.registeredNode<control::midi_cc<P>>(),
	                Factory{"control"}.registeredNode<control::resetter<P>>(),
	                Factory{"control"}.registeredNode<control::sliderbank<List>>(),
	                Factory{"control"}.registeredNode<control::voice_bang<P>>(),
	                Factory{"control"}.registeredNode<control::xy<Outputs>>(),
	                Factory{"control"}.registeredNode<control::file_analyser<P, file_analysers::peak>>() })
	{
		NodeBuilder::offlineControl(n);
		if (n.factoryPath == "control.voice_bang" || n.factoryPath == "control.midi_cc")
		{
			n.processesEvents = Node::Support::Yes;
			n.callbacks.push_back({ Callback::HandleHiseEvent, Callback::Implementation::Active });
		}
		if (n.factoryPath == "control.voice_bang")
			for (auto& c : n.callbacks)
				if (c.id == Callback::Prepare) c.implementation = Callback::Implementation::Active;
		if (n.factoryPath == "control.logic_op")
			n.callbacks.push_back({ Callback::Reset, Callback::Implementation::Active });
		if (n.factoryPath == "control.delay_cable")
		{
			// Despite no_processing's legacy outside-path flag, the countdown needs rendered samples.
			n.processesAudio = Node::Support::Yes;
			n.callbacks.push_back({ Callback::Process, Callback::Implementation::Active });
			n.callbacks.push_back({ Callback::ProcessFrame, Callback::Implementation::Active });
		}
		if (n.factoryPath == "control.sliderbank") n.externalSlots["SliderPacks"] = 1;
		if (n.factoryPath == "control.file_analyser")
		{
			n.externalSlots["AudioFiles"] = 1;
			n.callbacks.push_back({ Callback::SetExternalData, Callback::Implementation::Active });
			Node::Property mode{ "Mode", Node::Property::Choice, "Peak" };
			mode.choices = StringArray{ "Peak", "Pitch", "Length" };
			n.properties.push_back(mode);
		}
		if (auto r = add(std::move(n)); r.failed()) return r;
	}
	for (auto n : { Factory{"control"}.registeredNode<control::pack2_writer>(),
	                Factory{"control"}.registeredNode<control::pack3_writer>(),
	                Factory{"control"}.registeredNode<control::pack4_writer>(),
	                Factory{"control"}.registeredNode<control::pack5_writer>(),
	                Factory{"control"}.registeredNode<control::pack6_writer>(),
	                Factory{"control"}.registeredNode<control::pack7_writer>(),
	                Factory{"control"}.registeredNode<control::pack8_writer>(),
	                Factory{"control"}.registeredNode<control::pack_resizer>() })
	{
		NodeBuilder::offlineControl(n);
		n.modulationOutput = false;
		n.externalSlots["SliderPacks"] = 1;
		if (n.factoryPath != "control.pack_resizer")
			n.callbacks.push_back({ Callback::SetExternalData, Callback::Implementation::Active });
		if (auto r = add(std::move(n)); r.failed()) return r;
	}
	using Smooth = control::smoothed_parameter<voices, smoothers::linear_ramp<voices>>;
	using Raw = control::smoothed_parameter_unscaled<voices, smoothers::linear_ramp<voices>>;
	using SmoothMono = control::smoothed_parameter<1, smoothers::linear_ramp<1>>;
	using RawMono = control::smoothed_parameter_unscaled<1, smoothers::linear_ramp<1>>;
	for (auto n : { Factory{"control"}.registeredNode<control::midi<midi_logic::gate<1>>>(),
	                Factory{"control"}.registeredNode<control::ppq<1>, control::ppq<voices>>(),
	                Factory{"control"}.registeredNode<control::tempo_sync<1>, control::tempo_sync<voices>>(),
	                Factory{"control"}.registeredNode<control::transport<1>, control::transport<voices>>(),
	                Factory{"control"}.registeredNode<SmoothMono, Smooth>(),
	                Factory{"control"}.registeredNode<RawMono, Raw>() })
	{
		n.modulationOutput = n.needsModulationWrapper = true;
		n.callbacks.push_back({ Callback::HandleModulation, Callback::Implementation::Active });
		Node::Property mode{ "Mode", Node::Property::Choice, "Gate" };
		if (n.factoryPath == "control.midi")
		{
			n.processesEvents = n.normalizedOutput = Node::Support::Yes;
			n.callbacks.push_back({ Callback::Reset, Callback::Implementation::Active });
			n.callbacks.push_back({ Callback::HandleHiseEvent, Callback::Implementation::Active });
			mode.choices = StringArray{ "Gate", "Velocity", "NoteNumber", "Frequency", "Random" };
		}
		else
			NodeBuilder::emptyEventHandler(n); // Tempo listeners and smoothers do not consume MIDI events.
		if (n.native.modeNamespace == "smoothers")
		{
			n.callbacks.push_back({ Callback::Reset, Callback::Implementation::Active });
			mode.defaultValue = "Linear Ramp";
			mode.choices = StringArray{ "NoSmoothing", "Linear Ramp", "Low Pass" };
		}
		if (!mode.choices.isEmpty()) n.properties.push_back(mode);
		if (auto r = add(std::move(n)); r.failed()) return r;
	}
	auto node = NodeBuilder(Factory{ "control" }.registeredNode<Fader>())
		.switchOutputs("NumParameters", 2, faders::dynamic::NumMaxFaders, 2)
		.modeProperty("Mode", faders::dynamic::getFaderModes(), "Linear")
		.build();
	static_assert(std::is_base_of_v<control::pimpl::no_processing, Fader>);
	NodeBuilder::offlineControl(node);
	node.normalizedOutput = Node::Support::Yes;
	node.polyphonic = Node::Support::No;
	if (auto r = docs::describeControl(node); r.failed()) return r;
	return add(std::move(node));
}
}
