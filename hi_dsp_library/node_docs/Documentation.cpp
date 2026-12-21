namespace scriptnode::docs
{
String graphKeyword(const String& name)
{
	static const std::map<String, String> help
	{
		{ "#graph", "Starts a scriptnode graph block inside SNEX. Declare one `network` before `#endgraph`."
			"\n\n```cpp\n#graph\nnetwork Example { Graph:core.gain; };\n#endgraph\n```" },
		{ "#endgraph", "Ends the current `#graph` block and resumes ordinary SNEX source." },
		{ "using", "Names a reusable expression. Each use creates an independent instance with its own state."
			"\n\n`using Drive = core.gain -> math.tanh;`" },
		{ "define", "Names one concrete instance. Place it by name in `Graph` and use `@id` in cables."
			"\n\n`define @level = core.gain[Gain:-6];`" },
		{ "template", "Declares a reusable component with audio or cable arguments. Each use of an audio "
			"prototype creates a separate instance.\n\n`template Twice<T> = T -> T;`" },
		{ "network", "Declares the root network and its public interface. Each graph block has exactly one."
			"\n\n`network Drive { Graph:core.gain -> math.tanh; };`" },
		{ "Graph", "Defines the audio path. Use `->` for serial processing, `+` to sum parallel paths, "
			"`|` to partition channels and `?` to select a branch.\n\n`Graph:core.gain -> math.tanh;`" },
		{ "Parameters", "Declares public controls. `=>` connects a control; `<=>` also copies the target's "
			"initial range and default.\n\n`Parameters:{ Volume <=> @level.Gain; };`" },
		{ "Connections", "Adds cables between named instances without changing the audio path."
			"\n\n`Connections:{ @peak => @level.Gain; };`" },
		{ "ExternalData", "Maps declared public data slots to node slots. Indices start at zero."
			"\n\n`ExternalData:{ AudioFiles[0] => @player[0]; };`" },
		{ "empty", "Creates an editable chain with no children. Audio passes through unchanged." },
		{ "chain", "Groups processors into a serial container. `chain:(core.gain -> math.tanh)`" },
		{ "frame", "Processes the enclosed nodes one sample frame at a time. `frame<2>:(A -> B)`" },
		{ "fix_block", "Processes the enclosed nodes with a fixed block size. `fix_block<32>:(A -> B)`" },
		{ "modchain", "Groups processors into a modulation chain. `modchain:(core.ramp -> core.peak)`" },
		{ "offline", "Holds control nodes outside the audio processing path. `offline:control.xfader`" },
		{ "oversample", "Runs the enclosed processors at a higher sample rate. `oversample<4>:math.tanh`" },
		{ "soft_bypass", "Smoothly switches between processed and unprocessed audio. `soft_bypass:math.tanh`" }
	};
	if (auto it = help.find(name); it != help.end()) return "### `" + name + "`\n\n" + it->second;
	return {};
}

struct NodeHelp
{
	String summary, traits;
	std::map<String, String> members;
	String warning;
	StringArray related;
};

static const NodeHelp& helpFor(const String& path)
{
	static const std::map<String, NodeHelp> help
	{
		{ "control.xfader", {
			"Distributes fade coefficients across multiple outputs based on a single crossfade position "
			"and a selectable fade curve.", "Control node | Monophonic",
			{
				{ "Value", "Crossfade position." },
				{ "NumParameters", "Number of output slots, default 2." },
				{ "Mode", "Fade curve" }
			},
			"Harmonics mode can produce values above 1.0 for higher output indices.",
			{ "control.blend", "control.branch_cable" }
		} },
		{ "fx.reverb", {
			"Applies the JUCE reverb without mixing in the dry signal.", "Audio processor | Monophonic",
			{
				{ "Damping", "High-frequency absorption in the reverb tail." },
				{ "Size", "Room size controlling the length of the reverb tail." },
				{ "Width", "Stereo width of the reverb signal." }
			}
		} },
		{ "jdsp.jlinkwitzriley", { "Linkwitz-Riley crossover filter." } }
	};
	static const NodeHelp empty;
	auto it = help.find(path);
	return it == help.end() ? empty : it->second;
}

void describe(metadata::Node& node)
{
	const auto& help = helpFor(node.factoryPath);
	if (help.summary.isNotEmpty()) node.description = help.summary;
	for (auto& p : node.parameters)
		if (auto it = help.members.find(p.info.getId()); it != help.members.end()) p.description = it->second;
	if (node.factoryPath == "fx.reverb")
		for (auto& c : node.callbacks)
			if (c.id == metadata::Callback::Process) c.description = "Applies reverb without mixing in the dry signal.";
}

static String rangeText(const metadata::Parameter& p)
{
	const auto range = p.info.toRange();
	return String(range.inv ? range.rng.end : range.rng.start) + " .. "
	     + String(range.inv ? range.rng.start : range.rng.end);
}

String markdown(const metadata::Node& node, const String& member)
{
	const auto& help = helpFor(node.factoryPath);
	auto property = [&](const String& key)
	{
		String text;
		if (auto it = help.members.find(key); it != help.members.end()) text = it->second;
		const auto values = node.propertyValues(key);
		if (!values.isEmpty()) text << ": " << values.joinIntoString(", ") << ".";
		return text;
	};
	String text = "### " + node.factoryPath;
	if (member.isNotEmpty())
	{
		text << "." << member << "\n\n";
		if (auto p = node.findParameter(member))
		{
			if (p->description.isNotEmpty()) text << p->description << "\n\n";
			text << "Range: `" << rangeText(*p) << "`  \nDefault: `" << p->info.defaultValue << "`";
			if (!p->names.isEmpty()) text << "\n\n" << p->names.joinIntoString(", ");
		}
		else text << property(member);
		return text;
	}
	if (node.description.isNotEmpty()) text << "\n\n" << node.description;
	StringArray traits;
	if (help.traits.isNotEmpty()) traits.add(help.traits);
	if (node.outsideSignalPath) traits.add("Outside signal path");
	if (!traits.isEmpty()) text << "\n\n" << traits.joinIntoString(" | ");
	if (!node.parameters.empty())
	{
		text << "\n\n**Parameters**\n\n| Name | Range | Default |\n| --- | --- | --- |";
		for (const auto& p : node.parameters)
			text << "\n| " << p.info.getId() << " | " << rangeText(p) << " | " << p.info.defaultValue << " |";
	}
	const auto properties = node.propertyIds();
	if (!properties.isEmpty()) text << "\n\n**Properties**\n";
	for (const auto& key : properties)
	{
		text << "\n- `" << key << "`";
		auto detail = property(key);
		if (detail.isNotEmpty()) text << " - " << detail;
	}
	if (help.warning.isNotEmpty()) text << "\n\n**Common mistakes**\n\n" << help.warning;
	if (!help.related.isEmpty()) text << "\n\n**See also:** `" << help.related.joinIntoString("`, `") << "`";
	return text;
}
}
