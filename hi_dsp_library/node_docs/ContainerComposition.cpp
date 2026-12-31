namespace scriptnode::metadata
{
namespace container_mapping
{
using C = ContainerComposition;

// Only physical factories own the mapping. The legacy graph projections use the same factory rows.
template <typename AddInput>
static void append(std::vector<Node>& nodes, AddInput input)
{
	auto add = [&](const String& id, const String& wrapper = {}, C::Source source = C::NoArgument,
	               const String& key = {}, var value = {})
	{
		auto& n = nodes.emplace_back(Factory::declaration("container." + id));
		n.kind = Node::Container;
		// NodeContainerFactory registers one raw type, independently of the children's voices.
		n.voicePolicy = Node::VoicePolicy::MonoFallback;
		if (id == "modchain" || id == "sidechain" || id == "offline")
			n.callbacks.push_back({ Callback::Prepare, Callback::Implementation::Active });
		if (id != "offline") n.callbacks.push_back({ Callback::Process, Callback::Implementation::Active });
		n.composition = { C::Serial, wrapper, source, key, value };
	};
	add("split");
	nodes.back().composition.base = C::Split;
	add("multi");
	nodes.back().composition.base = C::Multi;
	add("midichain", "wrap.midi");
	add("modchain", "wrap.control_rate");
	add("no_midi", "wrap.no_midi");
	add("offline", "wrap.offline");
	add("sidechain", "wrap.sidechain");
	add("dynamic_blocksize", "wrap.dynamic_blocksize");
	input(nodes.back(), "BlockSize", { 0, 7, 1 }, 4).names =
		StringArray{ "1", "8", "16", "32", "64", "128", "256", "512" };
	add("repitch", "wrap.repitch", C::Constant, "InterpolatorType", "interpolators::dynamic");
	input(nodes.back(), "RepitchFactor", { 0.5, 2.0 }, 1);
	input(nodes.back(), "Interpolation", { 0, 2, 1 }, 0).names = StringArray{ "Cubic", "Linear", "None" };
	add("soft_bypass", "bypass.smoothed", C::Property, "SmoothingTime", "SmoothingTime");
	nodes.back().properties.push_back({ "SmoothingTime", Node::Property::Integer, 20, -1, INT_MAX });
	for (int channels : { 1, 2 })
	{
		add("frame" + String(channels) + "_block", "wrap.frame", C::Constant, "NumChannels", channels);
		nodes.back().fixedChannels = channels;
	}
	add("framex_block", "wrap.frame", C::Context, "NumChannels", "NumChannels");
	for (int size : { 8, 16, 32, 64, 128, 256 })
		add("fix" + String(size) + "_block", "wrap.fix_block", C::Constant, "BlockSize", size);
	add("fix_blockx", "wrap.fix_block", C::Property, "BlockSize", "BlockSize");
	nodes.back().properties.push_back({ "BlockSize", Node::Property::Integer, 64, 8, 512 });
	for (int i = 0; i <= wrap::oversample_base::MaxOversamplingExponent; ++i)
	{
		const int factor = i == 0 ? 0 : 1 << i;
		const auto suffix = i == 0 ? String() : String(factor) + "x";
		add("oversample" + suffix, "wrap.oversample", C::Constant, "Factor", factor);
		if (i == 0)
			input(nodes.back(), "Oversampling", { 0, 4, 1 }, 1).names = StringArray{ "None", "2x", "4x", "8x", "16x" };
		input(nodes.back(), "FilterType", { 0, 1, 1 }, 0).names = StringArray{ "Polyphase", "FIR" };
	}
}

static bool accepts(const Node& node, var value)
{
	const auto& c = node.composition;
	if (c.source == C::Constant)
	{
		if (c.value.isInt() || c.value.isInt64())
			return (value.isInt() || value.isInt64()) && (int64)c.value == (int64)value;
		return c.value.isString() && c.value.equalsWithSameType(value);
	}
	if (!(value.isInt() || value.isInt64())) return false;
	if (c.source == C::Context) return (int64)value > 0 && (int64)value <= NUM_MAX_CHANNELS;
	const auto* property = node.findProperty(c.value.toString());
	if (!property || property->resolve(value).failed()) return false;
	return c.argument != "BlockSize" || isPowerOfTwo((int)value);
}
}

Result Catalogue::validateCompositions() const
{
	using C = ContainerComposition;
	for (const auto& entry : nodes)
	{
		const auto& n = entry.second;
		const auto& c = n.composition;
		if (c.base == C::None) continue;
		auto invalid = [&] { return Result::fail(entry.first + ": invalid container composition"); };
		if (n.kind != Node::Container) return invalid();
		if (c.source == C::NoArgument && (c.argument.isNotEmpty() || !c.value.isVoid())) return invalid();
		if (c.wrapper.isEmpty())
		{
			if (c.source != C::NoArgument) return invalid();
			continue;
		}
		auto wrapper = find(c.wrapper);
		if (!wrapper || wrapper->kind != Node::Wrapper) return invalid();
		bool matched = false;
		for (const auto& arg : wrapper->configuration.arguments)
		{
			if (arg.id.toString() != c.argument)
			{
				if (!arg.optional) return invalid();
				continue;
			}
			matched = true;
			if (c.source == C::Constant)
			{
				if (arg.kind == ConfigurationArgument::Integer && !c.value.isInt() && !c.value.isInt64()) return invalid();
				if (arg.kind == ConfigurationArgument::Type && !c.value.isString()) return invalid();
			}
			else if (arg.kind != ConfigurationArgument::Integer || !c.value.isString()
			         || (c.source == C::Property && !n.findProperty(c.value.toString()))
			         || (c.source == C::Context && c.value.toString() != "NumChannels")) return invalid();
		}
		if (matched != (c.source != C::NoArgument)) return invalid();
	}
	return Result::ok();
}

Result Catalogue::resolveContainer(const String& factory, const NamedValueSet& properties,
                                   const NamedValueSet& context, ContainerSpecialization& output) const
{
	using C = ContainerComposition;
	const auto* n = find(factory);
	if (!n || n->kind != Node::Container || n->composition.base == C::None)
		return Result::fail("No ordinary composition for " + factory);
	const auto& c = n->composition;
	ContainerSpecialization result{ c.base, c.wrapper, {}, factory };
	if (c.source != C::NoArgument)
	{
		var value = c.value;
		if (c.source != C::Constant)
		{
			const auto key = c.value.toString();
			const auto& source = c.source == C::Context ? context : properties;
			value = source[Identifier(key)];
			if (c.source == C::Property && value.isVoid())
				if (auto* property = n->findProperty(key)) value = property->defaultValue;
		}
		if (!container_mapping::accepts(*n, value)) return Result::fail(factory + ": missing or invalid " + c.argument);
		result.arguments.set(Identifier(c.argument), value);
	}
	output = std::move(result);
	return Result::ok();
}

Result Catalogue::resolveContainerFactory(const ContainerSpecialization& input, String& output) const
{
	using C = ContainerComposition;
	// Where a family has dedicated fixed factories, only these are canonical for new authoring.
	const bool fixedFamily = input.factoryPath.isEmpty() && std::any_of(nodes.begin(), nodes.end(), [&](const auto& e)
	{
		const auto& c = e.second.composition;
		return c.base == input.base && c.wrapper == input.wrapper && c.source == C::Constant;
	});
	String match;
	for (const auto& entry : nodes)
	{
		const auto& c = entry.second.composition;
		if (c.base == C::None || c.base != input.base || c.wrapper != input.wrapper) continue;
		if (input.factoryPath.isNotEmpty() && entry.first != input.factoryPath) continue;
		if (fixedFamily && c.source != C::Constant) continue;
		if (input.arguments.size() != (c.source == C::NoArgument ? 0 : 1)) continue;
		if (c.source != C::NoArgument && !container_mapping::accepts(entry.second, input.arguments[Identifier(c.argument)]))
			continue;
		if (match.isNotEmpty()) return Result::fail("Ambiguous container factories: " + match + ", " + entry.first);
		match = entry.first;
	}
	if (match.isEmpty()) return Result::fail("Unsupported container specialization: " + input.wrapper);
	output = match;
	return Result::ok();
}
}
