namespace scriptnode::metadata
{
using Schema = hise::ValidatedJSON;
using Key = Schema::MetadataItem::Key;

static String argumentType(const ConfigurationArgument& a)
{
	String type;
	switch (a.kind)
	{
	case ConfigurationArgument::Integer: type = "int"; break;
	case ConfigurationArgument::Number: type = "int|double"; break;
	case ConfigurationArgument::Type: return "String";
	case ConfigurationArgument::Enum: break;
	}
	if (!a.symbols.isEmpty())
		type << (type.isEmpty() ? "enum:" : "|enum:") << a.symbols.joinIntoString(",");
	return type;
}

const WrapperDescriptor* Node::wrapperDescriptor() const
{
	if (kind == Wrapper)
		for (const auto& descriptor : wrapper_signatures::all)
			if (configuration.cpp.type == descriptor.type) return &descriptor;
	return nullptr;
}

Result ConfigurationSignature::resolve(const var& input, NamedValueSet& values) const
{
	var object = input;
	if (auto list = input.getArray())
	{
		if (list->size() > (int)arguments.size())
			return Result::fail("Too many configuration arguments");
		object = new DynamicObject();
		for (int i = 0; i < list->size(); ++i)
			object.getDynamicObject()->setProperty(arguments[i].id, list->getReference(i));
	}

	Schema schema({ { Key::id, "configuration" }, { Key::type, "JSON" } });
	for (const auto& a : arguments)
		schema.addProperty({ { Key::id, a.id.toString() }, { Key::type, argumentType(a) },
			{ Key::optional, a.optional }, { Key::defaultValue, a.defaultValue }, { Key::description, a.help } });
	schema = object;
	if (!schema.wasOk())
		return schema.getResult();

	NamedValueSet result;
	for (const auto& a : arguments)
	{
		auto value = object.getProperty(a.id, a.defaultValue);
		if (!value.isVoid())
			result.set(a.id, value);
	}
	values = std::move(result);
	return Result::ok();
}

Result TargetBinding::bind(const NamedValueSet& values, const String& childType, BoundConfiguration& output) const
{
	if (type.isEmpty()) return Result::fail("Missing target binding");
	if ((childIndex >= 0) != childType.isNotEmpty()) return Result::fail("Invalid child for " + type);

	BoundConfiguration result;
	auto setSlot = [&](int index, const var& value)
	{
		if (index >= result.templateArguments.size()) result.templateArguments.resize(index + 1);
		result.templateArguments.set(index, value);
	};
	if (childIndex >= 0) setSlot(childIndex, childType);

	for (const auto& entry : values)
		if (std::none_of(arguments.begin(), arguments.end(), [&](const ArgumentBinding& b) { return b.id == entry.name; }))
			return Result::fail(type + ": missing binding for " + entry.name.toString());

	for (const auto& binding : arguments)
	{
		if (!values.contains(binding.id))
		{
			if (binding.requiredOnTarget) return Result::fail(type + ": missing " + binding.id.toString());
			continue;
		}
		var value = values[binding.id];
		if (binding.translations.size() != 0 && value.isString())
		{
			value = binding.translations[Identifier(value.toString())];
			if (value.isVoid()) return Result::fail(type + ": unmapped " + binding.id.toString());
		}
		if (binding.layer == ConfigurationLayer::TemplateParameter)
			setSlot(binding.index, value);
		else if (binding.layer == ConfigurationLayer::BeforePrepare)
			result.setters.push_back({ binding.layer, binding.setter, value });
		else
			return Result::fail(type + ": unsupported configuration layer for " + binding.id.toString());
	}
	for (const auto& arg : result.templateArguments)
		if (arg.isVoid()) return Result::fail(type + ": missing interior template argument");
	output = std::move(result);
	return Result::ok();
}

Result ConfigurationSignature::validate(bool wrapper) const
{
	Array<Identifier> ids;
	for (const auto& a : arguments)
	{
		if (!a.id.isValid() || ids.contains(a.id) || a.id == Identifier("child") || argumentType(a).isEmpty())
			return Result::fail("Invalid configuration key " + a.id.toString());
		ids.add(a.id);
		if (!a.defaultValue.isVoid())
		{
			Schema check({ { Key::id, a.id.toString() }, { Key::type, argumentType(a) } });
			check = a.defaultValue;
			if (!a.optional || !check.wasOk())
				return Result::fail("Invalid default for " + a.id.toString());
		}
	}

	for (auto target : { &cpp, &snex })
	{
		if (target->type.isEmpty() && target->arguments.empty() && target->childIndex == -1)
			continue; // No binding for this target.
		if (target->type.isEmpty() || target->childIndex < -1 || wrapper != (target->childIndex >= 0))
			return Result::fail("Invalid target or injected child slot: " + target->type);
		Array<int> slots;
		if (wrapper)
			slots.add(target->childIndex);
		Array<Identifier> bound;
		for (const auto& b : target->arguments)
		{
			const int i = ids.indexOf(b.id);
			if (i < 0 || bound.contains(b.id))
				return Result::fail("Invalid argument binding: " + b.id.toString());
			bound.add(b.id);
			if (b.layer == ConfigurationLayer::TemplateParameter)
			{
				if (b.index < 0 || slots.contains(b.index) || b.setter.isNotEmpty())
					return Result::fail("Invalid template slot: " + b.id.toString());
				slots.add(b.index);
			}
			else if (b.index != -1 || b.setter.isEmpty())
				return Result::fail("Invalid setter: " + b.id.toString());

			if (b.translations.size() != 0)
			{
				for (auto symbol : arguments[i].symbols)
					if (!b.translations.contains(Identifier(symbol)))
						return Result::fail("Missing translation: " + symbol);
				if (arguments[i].symbols.size() != b.translations.size())
					return Result::fail("Unknown translation for " + b.id.toString());
			}
		}
		for (int i = 0; i < slots.size(); ++i)
			if (!slots.contains(i))
				return Result::fail("Unbound template position " + String(i));
	}
	return Result::ok();
}

int Choices::index(const StringArray& names, const String& spelling)
{
	const int exact = names.indexOf(spelling);
	if (exact >= 0) return exact;
	int result = -1;
	for (int i = 0; i < names.size(); ++i)
		if (names[i].removeCharacters(" \t\r\n") == spelling)
		{
			if (result >= 0) return -1;
			result = i;
		}
	return result;
}

String Choices::symbol(const StringArray& names, int i)
{
	if (!isPositiveAndBelow(i, names.size())) return {};
	auto text = names[i].removeCharacters(" \t\r\n");
	if (text.isEmpty() || CharacterFunctions::isDigit(text[0]) || index(names, text) != i) return {};
	if (!text.containsOnly("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_")) return {};
	for (auto reserved : { "true", "false", "using", "template", "define", "import", "export" })
		if (text == reserved) return {};
	return text;
}

bool Parameter::hasIndexedChoices() const
{
	if (names.isEmpty() || info.min != 0 || info.max != names.size() - 1 || info.interval != 1) return false;
	for (int i = 0; i < names.size(); ++i)
		if (names[i].isEmpty() || names.indexOf(names[i]) != i) return false;
	return true;
}

Result Node::Property::resolve(var& value) const
{
	if (kind == Integer && (!(value.isInt() || value.isInt64()) || (int64)value < minimum || (int64)value > maximum))
		return Result::fail(id + " expects an integer from " + String(minimum) + " to " + String(maximum));
	if (kind == Choice)
	{
		const int i = value.isString() ? Choices::index(choices, value.toString()) : -1;
		if (i < 0)
			return Result::fail("Invalid " + id + ": " + value.toString() + "; expected " + choices.joinIntoString(", "));
		value = choices[i];
	}
	return Result::ok();
}

String Node::Property::cppTypeFor(const String& name) const
{
	const int i = Choices::index(choices, name);
	return isPositiveAndBelow(i, cppTypes.size()) ? cppTypes[i] : String();
}

String Node::Property::nameForCppType(const String& type) const
{
	const int i = cppTypes.indexOf(type);
	return isPositiveAndBelow(i, choices.size()) ? choices[i] : String();
}

String Callback::name() const
{
	static const char* const names[] = { "prepare", "reset", "process", "processFrame", "handleHiseEvent",
	                                     "handleModulation", "setExternalData" };
	static_assert(std::size(names) == Count);
	return isPositiveAndBelow((int)id, (int)Count) ? String(names[id]) : String();
}

String Documentation::get(Kind kind, const String& id) const
{
	for (const auto& m : members)
		if (m.kind == kind && m.id == id)
			return m.details.isEmpty() ? m.text : m.text + "\n\n" + m.details;
	return {};
}

bool Documentation::empty() const
{
	return summary.isEmpty() && details.isEmpty() && returns.isEmpty() && related.isEmpty()
	    && members.empty() && tags.isEmpty() && notes.isEmpty() && examples.isEmpty();
}

Node Factory::declaration(const String& path)
{
	Node n;
	n.factoryPath = path;
	auto& facts = n.native;
	using Target = Node::Native::Target;
	using S = Node::Support;

	// Public factory constructors select these policies even when the headless leaf differs.
	if (path == "core.global_mod" || path == "core.matrix_mod" || path == "envelope.global_mod_gate")
		facts.fixedTarget = Target::GlobalModulator;
	else if (path == "core.pitch_mod" || path == "core.extra_mod" || path == "envelope.extra_mod_gate")
		facts.fixedTarget = Target::ExternalModulatorChain;
	else if (path == "math.neural")
		facts.fixedTarget = Target::NeuralNetwork;
	else if (path == "routing.global_cable")
	{
		facts.fixedTarget = Target::GlobalCable;
		// GlobalCableNode does not inherit the compiled global_cable's no_processing base.
		n.controlNode = S::Yes;
	}
	facts.needsModConfig = path == "core.global_mod" || path == "core.extra_mod";
	facts.ringBuffer = path == "core.ramp" || path == "core.clock_ramp";
	facts.routing = path == "routing.send" || path == "routing.receive";
	facts.publicMod = path == "routing.public_mod";
	facts.fixedParameters = path == "container.clone" || path == "container.branch" || path == "container.repitch"
		|| path == "container.dynamic_blocksize" || path == "container.oversample" || path == "container.oversample2x"
		|| path == "container.oversample4x" || path == "container.oversample8x" || path == "container.oversample16x";
	if (path == "control.clone_cable" || path == "control.clone_forward" || path == "control.clone_pack")
		n.cloneCable = S::Yes;
	facts.optionalSnex = path == "control.timer";
	if (facts.publicMod || path == "envelope.voice_manager" || path == "control.tempo_sync"
	    || path == "control.ppq" || path == "control.transport")
		n.outsideSignalPath = S::Yes;
	using Exclusion = Node::SnexExclusion;
	if (path == "analyse.specs" || path == "routing.global_receive" || path == "routing.global_send")
	{
		n.compilation = S::No;
		n.snexExclusion = path == "analyse.specs" ? Exclusion::DebugTool : Exclusion::HostSignal;
	}
	else if (path == "core.snex_osc" || path == "core.snex_node" || path == "core.snex_shaper")
		n.snexExclusion = Exclusion::LegacyHost;
	else if (path == "core.faust" || path == "math.neural")
		n.snexExclusion = Exclusion::ExternalDsp;

	// SN_EMPTY_MOD declares a callable stub and false normalization, not an unscaled output.
	if (path == "core.recorder" || path == "core.file_player" || path == "core.smoother"
	    || path == "core.stretch_player" || path == "filters.convolution" || path == "envelope.voice_manager"
	    || path == "envelope.silent_killer" || path == "envelope.flex_ahdsr" || path == "analyse.fft"
	    || path == "analyse.oscilloscope" || path == "analyse.goniometer")
		n.callbacks.push_back({ Callback::HandleModulation, Callback::Implementation::Empty });

	// templated_mode writes the namespace in GUI builds only. Do not query that shared registry.
	if (path == "control.xfader") facts.modeNamespace = "faders";
	else if (path == "control.converter") facts.modeNamespace = "conversion_logic";
	else if (path == "control.file_analyser") facts.modeNamespace = "file_analysers";
	else if (path == "control.clone_cable") facts.modeNamespace = "duplilogic";
	else if (path == "control.midi") facts.modeNamespace = "midi_logic";
	else if (path == "control.timer") facts.modeNamespace = "timer_logic";
	else if (path == "control.smoothed_parameter" || path == "control.smoothed_parameter_unscaled")
		facts.modeNamespace = "smoothers";
	facts.voiceTemplateArgument = facts.modeNamespace == "smoothers" || path == "control.midi"
		|| path == "control.timer" || path == "core.snex_osc" || path == "core.snex_shaper";
	return n;
}

void extraction::describeScaling(Node& n)
{
	// Keep source policy independent from explicit raw inputs. In particular minmax2norm has both
	// a raw Value and a normalized output, and minmax has no unscaled inputs at all.
	const auto& path = n.factoryPath;
	using S = Node::Support;
	const bool rawValue = path == "control.bang" || path == "control.change" || path == "control.delay_cable"
		|| path == "control.cable_expr" || path == "control.converter" || path == "control.unscaler"
		|| path == "control.locked_mod_unscaled" || path == "control.clone_forward"
		|| path == "control.smoothed_parameter_unscaled" || path == "control.pma_unscaled";
	if (rawValue || path == "control.input_toggle" || path == "control.minmax" || path == "control.file_analyser"
	    || path == "control.tempo_sync" || path == "control.blend" || path == "core.peak_unscaled")
		n.normalizedOutput = S::No;
	else if (path == "control.minmax2norm" || path == "control.bipolar" || path == "control.pma"
	         || path == "control.normaliser" || path == "control.random" || path == "control.cable_table"
	         || path == "control.cable_pack" || path == "control.smoothed_parameter" || path == "control.intensity"
	         || path == "control.logic_op" || path == "control.compare")
		n.normalizedOutput = S::Yes;
	else
		return;
	for (auto& p : n.parameters)
	{
		const auto id = p.info.getId();
		p.unscaled = ((rawValue || path == "control.minmax2norm") && id == "Value")
			|| (path == "control.pma_unscaled" && id == "Add")
			|| (path == "control.input_toggle" && (id == "Value1" || id == "Value2"));
	}
}

Result Node::validateModulationRemap(const modulation::ParameterProperties& declared,
                                     const modulation::ParameterProperties& dense) const
{
	const int count = declared.getNumUsed(INT_MAX);
	if (dense.getNumUsed(INT_MAX) != count)
		return Result::fail(factoryPath + ": modulation slot count changed");
	for (int i = 0; i < count; ++i)
	{
		const auto slot = (int8)i;
		const auto from = declared.getParameterIndex(slot);
		const auto to = dense.getParameterIndex(slot);
		if (from < 0 || !isPositiveAndBelow((int)to, (int)parameters.size())
		    || parameters[(size_t)to].info.index != from || dense.getModulationChainIndex(to) != slot
		    || declared.getParameterMode(from) != dense.getParameterMode(to)
		    || declared.isConnected(slot) != dense.isConnected(slot))
			return Result::fail(factoryPath + ": invalid modulation mapping for slot " + String(i));
	}
	return Result::ok();
}

Result Node::validateNativeSetters(const NativeNodeInfo& info) const
{
	if (info.parameters.size() != parameters.size())
		return Result::fail(factoryPath + ": native parameter count mismatch");
	StringArray labels;
	for (const auto& p : parameters)
	{
		const auto id = p.info.getId();
		if (id.isEmpty()) return Result::fail(factoryPath + ": missing parameter ID");
		const auto name = snex::Types::Helpers::getValidCppVariableName(id);
		const auto label = "set" + name.removeCharacters("& ") + "_vd";
		if (!labels.addIfNotAlreadyThere(label))
			return Result::fail(factoryPath + ": ambiguous native setter " + label);
	}
	for (const auto& binding : info.parameters)
	{
		// A sanitized alias is not proof of the original ID. Require an exact, unique match.
		const auto* p = findParameter(binding.name);
		const auto label = "set" + binding.name.removeCharacters("& ") + "_vd";
		if (!p || !labels.contains(label) || !binding.function || info.findFunction(label) != binding.function
		    || binding.index < 0 || p->info.index != binding.index)
			return Result::fail(factoryPath + ": unverified native setter " + binding.name);
		labels.removeString(label);
	}
	return Result::ok();
}

const Parameter* Node::findParameter(const String& id) const
{
	for (const auto& item : parameters)
		if (item.info.getId() == id)
			return &item;
	return nullptr;
}

const Node* Catalogue::find(const String& path) const
{
	auto it = nodes.find(path);
	return it == nodes.end() ? nullptr : &it->second;
}

const StringArray& unitNames()
{
	static const StringArray names{ "none", "norm", "hz", "ms", "seconds", "samples", "db", "gain", "percent",
	                                "pitch", "st", "cents", "midi", "midiNorm", "bpm", "pan", "tempo" };
	jassert(names.size() == (int)Unit::Count);
	return names;
}

String unitName(Unit unit) { return unitNames()[(int)unit]; }
Unit parseUnit(const String& name) { return (Unit)unitNames().indexOf(name); }

const Conversion* Node::conversion(const String& mode) const
{
	for (const auto& c : conversions) if (c.mode == mode) return &c;
	return nullptr;
}

const Conversion* Node::conversion(Unit input, Unit output) const
{
	for (const auto& c : conversions) if (c.input == input && c.output == output) return &c;
	return nullptr;
}

Result Catalogue::add(Node node)
{
#if HISE_INCLUDE_SCRIPTNODE_DOCS
	return add(std::move(node), docs::javadoc::getResource());
#else
	return addValidated(std::move(node));
#endif
}

#if HISE_INCLUDE_SCRIPTNODE_DOCS
Result Catalogue::add(Node node, const hise::javadoc::Resource& source)
{
	if (source.status().failed()) return source.status();
	using Help = hise::javadoc::Binding;
	auto& target = node.documentation;
	if (auto* doc = source.find("node", node.factoryPath))
	{
		Help help;
		help.apply(doc);
		if (target.summary.isEmpty()) target.summary = help.description;
		if (target.details.isEmpty()) target.details = help.details;
		if (target.returns.isEmpty()) target.returns = help.returns;
		for (const auto& member : help.members)
		{
			Documentation::Kind kind;
			if (member.kind == "param") kind = Documentation::ParameterHelp;
			else if (member.kind == "property") kind = Documentation::PropertyHelp;
			else if (member.kind == "callback") kind = Documentation::CallbackHelp;
			else if (member.kind == "output") kind = Documentation::OutputHelp;
			else return Result::fail(node.factoryPath + ": unknown @" + member.kind + " " + member.id);
			auto match = std::find_if(target.members.begin(), target.members.end(), [&](const auto& m)
			{
				return m.kind == kind && m.id == member.id;
			});
			if (match == target.members.end())
				target.members.push_back({ kind, member.id, member.description, member.details });
			else
			{
				if (match->text.isEmpty()) match->text = member.description;
				if (match->details.isEmpty()) match->details = member.details;
			}
		}
		help.notes.addArray(target.notes);
		help.examples.addArray(target.examples);
		target.notes = std::move(help.notes);
		target.examples = std::move(help.examples);
		for (auto tag : target.tags) help.tags.addIfNotAlreadyThere(tag);
		target.tags = help.tags;
		for (auto link : target.related) help.links.addIfNotAlreadyThere(link);
		target.related = help.links;
	}
	if (target.summary.isEmpty()) target.summary = node.fallbackSummary;
	return addValidated(std::move(node));
}

Result Catalogue::validateJavadocLinks(const hise::javadoc::Resource& source) const
{
	if (source.status().failed()) return source.status();
	for (const auto& entry : nodes)
		if (auto* doc = source.find("node", entry.first))
			for (auto link : doc->getSeeAlso())
				if (!find(link) && !source.containsTarget(link))
					return Result::fail(entry.first + ": unresolved @see " + link);
	return Result::ok();
}
#endif

Result Catalogue::addValidated(Node node)
{
	const auto path = node.factoryPath;
	if (path.isEmpty() || find(path))
		return Result::fail("Invalid or duplicate node path: " + path);
	using Target = Node::Native::Target;
	const auto target = node.native.fixedTarget;
	if (!isPositiveAndBelow((int)target, (int)Target::numRuntimeTargets)
	    || (node.native.needsModConfig && target != Target::GlobalModulator && target != Target::ExternalModulatorChain))
		return Result::fail(path + ": invalid runtime target configuration");
	if (auto r = node.configuration.validate(node.kind == Node::Wrapper); r.failed())
		return Result::fail(path + ": " + r.getErrorMessage());
	if (!isPositiveAndBelow((int)node.snexExclusion, (int)Node::SnexExclusion::ExternalDsp + 1))
		return Result::fail(path + ": invalid SNEX exclusion");
	using Strategy = Node::SnexImplementation;
	if (!isPositiveAndBelow((int)node.snexImplementation, (int)Strategy::Custom + 1)
	    || (node.snexExclusion != Node::SnexExclusion::None && node.snexImplementation != Strategy::Unassigned))
		return Result::fail(path + ": invalid SNEX implementation");
	using V = Node::VoicePolicy;
	if (!isPositiveAndBelow((int)node.voicePolicy, (int)V::Illegal + 1) || node.fixedChannels < 0
	    || (node.voicePolicy != V::Unknown && (node.voicePolicy == V::Illegal) != node.illegalPoly))
		return Result::fail(path + ": inconsistent native registration");
	StringArray ids;
	int previousIndex = -1;
	for (const auto& p : node.parameters)
	{
		auto id = p.info.getId();
		if (id.isEmpty() || ids.contains(id))
			return Result::fail(path + ".parameters: invalid or duplicate ID " + id);
		// A manually bound parameter (e.g. voice_manager) may have no declared index.
		// Preserve -1, never substitute its position or infer a numeric setter from it.
		if (p.info.index < previousIndex || (p.info.index >= 0 && p.info.index == previousIndex))
			return Result::fail(path + ".parameters: invalid or unordered declared index for " + id);
		previousIndex = p.info.index;
		ids.add(id);
	}
	StringArray group;
	for (const auto& id : node.unitGroup)
		if (!ids.contains(id) || !group.addIfNotAlreadyThere(id)) return Result::fail(path + ": invalid unit group");
	if (node.forwardUnit && (group.isEmpty() || node.outputUnit != Unit::None))
		return Result::fail(path + ": invalid unit forwarding");
	if (!node.conversions.empty())
	{
		const auto* mode = node.findProperty("Mode");
		if (!mode || mode->choices.size() != (int)node.conversions.size())
			return Result::fail(path + ": incomplete mode signatures");
		for (const auto& c : node.conversions)
			if (!mode->choices.contains(c.mode) || node.conversion(c.mode) != &c || node.conversion(c.input, c.output) != &c)
				return Result::fail(path + ": invalid conversion " + c.mode);
	}
	StringArray outputs;
	for (const auto& label : node.outputNames)
		if (!node.modulationOutput || label.isEmpty() || !outputs.addIfNotAlreadyThere(label))
			return Result::fail(path + ": invalid modulation output " + label);
	for (const auto& slot : node.externalSlots)
	{
		bool known = false;
		snex::ExternalData::forEachType([&](auto type)
		{
			known |= snex::ExternalData::getDataTypeName(type, true) == slot.first;
		});
		if (!known || slot.second <= 0) return Result::fail(path + ": invalid external slots for " + slot.first);
	}
	Array<int> callbacks;
	for (auto& c : node.callbacks)
	{
		if (!isPositiveAndBelow((int)c.id, (int)Callback::Count) || callbacks.contains(c.id))
			return Result::fail(path + ".callbacks: invalid ID " + String((int)c.id));
		if (!isPositiveAndBelow((int)c.implementation, (int)Callback::Implementation::Active + 1))
			return Result::fail(path + ": invalid callback implementation");
		callbacks.add(c.id);
	}
	auto usable = [&](Callback::Id id)
	{
		for (const auto& c : node.callbacks)
			if (c.id == id) return c.implementation != Callback::Implementation::Empty;
		return false;
	};
	if (node.processesAudio == Node::Support::Yes && !usable(Callback::Process) && !usable(Callback::ProcessFrame))
		return Result::fail(path + ": missing or empty audio processing callback");
	if (node.processesEvents == Node::Support::Yes && !usable(Callback::HandleHiseEvent))
		return Result::fail(path + ": missing or empty event callback");
	if (node.needsModulationWrapper && node.hasCallback(Callback::HandleModulation)
	    && !usable(Callback::HandleModulation))
		return Result::fail(path + ": empty modulation handler cannot supply a modulation wrapper");
	const auto& os = node.oversampling;
	if (os.enabled() || os.xmlParameter.isNotEmpty() || !os.fixedFactories.isEmpty())
	{
		const auto* factor = node.findParameter("Factor");
		if (node.kind != Node::Wrapper || !os.enabled() || os.xmlParameter.isEmpty() || !factor
		    || !factor->hasIndexedChoices() || factor->info.defaultValue != 1 || os.fixedFactories.isEmpty()
		    || os.fixedFactories.size() > 30 || factor->names.size() != os.fixedFactories.size() + 1)
			return Result::fail(path + ": invalid oversampling mapping");
		StringArray paths{ os.dynamicFactory };
		for (const auto& factory : os.fixedFactories)
			if (factory.isEmpty() || !paths.addIfNotAlreadyThere(factory))
				return Result::fail(path + ": duplicate or empty oversampling factory");
	}
	StringArray properties, annotations;
	for (const auto& p : node.properties)
	{
		if (p.id.isEmpty() || !properties.addIfNotAlreadyThere(p.id) || ids.contains(p.id))
			return Result::fail(path + ": invalid or duplicate property " + p.id);
		auto value = p.defaultValue;
		const bool hasChoices = !p.choices.isEmpty();
		if (p.resolve(value).failed() || value != p.defaultValue || (p.kind == Node::Property::Choice) != hasChoices)
			return Result::fail(path + ": invalid property definition " + p.id);
		if (p.id == "Mode" && node.native.modeNamespace.isNotEmpty())
			for (const auto& type : p.cppTypes)
				if (type.upToLastOccurrenceOf("::", false, false) != node.native.modeNamespace)
					return Result::fail(path + ": inconsistent mode namespace for " + type);
		if (!p.cppTypes.isEmpty() && p.cppTypes.size() != p.choices.size())
			return Result::fail(path + ": incomplete template mapping for " + p.id);
		for (const auto* list : { &p.choices, &p.cppTypes })
			for (int i = 0; i < list->size(); ++i)
				if ((*list)[i].isEmpty() || list->indexOf((*list)[i]) != i)
					return Result::fail(path + ": invalid or duplicate choice for " + p.id);
	}
	if (node.outputCountProperty.isNotEmpty())
	{
		const auto* p = node.findProperty(node.outputCountProperty);
		if (!node.modulationOutput || !node.outputNames.isEmpty() || !p || p->kind != Node::Property::Integer
		    || p->minimum < 0) return Result::fail(path + ": invalid output count property " + node.outputCountProperty);
	}
	for (const auto& m : node.documentation.members)
	{
		bool known = false;
		switch (m.kind)
		{
		case Documentation::ParameterHelp: known = ids.contains(m.id); break;
		case Documentation::OutputHelp: known = outputs.contains(m.id); break;
		case Documentation::PropertyHelp: known = properties.contains(m.id); break;
		case Documentation::CallbackHelp:
			for (auto c : node.callbacks) if (c.name() == m.id) known = true;
			break;
		}
		if (!known || m.text.trim().isEmpty()) return Result::fail(path + ": invalid documentation for " + m.id);
		if (!annotations.addIfNotAlreadyThere(String((int)m.kind) + ":" + m.id))
			return Result::fail(path + ": duplicate documentation for " + m.id);
	}
	nodes.emplace(path, std::move(node));
	return Result::ok();
}

const Node::Property* Node::findProperty(const String& id) const
{
	for (const auto& p : properties) if (p.id == id) return &p;
	return nullptr;
}

StringArray Node::propertyIds() const
{
	StringArray result;
	for (const auto& p : properties) result.add(p.id);
	return result;
}

StringArray Node::propertyValues(const String& id) const
{
	if (auto p = findProperty(id)) return p->choices;
	return {};
}

/** Local value builder. Never keep a reference into a growing collection of registrations. */
struct NodeBuilder
{
	explicit NodeBuilder(Node value) : node(std::move(value)) {}

	NodeBuilder& native(const String& library, int channels)
	{
		auto& c = node.configuration;
		c.cpp.type = node.factoryPath.replace(".", "::");
		c.snex = c.cpp;
		node.snexInclude = library;
		node.snexChannels = channels;
		return *this;
	}

	NodeBuilder& callbacks(std::initializer_list<Callback::Id> ids)
	{
		for (auto id : ids) node.callbacks.push_back({ id });
		return *this;
	}

	// Only for verified empty implementations, including inherited NodeBase handlers.
	static void emptyEventHandler(Node& n)
	{
		n.processesEvents = Node::Support::No;
		n.callbacks.push_back({ Callback::HandleHiseEvent, Callback::Implementation::Empty });
	}

	static void offlineControl(Node& n)
	{
		n.controlNode = n.outsideSignalPath = Node::Support::Yes;
		n.processesAudio = n.processesEvents = Node::Support::No;
		n.modulationOutput = true;
	}

	NodeBuilder& switchOutputs(const String& id, int minimum, int maximum, int initial)
	{
		node.properties.push_back({ id, Node::Property::Integer, initial, minimum, maximum });
		node.outputCountProperty = id;
		node.modulationOutput = true;
		return *this;
	}

	NodeBuilder& modeProperty(const String& id, const StringArray& choices, const String& initial)
	{
		Node::Property p{ id, Node::Property::Choice, initial };
		p.choices = choices;
		// Match ValueTreeBuilder::addOptionalModeTemplate without depending on the exporter.
		for (const auto& name : choices)
		{
			auto type = name.toLowerCase().replaceCharacter(' ', '_');
			if (type == "switch") type = "switcher";
			p.cppTypes.add(node.native.modeNamespace + "::" + type);
		}
		node.properties.push_back(std::move(p));
		return *this;
	}

	Node build() { return std::move(node); }

private:
	Node node;
};

static void describeUnits(Node& n)
{
	using U = Unit;
	using P = parameter::pod;
	const auto& path = n.factoryPath;
	for (auto& p : n.parameters)
	{
		switch (p.info.textConverter)
		{
		case P::Frequency: p.unit = U::Hz; break;
		case P::Time: p.unit = U::Ms; break;
		case P::TempoSync: p.unit = U::Tempo; break;
		case P::Decibel: p.unit = U::Db; break;
		case P::NormalizedPercentage: p.unit = U::Percent; break;
		case P::Pan: p.unit = U::Pan; break;
		case P::Semitones: p.unit = U::St; break;
		default: break;
		}
		const auto id = p.info.getId();
		if (path == "core.fix_delay" && id == "FadeTime") p.unit = U::Samples;
		if (path == "core.oscillator" && id == "Gain") p.unit = U::Gain;
		if ((path == "core.oscillator" && id == "Freq Ratio") || (path == "core.file_player" && id == "FreqRatio"))
			p.unit = U::Pitch;
		if (path.startsWith("filters.") && id == "Smoothing") p.unit = U::Seconds;
		if ((path == "jdsp.jlinkwitzriley" || path == "core.fm") && id == "Frequency") p.unit = U::Hz;
		if (path == "jdsp.jpanner" && id == "Pan") p.unit = U::Pan;
		if (path == "core.granulator" && id == "Pitch") p.unit = U::Pitch;
		if ((path == "core.phasor" || path == "core.phasor_fm") && id == "Freq Ratio") p.unit = U::Pitch;
		if ((path == "control.ppq" || path == "control.tempo_sync" || path == "core.clock_ramp") && id == "Tempo")
			p.unit = U::Tempo;
		if (id == "Value" && (path == "control.minmax" || path == "control.bipolar" || path == "control.xfader"
		    || path == "control.cable_table" || path == "control.cable_pack" || path == "control.smoothed_parameter"))
			p.unit = U::Norm;
	}
	if (path == "math.expr" || path == "control.cable_expr") n.compilation = Node::Support::Yes;
	if (n.normalizedOutput == Node::Support::Yes) n.outputUnit = U::Norm;
	if (path == "control.pma_unscaled") n.unitGroup = StringArray{ "Value", "Add" };
	if (path == "control.cable_expr" || path == "control.unscaler" || path == "control.bang")
		n.unitGroup = StringArray{ "Value" };
	if (path == "control.input_toggle") n.unitGroup = StringArray{ "Value1", "Value2" };
	if (path == "control.minmax") n.unitGroup = StringArray{ "Minimum", "Maximum" };
	if (path == "control.minmax2norm") n.unitGroup = StringArray{ "Value", "Minimum", "Maximum" };
	n.forwardUnit = !n.unitGroup.isEmpty() && n.outputUnit == U::None;
	if (path == "control.converter")
		n.conversions = {
			{ "Ms2Freq", U::Ms, U::Hz }, { "Freq2Ms", U::Hz, U::Ms }, { "Freq2Samples", U::Hz, U::Samples },
			{ "Ms2Samples", U::Ms, U::Samples }, { "Samples2Ms", U::Samples, U::Ms }, { "Ms2BPM", U::Ms, U::Bpm },
			{ "Pitch2St", U::Pitch, U::St }, { "St2Pitch", U::St, U::Pitch }, { "Pitch2Cent", U::Pitch, U::Cents },
			{ "Cent2Pitch", U::Cents, U::Pitch }, { "Midi2Freq", U::MidiNorm, U::Hz }, { "Freq2Norm", U::Hz, U::Norm },
			{ "Gain2dB", U::Gain, U::Db }, { "db2Gain", U::Db, U::Gain }
		};
}

Result Catalogue::createBuiltin(Catalogue& output)
{
	Catalogue catalogue;
	std::vector<Node> pilot;
	auto leaf = [&](const String& library, Node n) -> Node&
	{
		pilot.push_back(NodeBuilder(std::move(n)).native(library, Node::Mono | Node::Stereo).build());
		return pilot.back();
	};

	if (auto r = catalogue.addFx(); r.failed()) return r;
	if (auto r = catalogue.addMath(); r.failed()) return r;
	if (auto r = catalogue.addProcessors(); r.failed()) return r;
	auto& delay = leaf("core", Factory{"core"}.registeredNode<core::fix_delay>());
	NodeBuilder::emptyEventHandler(delay);
	delay.callbacks.push_back({ Callback::Reset, Callback::Implementation::Active });
	using FilePlayer = core::file_player<1>;
	using Audio = data::external::audiofile<0>;
	auto& player = leaf("core", Factory{"core"}.registeredNode<wrap::data<FilePlayer, Audio>,
		wrap::data<core::file_player<NUM_POLYPHONIC_VOICES>, Audio>>());
	player.snexChannels = Node::Stereo;
	player.processesEvents = Node::Support::Yes;
	player.callbacks.push_back({ Callback::Reset, Callback::Implementation::Active });
	player.callbacks.push_back({ Callback::HandleHiseEvent, Callback::Implementation::Active });
	for (auto n : { Factory{"core"}.registeredNode<core::mono2stereo>(),
	                Factory{"routing"}.registeredNode<routing::ms_encode>(),
	                Factory{"routing"}.registeredNode<routing::ms_decode>() })
	{
		const auto library = n.factoryPath.upToFirstOccurrenceOf(".", false, false);
		NodeBuilder::emptyEventHandler(n);
		pilot.push_back(NodeBuilder(std::move(n)).native(library, Node::Stereo).build());
	}

	auto networkNode = [&](const String& path) -> Node&
	{
		pilot.push_back(Factory::declaration(path));
		return pilot.back();
	};
	auto input = [](Node& n, const String& id, InvertableParameterRange range, float initial) -> Parameter&
	{
		n.parameters.emplace_back();
		auto& info = n.parameters.back().info;
		info.setId(id);
		info.index = (int)n.parameters.size() - 1;
		info.setRange(range);
		info.defaultValue = initial;
		info.ok = true;
		return n.parameters.back();
	};
	// FXNodes.h: the compiler does not link time_stretcher and pitch_shift::processFrame asserts.
	auto& pitch = networkNode("fx.pitch_shift");
	pitch.voicePolicy = Node::VoicePolicy::Separate;
	pitch.processesEvents = Node::Support::No;
	pitch.callbacks = { { Callback::Prepare }, { Callback::Reset }, { Callback::Process },
	                    { Callback::HandleHiseEvent, Callback::Implementation::Empty } };
	InvertableParameterRange ratio{ 0.25, 4.0 };
	ratio.setSkewForCentre(1.0);
	input(pitch, "FreqRatio", ratio, 1).unit = Unit::Pitch;

	// StretchNode.h constructs a prewarm pool item even before prepare. Keep the tool headless.
	auto& stretch = networkNode("core.stretch_player");
	stretch.voicePolicy = Node::VoicePolicy::Separate;
	NodeBuilder::emptyEventHandler(stretch);
	stretch.externalSlots["AudioFiles"] = 1;
	stretch.callbacks.push_back({ Callback::Reset, Callback::Implementation::Active });
	const StringArray offOn{ "Off", "On" };
	input(stretch, "Gate", { 0, 1, 1 }, 1).names = offOn;
	InvertableParameterRange timeRatio{ 0.5, 2.0 };
	timeRatio.setSkewForCentre(1.0);
	input(stretch, "TimeRatio", timeRatio, 1);
	input(stretch, "Pitch", { -12, 12 }, 0).unit = Unit::St;
	input(stretch, "Enable", { 0, 1, 1 }, 1).names = offOn;
	input(stretch, "ClockSync", { 0, 1, 1 }, 0).names = offOn;
	input(stretch, "Prewarm", { 0, 1, 1 }, 0).names = offOn;
	if (auto r = catalogue.addSources(); r.failed()) return r;
	using P = parameter::empty;
	constexpr int voices = NUM_POLYPHONIC_VOICES;
	for (auto n : { Factory{"control"}.registeredNode<control::bipolar<1, P>, control::bipolar<voices, P>>(),
	                Factory{"control"}.registeredNode<control::pma<1, P>, control::pma<voices, P>>(),
	                Factory{"control"}.registeredNode<control::pma_unscaled<1, P>, control::pma_unscaled<voices, P>>(),
	                Factory{"control"}.registeredNode<control::minmax<1, P>, control::minmax<voices, P>>(),
	                Factory{"control"}.registeredNode<control::minmax2norm<1, P>, control::minmax2norm<voices, P>>(),
	                Factory{"control"}.registeredNode<control::normaliser<P>>(),
	                Factory{"control"}.registeredNode<control::unscaler<P>>(),
	                Factory{"control"}.registeredNode<control::random<P>>() })
	{
		NodeBuilder::offlineControl(n);
		pilot.push_back(std::move(n));
	}
	{
		const auto modes = conversion_logic::dynamic::getConverterNames();
		using Converter = control::converter<parameter::empty, conversion_logic::ms2freq>;
		auto converter = Factory{"control"}.registeredNode<Converter>();
		NodeBuilder::offlineControl(converter);
		pilot.push_back(NodeBuilder(std::move(converter))
			.modeProperty("Mode", modes, modes[0]).build());
	}
	if (auto r = catalogue.addEnvelope(); r.failed()) return r;
	pilot.push_back(Factory{"envelope"}.registeredNode<envelope::voice_manager>());
	NodeBuilder::emptyEventHandler(pilot.back());
	// Keep native factory identities even when there is no corresponding SNEX target.
	using Voice = Node::VoicePolicy;
	networkNode("core.snex_osc").voicePolicy = Voice::Separate;
	networkNode("core.snex_node").voicePolicy = Voice::MonoFallback;
	networkNode("core.snex_shaper").voicePolicy = Voice::MonoFallback;
	networkNode("math.neural").voicePolicy = Voice::Separate;
#if HISE_INCLUDE_FAUST_JIT
	networkNode("core.faust").voicePolicy = Voice::Separate;
#else
	networkNode("core.faust").voicePolicy = Voice::MonoFallback;
#endif

	// CloneNode::createInternalParameterList. No serial composition is implied by its Serial mode.
	auto& clone = networkNode("container.clone");
	clone.kind = Node::Container;
	clone.voicePolicy = Node::VoicePolicy::MonoFallback;
	clone.callbacks = { { Callback::Process }, { Callback::ProcessFrame }, { Callback::Prepare }, { Callback::Reset },
	                    { Callback::HandleHiseEvent } };
	input(clone, "NumClones", { 1, 16, 1 }, 1);
	input(clone, "SplitSignal", { 0, 2, 1 }, 2).names = { "Serial", "Parallel", "Copy" };
	auto& branch = networkNode("container.branch");
	branch.kind = Node::Container;
	branch.composition.base = ContainerComposition::Branch;
	branch.callbacks = { { Callback::Process, Callback::Implementation::Active },
	                     { Callback::HandleHiseEvent, Callback::Implementation::Active } };
	branch.voicePolicy = Node::VoicePolicy::MonoFallback;
	input(branch, "Index", { 0, 10, 1 }, 0);
	auto& send = networkNode("routing.send");
	send.voicePolicy = Node::VoicePolicy::Separate;
	NodeBuilder::emptyEventHandler(send);
	send.callbacks.push_back({ Callback::Reset, Callback::Implementation::Active });
	auto& matrix = networkNode("routing.matrix");
	matrix.voicePolicy = Node::VoicePolicy::MonoFallback;
	NodeBuilder::emptyEventHandler(matrix);
	matrix.properties = { { "EmbeddedData" } };
	for (auto id : { "global_send", "global_receive", "global_cable" })
	{
		auto& n = networkNode(String("routing.") + id);
		if (n.factoryPath == "routing.global_receive")
		{
			n.voicePolicy = Node::VoicePolicy::Separate;
			n.processesEvents = Node::Support::Yes;
			n.callbacks.push_back({ Callback::HandleHiseEvent, Callback::Implementation::Active });
		}
		else
		{
			n.voicePolicy = Node::VoicePolicy::MonoFallback;
			NodeBuilder::emptyEventHandler(n);
		}
		n.properties = { { "Connection" } };
		n.modulationOutput = n.factoryPath == "routing.global_cable";
		input(n, "Value", { 0, 1 }, 1).info.index = -1;
	}
	for (auto id : { "local_cable", "local_cable_unscaled" })
	{
		auto& n = networkNode(String("routing.") + id);
		n.voicePolicy = Node::VoicePolicy::MonoFallback;
		n.properties = { { "LocalId" } };
		NodeBuilder::offlineControl(n);
		const bool raw = n.factoryPath.endsWith("_unscaled");
		n.normalizedOutput = raw ? Node::Support::No : Node::Support::Yes;
		input(n, "Value", { 0, 1 }, 0).unscaled = raw;
	}
	auto& receive = networkNode("routing.receive");
	receive.voicePolicy = Node::VoicePolicy::Separate;
	NodeBuilder::emptyEventHandler(receive);
	receive.callbacks.push_back({ Callback::Reset, Callback::Implementation::Active });
	input(receive, "Feedback", { 0, 1 }, 0).info.textConverter =
		parameter::pod::NormalizedPercentage;
	if (auto r = catalogue.addControl(); r.failed()) return r;
	// The dynamic timer's custom parameter receiver is supplied by the backend, not timer_logic::ping.
	auto& timer = networkNode("control.timer");
	timer.voicePolicy = Node::VoicePolicy::Separate;
	timer.modulationOutput = timer.needsModulationWrapper = true;
	timer.normalizedOutput = Node::Support::Yes;
	timer.callbacks = { { Callback::Reset, Callback::Implementation::Active },
	                    { Callback::Process, Callback::Implementation::Active },
	                    { Callback::ProcessFrame, Callback::Implementation::Active } };
	NodeBuilder::emptyEventHandler(timer);
	input(timer, "Active", { 0, 1, 1 }, 1).names = offOn;
	input(timer, "Interval", { 0, 2000, 0.1 }, 500).info.textConverter = parameter::pod::Time;
	Node::Property timerMode{ "Mode", Node::Property::Choice, "Ping" };
	timerMode.choices = StringArray{ "Ping", "Toggle", "Random", "Custom" };
	timer.properties.push_back(timerMode);
	// Clone listeners are owned by the live network. These are parameter ranges, not clone capacities.
	for (auto id : { "clone_cable", "clone_forward", "clone_pack" })
	{
		auto& n = networkNode(String("control.") + id);
		n.voicePolicy = Node::VoicePolicy::MonoFallback;
		NodeBuilder::offlineControl(n);
		input(n, "NumClones", { 1, 16, 1 }, 1);
		input(n, "Value", { 0, 1 }, n.factoryPath == "control.clone_pack" ? 1 : 0);
		if (n.factoryPath == "control.clone_pack")
		{
			n.externalSlots["SliderPacks"] = 1;
			n.callbacks.push_back({ Callback::SetExternalData, Callback::Implementation::Active });
		}
		if (n.factoryPath == "control.clone_cable")
		{
			n.processesEvents = Node::Support::Unknown;
			input(n, "Gamma", { 0, 1 }, 0);
			Node::Property mode{ "Mode", Node::Property::Choice, "Spread" };
			mode.choices = StringArray{ "Spread", "Scale", "Harmonics", "Random", "Triangle", "Fixed",
			                            "Nyquist", "Ducker", "Toggle" };
			n.properties.push_back(mode);
		}
		extraction::describeScaling(n);
	}
	for (auto id : { "cable_expr", "cable_table", "cable_pack", "bang" })
	{
		auto& n = networkNode(String("control.") + id);
		n.voicePolicy = n.factoryPath == "control.bang" ? Node::VoicePolicy::Separate : Node::VoicePolicy::MonoFallback;
		NodeBuilder::offlineControl(n);
		input(n, "Value", { 0, 1 }, 0);
		if (n.factoryPath == "control.cable_expr")
			n.properties = { { "Code" }, { "Debug" } };
		if (n.factoryPath == "control.cable_table" || n.factoryPath == "control.cable_pack")
		{
			n.externalSlots[n.factoryPath == "control.cable_table" ? "Tables" : "SliderPacks"] = 1;
			n.callbacks.push_back({ Callback::SetExternalData, Callback::Implementation::Active });
		}
		if (n.factoryPath == "control.bang")
			input(n, "Bang", { 0, 1, 1 }, 0);
		extraction::describeScaling(n);
	}
	auto& expression = networkNode("math.expr");
	expression.voicePolicy = Node::VoicePolicy::Separate;
	NodeBuilder::emptyEventHandler(expression);
	expression.properties = { { "Code" }, { "Debug" } };
	input(expression, "Value", { 0, 1 }, 1);
	// These implementations only process channel zero, including the frame path.
	using Osc = core::oscillator<NUM_POLYPHONIC_VOICES>;
	using Phasor = core::phasor<NUM_POLYPHONIC_VOICES>;
	using FM = core::phasor_fm<NUM_POLYPHONIC_VOICES>;
	using Smoother = core::smoother<NUM_POLYPHONIC_VOICES>;
	for (auto n : { Factory{"core"}.registeredNode<core::oscillator<1>, Osc>(),
	                Factory{"core"}.registeredNode<core::phasor<1>, Phasor>(),
	                Factory{"core"}.registeredNode<core::phasor_fm<1>, FM>(),
	                Factory{"core"}.registeredNode<core::smoother<1>, Smoother>() })
	{
		n.processesEvents = Node::Support::Yes;
		n.callbacks.push_back({ Callback::HandleHiseEvent, Callback::Implementation::Active });
		n.callbacks.push_back({ Callback::Reset, Callback::Implementation::Active });
		pilot.push_back(NodeBuilder(std::move(n)).native("core", Node::Mono).build());
	}
	using PolyGain = core::gain<NUM_POLYPHONIC_VOICES>;
	auto& gain = leaf("core", Factory{"core"}.registeredNode<core::gain<1>, PolyGain>());
	gain.snexChannels |= Node::Dynamic;
	NodeBuilder::emptyEventHandler(gain);
	gain.callbacks.push_back({ Callback::Reset, Callback::Implementation::Active });
	auto& peak = leaf("core", Factory{"core"}.registeredNode<core::peak>());
	peak.modulationOutput = peak.needsModulationWrapper = true;
	peak.normalizedOutput = Node::Support::Yes;
	peak.externalSlots["DisplayBuffers"] = 1;
	const std::initializer_list<Callback> peakCallbacks = {
		{ Callback::Reset, Callback::Implementation::Active },
		{ Callback::HandleModulation, Callback::Implementation::Active }
	};
	peak.callbacks = peakCallbacks;
	NodeBuilder::emptyEventHandler(peak);
	auto& rawPeak = leaf("core", Factory{"core"}.registeredNode<core::peak_unscaled>());
	rawPeak.modulationOutput = rawPeak.needsModulationWrapper = true;
	rawPeak.normalizedOutput = Node::Support::No;
	rawPeak.externalSlots["DisplayBuffers"] = 1;
	rawPeak.callbacks = peakCallbacks;
	NodeBuilder::emptyEventHandler(rawPeak);

	using PolyToggle = control::input_toggle<NUM_POLYPHONIC_VOICES, parameter::empty>;
	auto toggle = Factory{"control"}.registeredNode<control::input_toggle<1, parameter::empty>, PolyToggle>();
	NodeBuilder::offlineControl(toggle);
	// No standalone target binding: this control node also requires a parameter class.
	pilot.push_back(std::move(toggle));

	container_mapping::append(pilot, input);
	for (const auto& descriptor : wrapper_signatures::all)
	{
		using Kind = WrapperDescriptor::Kind;
		auto& n = pilot.emplace_back();
		n.kind = Node::Wrapper;
		auto& c = n.configuration;
		c.cpp.type = descriptor.type;
		n.factoryPath = c.cpp.type.replace("::", ".");
		c.cpp.childIndex = descriptor.childIndex();
		c.cpp.access = descriptor.access == WrapperDescriptor::Access::Self
			? TargetBinding::GetSelf : TargetBinding::ForwardToChild;
		int index = 0;
		for (const auto& slot : descriptor.slots)
		{
			if (slot.kind == Kind::End) break;
			const int position = index++;
			if (slot.kind == Kind::Child) continue;
			// Preserve the original public pilot key independently of SNEX's template spelling.
			Identifier key(n.factoryPath == "wrap.fix" ? "channelCount" : slot.name);
			auto kind = slot.kind == Kind::Integer ? ConfigurationArgument::Integer : ConfigurationArgument::Type;
			c.arguments.push_back({ key, kind, {}, slot.nativeDefault != nullptr });
			c.cpp.arguments.push_back({ key, ConfigurationLayer::TemplateParameter, position });
		}
		if (descriptor.registeredInSnex)
		{
			c.snex = c.cpp;
			for (auto& binding : c.snex.arguments)
				binding.requiredOnTarget = descriptor.slots[binding.index].nativeDefault != nullptr;
		}
		if (n.factoryPath != "wrap.oversample") continue;
		n.polyphonic = Node::Support::No;
		auto& os = n.oversampling;
		// Retain the v4 wire fields for compatibility. Graph factory selection uses composition, not array order.
		for (const auto& physical : pilot)
		{
			const auto& mapping = physical.composition;
			if (mapping.wrapper != n.factoryPath) continue;
			if ((int)mapping.value == 0) os.dynamicFactory = physical.factoryPath;
			else os.fixedFactories.add(physical.factoryPath);
		}
		os.xmlParameter = "Oversampling";
		constexpr int limit = wrap::oversample_base::MaxOversamplingExponent;
		static_assert(limit == 4, "Check registered fixed oversampling factories");
		auto& factor = input(n, "Factor", { 0, limit, 1 }, 1);
		factor.names.add("None");
		for (int i = 1; i <= limit; ++i)
		{
			auto label = String(1 << i) + "x";
			factor.names.add(label);
		}
		input(n, "FilterType", { 0, 1, 1 }, 0).names = StringArray{ "Polyphase", "FIR" };
	}
	Node chain;
	chain.factoryPath = "container.chain";
	chain.kind = Node::Container;
	chain.composition.base = ContainerComposition::Serial;
	chain.callbacks = { { Callback::Process, Callback::Implementation::Active } };
	chain.voicePolicy = Node::VoicePolicy::MonoFallback;
	chain.configuration.cpp.type = chain.configuration.snex.type = "container::chain";
	chain.parameterPrefix = "parameter::empty";
	pilot.push_back(std::move(chain));

	for (auto& n : pilot)
	{
		if (auto r = catalogue.add(std::move(n)); r.failed())
			return r;
	}
#if HISE_INCLUDE_SCRIPTNODE_DOCS
	if (auto r = catalogue.validateJavadocLinks(docs::javadoc::getResource()); r.failed()) return r;
#endif
	if (auto r = catalogue.validateCompositions(); r.failed()) return r;
	for (auto& entry : catalogue.nodes) describeUnits(entry.second);
	if (auto r = catalogue.assignSnexImplementations(); r.failed()) return r;
	output = std::move(catalogue);
	return Result::ok();
}
}
