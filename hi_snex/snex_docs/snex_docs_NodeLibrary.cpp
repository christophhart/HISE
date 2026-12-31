namespace snex::docs::nodes
{
using namespace juce;
using Node = scriptnode::metadata::Node;
using Callback = scriptnode::metadata::Callback;
using Help = scriptnode::metadata::Documentation;

// Catalogue generation has no Compiler. At import, StructType::setApiMetadata checks each
// declaration against the actual overloads already registered by LibraryNode.
Class project(const Node& node, const scriptnode::NativeNodeInfo& native)
{
	const auto& help = node.documentation;
	auto owner = Class(node.configuration.snex.type)
		.withInclude(node.snexInclude)
		.withDescription(help.summary);
	auto add = [&](const Method& method) { owner = std::move(owner).withMethod(method); };
	for (auto callback : node.callbacks)
	{
		const auto name = callback.name();
		const auto text = help.get(Help::CallbackHelp, name);
		auto method = Method(name).withDescription(text);
		switch (callback.id)
		{
		case Callback::Process:
		case Callback::ProcessFrame:
			for (int channels : { 1, 2 })
			{
				if (!(node.snexChannels & (channels == 1 ? Node::Mono : Node::Stereo))) continue;
				if (callback.id == Callback::Process)
					add(method.withArgument("ProcessData<" + String(channels) + ">&", "data", "Audio channels and events"));
				else
					add(method.withArgument("span<float, " + String(channels) + ">&", "frame",
					                        "Writable frame with one sample per channel"));
			}
			break;
		case Callback::Prepare:
			add(method.withDescription(hise::javadoc::Binding::paragraphs("Configures the node before processing.", text))
				.withArgument("PrepareSpecs", "specs", "Audio and voice settings"));
			break;
		case Callback::Reset:
			add(method.withDescription(hise::javadoc::Binding::paragraphs("Clears the node's processing state.", text)));
			break;
		case Callback::HandleHiseEvent:
			// Empty native callbacks still have a callable SNEX declaration.
			if (text.isEmpty() && callback.implementation == Callback::Implementation::Empty)
				method = method.withDescription("Ignores incoming events.");
			add(method.withArgument("HiseEvent&", "e", "Incoming event"));
			break;
		default: jassertfalse; break;
		}
	}
	if (!native.parameters.empty())
		add(Method("setParameter").withDescription("Sets a node parameter by its declared index.")
			.withIntTemplateParameter("P", "Compile-time parameter index, not the position in the parameter list.")
			.withArgument("double", "value", "New parameter value in the node's native range"));
	for (const auto& parameter : native.parameters)
	{
		// Only exact verified IDs in this pilot. Never match setters by position.
		const auto* p = node.findParameter(parameter.name);
		if (!p || !parameter.function) continue;
		auto text = help.get(Help::ParameterHelp, parameter.name);
		if (text.isEmpty()) text = "Sets the node parameter `" + parameter.name + "`.";
		text << "\n\n" << scriptnode::docs::parameterDetails(*p);
		add(Method("set" + parameter.name).withDescription(text)
			.withArgument("double", "value", "New parameter value in the node's native range"));
	}
	return owner;
}

static Item::Ptr reverb(DocumentationContext context)
{
	scriptnode::metadata::Catalogue catalogue;
	if (auto r = catalogue.addFx(); r.failed())
	{
		DBG(r.getErrorMessage());
		jassertfalse;
		return {};
	}
	if (auto node = catalogue.find("fx.reverb"))
		if (auto native = scriptnode::NativeNodeFunctionMap::getNodeInfo(node->configuration.snex.type))
			return project(*node, *native).toMetadata(context);
	jassertfalse;
	return {};
}
}
