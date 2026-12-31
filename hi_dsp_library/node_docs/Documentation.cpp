namespace scriptnode::docs
{
String graphKeyword(const String& name)
{
	static const std::map<String, String> help
	{
		{ "#graph", "Starts a graph named after this file or the explicit ID. Declare one `export`."
			"\n\n```cpp\n#graph <Example>\nexport { Graph:core.gain; };\n#endgraph\n```" },
		{ "#parameters", "Defines parameters for the filename stem or an explicit `<Node>` in this source." },
		{ "#endparameters", "Ends a parameter block." },
		{ "#endgraph", "Ends the current `#graph` block and resumes ordinary SNEX source." },
		{ "const", "Names a `value`, `range`, `expr`, `convert` or `operator`. Declare it before its first use." },
		{ "value", "Names a number, string or boolean for reuse in properties and arguments."
			"\n\n```cpp\nconst value LEVEL = -6;\nusing Quiet = core.gain[Gain:LEVEL];\n```" },
		{ "range", "Names a parameter range. Two numbers set the endpoints; a third allows a skewed midpoint."
			"\n\n```cpp\nconst range Freq { 20 .. 1000 .. 20000 $hz };\n"
			"Parameters:{ Cutoff[Freq] => @filter.Frequency; };\n```" },
		{ "expr", "Transforms each incoming value with a formula. `input` is the current value. "
			"Use the name in a cable, supplying any arguments in angle brackets."
			"\n\n```cpp\nconst expr Sat<G> { Math.tanh(input * G) };\n"
			"Parameters:{ Drive => Sat<2> => @target; };\n```" },
		{ "convert", "Names a conversion between units or ranges. Insert it between a source and a target "
			"to convert the incoming value, for example from frequency to period."
			"\n\n```cpp\nconst convert Hz2Ms { $hz -> $ms };\n"
			"Parameters:{ Rate[$hz] => Hz2Ms => @delay.DelayTime; };\n```" },
		{ "operator", "Applies a single arithmetic operation to the incoming value in a cable."
			"\n\n```cpp\nconst operator Offset<X> { += X };\n"
			"Parameters:{ Level => Offset<2> => @target; };\n```" },
		{ "using", "Names a reusable expression. Each use creates an independent instance with its own state."
			"\n\n`using Drive = core.gain -> math.tanh;`" },
		{ "define", "Names one concrete instance. Use `@id` both to place it in `Graph` and to reference it in cables."
			"\n\n`define @level = core.gain[Gain:-6];`" },
		{ "template", "Declares a reusable component with audio or cable arguments. Each use of an audio "
			"prototype creates a separate instance.\n\n`template Twice<T> = T -> T;`" },
		{ "import", "Makes a wrapped SNEX_NODE from this file available by name. `import Drive;`" },
		{ "export", "Promote an expression or instance, or declare a new public interface with a structured body."
			"\n\n`export { Graph:core.gain -> math.tanh; };`" },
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
		{ "framex_block", "Processes one frame at a time using the surrounding channel count." },
		{ "fix_blockx", "Sets the processing block size with the `BlockSize` property." },
		{ "midi", "Delivers MIDI events to the enclosed processors. `midi:core.gain`" },
		{ "no_midi", "Suppresses MIDI events for the enclosed processors. `no_midi:core.gain`" },
		{ "sidechain", "Provides extra channels for sidechain processing. `sidechain:core.gain`" },
		{ "repitch", "Resamples the enclosed signal path. `repitch:math.tanh`" },
		{ "dynamic_blocksize", "Changes the processing block size at runtime. `dynamic_blocksize:math.tanh`" },
		{ "modchain", "Groups processors into a modulation chain. `modchain:(core.ramp -> core.peak)`" },
		{ "offline", "Holds control nodes outside the audio processing path. `offline:control.xfader`" },
		{ "oversample", "Runs the enclosed processors at a higher sample rate. `oversample<4>:math.tanh`"
			"\n\nConnecting `@os.Factor` selects dynamic oversampling. Use `Dynamic:true` to keep it unconnected." },
		{ "soft_bypass", "Smoothly switches between processed and unprocessed audio. `soft_bypass:math.tanh`" }
	};
	if (auto it = help.find(name); it != help.end()) return "### `" + name + "`\n\n" + it->second;
	return {};
}

using Help = metadata::Documentation;

struct Builder
{
	Builder(metadata::Node& target, const String& id) : node(target), path(id) {}
	Builder& summary(const String& text) { help.summary = text; return *this; }
	Builder& parameter(const String& id, const String& text)
	{
		help.members.push_back({ Help::ParameterHelp, id, text });
		return *this;
	}
	Builder& property(const String& id, const String& text)
	{
		help.members.push_back({ Help::PropertyHelp, id, text });
		return *this;
	}
	Builder& warning(const String& text)
	{
		help.notes.add({ "warning", {}, text });
		return *this;
	}
	Builder& related(const StringArray& paths) { help.related = paths; return *this; }
	Builder& output(const String& id, const String& text)
	{
		help.members.push_back({ Help::OutputHelp, id, text });
		return *this;
	}
	Builder& callback(const String& id, const String& text)
	{
		help.members.push_back({ Help::CallbackHelp, id, text });
		return *this;
	}
	Result finish()
	{
		if (node.factoryPath != path) return Result::fail("Unexpected documentation target: " + path);
		// Catalogue::add validates member references for both authoring and JSON reload.
		node.documentation = std::move(help);
		return Result::ok();
	}
private:
	metadata::Node& node;
	String path;
	Help help;
};

#if USE_BACKEND
StringArray searchTags(const String& factoryPath)
{
	if (auto* doc = javadoc::getResource().find("node", factoryPath))
		return doc->getTags();

	return {};
}

String shortHelp(const String& factoryPath, const String& parameter)
{
	if (auto* doc = javadoc::getResource().find("node", factoryPath))
	{
		if (parameter.isEmpty())
			return doc->getDescription();

		hise::javadoc::Documentation::Member member;
		if (doc->findMember("param", parameter, member))
			return member.description;
	}

	return {};
}
#endif

static String rangeText(const metadata::Parameter& p)
{
	const auto range = p.info.toRange();
	return String(range.inv ? range.rng.end : range.rng.start) + " .. "
	     + String(range.inv ? range.rng.start : range.rng.end);
}

String parameterDetails(const metadata::Parameter& p)
{
	String text;
	text << "Range: `" << rangeText(p) << "`  \nDefault: `" << p.info.defaultValue << "`";
	if (!p.names.isEmpty()) text << "\n\n" << p.names.joinIntoString(", ");
	return text;
}

String markdown(const metadata::Node& node, const String& member)
{
	const auto& help = node.documentation;
	auto property = [&](const String& key)
	{
		auto text = help.get(Help::PropertyHelp, key);
		if (auto p = node.findProperty(key))
		{
			if (!p->choices.isEmpty()) text << ": " << p->choices.joinIntoString(", ") << ".";
			if (p->kind == metadata::Node::Property::Integer)
				text << " Range: `" << p->minimum << " .. " << p->maximum << "`.";
			if (!p->defaultValue.isVoid()) text << " Default: `" << p->defaultValue.toString() << "`.";
		}
		return text;
	};
	String text = "### " + node.factoryPath;
	if (member.isNotEmpty())
	{
		text << "." << member << "\n\n";
		if (node.oversampling.enabled() && member == "Dynamic")
			return text + "Keep dynamic oversampling without a cable. A connection to Factor implies `Dynamic:true`.";
		if (node.kind == metadata::Node::Wrapper && member == "Channels")
			return text + "Channel count for frame processing.";
		if (node.kind == metadata::Node::Wrapper && member == "BlockSize" && !node.findParameter(member))
			return text + "Number of samples per processing block.";
		if (auto p = node.findParameter(member))
		{
			if (node.oversampling.enabled() && member == "Factor")
				return text + "Physical multiplier (default 2). Dynamic mode also accepts 1. "
					"Matched controls use exponents " + rangeText(*p) + ": " + p->names.joinIntoString(", ");
			auto description = help.get(Help::ParameterHelp, member);
			if (description.isNotEmpty()) text << description << "\n\n";
			text << parameterDetails(*p);
		}
		else text << property(member);
		return text;
	}
	if (help.summary.isNotEmpty()) text << "\n\n" << help.summary;
	if (help.details.isNotEmpty()) text << "\n\n" << help.details;
	StringArray traits;
	if (node.controlNode == metadata::Node::Support::Yes) traits.add("Control node");
	if (node.illegalPoly || node.polyphonic == metadata::Node::Support::No) traits.add("Monophonic");
	if (node.polyphonic == metadata::Node::Support::Yes) traits.add("Polyphonic");
	if (node.outsideSignalPath == metadata::Node::Support::Yes) traits.add("Outside signal path");
	if (node.processesAudio == metadata::Node::Support::Yes) traits.add("Processes audio");
	if (node.processesEvents == metadata::Node::Support::Yes) traits.add("Handles HISE events");
	if (!traits.isEmpty()) text << "\n\n" << traits.joinIntoString(" | ");
	if (!node.parameters.empty())
	{
		text << "\n\n**Parameters**\n\n| Name | Range | Default |\n| --- | --- | --- |";
		for (const auto& p : node.parameters)
			text << "\n| " << p.info.getId() << " | " << rangeText(p) << " | " << p.info.defaultValue << " |";
	}
	if (!node.outputNames.isEmpty()) text << "\n\n**Modulation outputs**\n";
	for (const auto& name : node.outputNames)
	{
		text << "\n- `" << name << "`";
		auto detail = help.get(Help::OutputHelp, name);
		if (detail.isNotEmpty()) text << " - " << detail;
	}
	const auto properties = node.propertyIds();
	if (!properties.isEmpty()) text << "\n\n**Properties**\n";
	for (const auto& key : properties)
	{
		text << "\n- `" << key << "`";
		auto detail = property(key);
		if (detail.isNotEmpty()) text << " - " << detail;
	}
	if (help.returns.isNotEmpty()) text << "\n\n**Returns:** " << help.returns;
	for (const auto& note : help.notes)
	{
		text << (note.kind == "warning" ? "\n\n**Common mistakes**\n\n" : "\n\n**Hint**\n\n");
		if (note.title.isNotEmpty()) text << note.title << ": ";
		text << note.body;
	}
	for (const auto& example : help.examples)
		text << "\n\n```" << example.language << "\n" << example.code << "\n```";
	if (!help.tags.isEmpty()) text << "\n\n**Tags:** " << help.tags.joinIntoString(", ");
	if (!help.related.isEmpty()) text << "\n\n**See also:** `" << help.related.joinIntoString("`, `") << "`";
	return text;
}
}

#include "docs/Fx.cpp"
#include "docs/Control.cpp"
#include "docs/Envelope.cpp"
