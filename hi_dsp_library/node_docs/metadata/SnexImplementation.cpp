namespace scriptnode::metadata
{
Result Catalogue::assignSnexImplementations()
{
	using Strategy = Node::SnexImplementation;
	// Explicit membership, not a fallback by factory prefix. New records stay unassigned until reviewed.
	struct Group
	{
		Strategy strategy;
		const char* family;
		std::initializer_list<const char*> names;
	};

	const Group groups[] = {
		{ Strategy::StandardLibrary, "control", {
			"bang", "bipolar", "blend", "branch_cable", "cable_expr", "change", "compare", "converter",
			"delay_cable", "file_analyser", "input_toggle", "intensity", "locked_mod", "locked_mod_unscaled",
			"logic_op", "midi", "midi_cc", "minmax", "minmax2norm", "normaliser", "pma", "pma_unscaled",
			"random", "resetter", "smoothed_parameter", "smoothed_parameter_unscaled", "timer", "unscaler",
			"voice_bang", "xfader", "xy" } },
		{ Strategy::StandardLibrary, "math", {
			"abs", "add", "clear", "clip", "div", "expr", "fill1", "fmod", "intensity", "inv", "map", "mod2sig",
			"mod_inv", "mul", "pi", "pow", "rect", "sig2mod", "sin", "sqrt", "square", "sub", "tanh" } },
		{ Strategy::StandardLibrary, "routing", { "local_cable", "local_cable_unscaled", "matrix" } },

		{ Strategy::Native, "analyse", { "cable_probe", "fft", "goniometer", "oscilloscope" } },
		{ Strategy::Native, "control", {
			"pack2_writer", "pack3_writer", "pack4_writer", "pack5_writer", "pack6_writer", "pack7_writer",
			"pack8_writer", "pack_resizer", "ppq", "tempo_sync", "transport" } },
		{ Strategy::Native, "core", {
			"clock_ramp", "extra_mod", "file_player", "fix_delay", "fm", "gain", "global_mod", "granulator",
			"matrix_mod", "mono2stereo", "oscillator", "peak", "peak_unscaled", "phasor", "phasor_fm", "pitch_mod",
			"ramp", "recorder", "smoother", "stretch_player", "table" } },
		{ Strategy::Native, "dynamics", { "comp", "envelope_follower", "gate", "limiter", "updown_comp" } },
		{ Strategy::Native, "envelope", { "extra_mod_gate", "global_mod_gate", "silent_killer", "voice_manager" } },
		{ Strategy::Native, "filters", {
			"allpass", "biquad", "convolution", "ladder", "linkwitzriley", "moog", "one_pole", "ring_mod", "svf", "svf_eq" } },
		{ Strategy::Native, "fx", { "bitcrush", "haas", "phase_delay", "pitch_shift", "reverb", "sampleandhold" } },
		{ Strategy::Native, "jdsp", {
			"jchorus", "jcompressor", "jdelay", "jdelay_cubic", "jdelay_thiran", "jlinkwitzriley", "jpanner" } },
		{ Strategy::Native, "math", { "pack", "table" } },
		{ Strategy::Native, "routing", {
			"event_data_reader", "event_data_writer", "ms_decode", "ms_encode", "public_mod", "receive", "selector", "send" } },

		{ Strategy::NativeWithParameters, "control", { "cable_pack", "cable_table", "sliderbank" } },
		{ Strategy::NativeWithParameters, "envelope", { "ahdsr", "flex_ahdsr", "simple_ar" } },
		{ Strategy::NativeWithParameters, "routing", { "global_cable" } },

		// Clones need typed indexed child access and active-count notifications, not a scalar adapter.
		{ Strategy::Custom, "control", { "clone_cable", "clone_forward", "clone_pack" } },
		{ Strategy::Custom, "container", { "clone" } },
		// Physical compositions inherit the specialized child layout and dispatch of their builders.
		{ Strategy::Custom, "container", {
			"branch", "chain", "dynamic_blocksize", "fix128_block", "fix16_block", "fix256_block", "fix32_block",
			"fix64_block", "fix8_block", "fix_blockx", "frame1_block", "frame2_block", "framex_block", "midichain",
			"modchain", "multi", "no_midi", "offline", "oversample", "oversample16x", "oversample2x", "oversample4x",
			"oversample8x", "repitch", "sidechain", "soft_bypass", "split" } },
		// Wrappers specialize storage, forwarded interfaces and callbacks for arbitrary child types.
		{ Strategy::Custom, "bypass", { "smoothed" } },
		{ Strategy::Custom, "wrap", {
			"control_rate", "data", "dynamic_blocksize", "fix", "fix_block", "fix_blockx", "frame", "frame_x",
			"illegal_poly", "init", "midi", "mod", "no_data", "no_midi", "no_process", "node", "offline",
			"oversample", "repitch", "sidechain", "skip" } }
	};

	for (const auto& group : groups)
	{
		const auto prefix = String(group.family) + ".";
		for (auto name : group.names)
		{
			auto path = prefix + name;
			auto it = nodes.find(path);
			if (it == nodes.end() || it->second.snexImplementation != Strategy::Unassigned
			    || it->second.snexExclusion != Node::SnexExclusion::None)
				return Result::fail(path + ": stale, duplicate or excluded SNEX implementation assignment");
			it->second.snexImplementation = group.strategy;
		}
	}
	return Result::ok();
}
}
