namespace scriptnode::metadata
{
namespace catalogue_json
{
using V = hise::ValidatedJSON;
using K = V::MetadataItem::Key;
static constexpr int kVersion = 4;

static V field(V& parent, const char* id, const char* type, bool optional = false)
{
	return parent.addProperty({ { K::id, id }, { K::type, type }, { K::optional, optional } });
}

static V list(V& parent, const char* id)
{
	auto items = field(parent, id, "Array[JSON]", true);
	return field(items, "item", "JSON");
}

static V makeSchema()
{
	V root({ { K::id, "catalogue" }, { K::type, "JSON" } });
	field(root, "schemaVersion", "int");
	auto n = list(root, "nodes");
	field(n, "factoryPath", "String");
	auto composition = field(n, "composition", "JSON", true);
	field(composition, "base", "int");
	field(composition, "wrapper", "String");
	field(composition, "source", "int");
	field(composition, "argument", "String");
	field(composition, "value", "int|String", true);
	auto native = field(n, "native", "JSON", true);
	field(native, "fixedTarget", "int");
	field(native, "modeNamespace", "String");
	field(native, "fixedParameters", "int");
	for (auto id : { "needsModConfig", "voiceTemplateArgument", "optionalSnex", "routing", "publicMod", "ringBuffer" })
		field(native, id, "int");
	for (auto id : { "voicePolicy", "fixedChannels", "hasTail", "suspendedOnSilence", "cloneCable" })
		field(n, id, "int", true);
	auto properties = list(n, "properties");
	field(properties, "id", "String");
	field(n, "outputCountProperty", "String", true);
	field(n, "normalizedOutput", "int");
	const auto units = "enum:" + unitNames().joinIntoString(",");
	field(n, "outputUnit", units.toRawUTF8());
	field(n, "forwardUnit", "int");
	field(n, "compilation", "enum:either,forbidden,required");
	field(n, "snexExclusion", "int", true);
	field(n, "snexImplementation", "int", true);
	field(n, "needsMidiParent", "int");
	field(n, "unitGroup", "Array[String]", true);
	auto conversions = list(n, "conversions");
	field(conversions, "mode", "String");
	field(conversions, "input", units.toRawUTF8());
	field(conversions, "output", units.toRawUTF8());
	field(n, "dynamicFactory", "String", true);
	field(n, "xmlFactorParameter", "String", true);
	field(n, "fixedFactories", "Array[String]", true);
	for (auto id : { "controlNode", "polyphonic", "processesAudio", "processesEvents", "outsideSignalPath" })
		field(n, id, "int");
	for (auto id : { "kind", "minimum", "maximum" }) field(properties, id, "int", true);
	field(properties, "defaultValue", "int|String", true);
	field(properties, "choices", "Array[String]", true);
	field(properties, "cppTypes", "Array[String]", true);
	auto help = field(n, "documentation", "JSON", true);
	for (auto id : { "summary", "details", "returns" }) field(help, id, "String");
	field(help, "tags", "Array[String]", true);
	auto notes = list(help, "admonitions");
	field(notes, "kind", "enum:hint,warning");
	field(notes, "title", "String");
	field(notes, "body", "String");
	auto examples = list(help, "examples");
	field(examples, "language", "String");
	field(examples, "code", "String");
	field(help, "related", "Array[String]", true);
	auto members = list(help, "members");
	field(members, "kind", "int");
	field(members, "id", "String");
	field(members, "text", "String");
	field(members, "details", "String");
	field(n, "kind", "int");
	field(n, "snexChannels", "int");
	field(n, "snexInclude", "String");
	field(n, "parameterPrefix", "String");
	field(n, "outputNames", "Array[String]", true);
	for (auto id : { "modulationOutput", "needsModulationWrapper", "illegalPoly" })
		field(n, id, "int");
	auto slots = list(n, "externalSlots");
	field(slots, "name", "String");
	field(slots, "count", "int");
	auto p = list(n, "parameters");
	field(p, "unit", units.toRawUTF8());
	for (auto id : { "id", "page", "group" }) field(p, id, "String");
	for (auto id : { "index", "inverted", "converter", "unscaled", "ok" }) field(p, id, "int");
	for (auto id : { "min", "max", "step", "skew", "defaultValue" }) field(p, id, "int|double");
	field(p, "names", "Array[String]", true);
	auto cb = list(n, "callbacks");
	field(cb, "id", "int");
	field(cb, "implementation", "int", true);
	auto a = list(n, "configuration");
	field(a, "id", "String");
	field(a, "kind", "int");
	field(a, "symbols", "Array[String]", true);
	field(a, "optional", "int");
	field(a, "defaultValue", "int|double|String", true);
	field(a, "help", "String", true);
	for (auto id : { "cpp", "snex" })
	{
		auto t = field(n, id, "JSON");
		field(t, "type", "String");
		field(t, "childIndex", "int");
		field(t, "access", "int");
		auto b = list(t, "arguments");
		field(b, "id", "String");
		field(b, "layer", "int");
		field(b, "index", "int");
		field(b, "setter", "String");
		field(b, "requiredOnTarget", "int", true);
		auto m = list(b, "translations");
		field(m, "symbol", "String");
		field(m, "value", "int|double|String");
	}
	return root;
}

static var object(std::initializer_list<std::pair<Identifier, var>> fields)
{
	var result(new DynamicObject());
	for (const auto& f : fields)
		if (!f.second.isVoid())
			result.getDynamicObject()->setProperty(f.first, f.second);
	return result;
}

static var encode(const Node::Native& n)
{
	if (n.fixedTarget == Node::Native::Target::Undefined && n.modeNamespace.isEmpty() && !n.needsModConfig
	    && !n.voiceTemplateArgument && !n.optionalSnex && !n.routing && !n.publicMod
	    && !n.ringBuffer && !n.fixedParameters)
		return {};
	return object({ { "fixedTarget", (int)n.fixedTarget }, { "modeNamespace", n.modeNamespace },
		{ "needsModConfig", n.needsModConfig }, { "voiceTemplateArgument", n.voiceTemplateArgument },
		{ "optionalSnex", n.optionalSnex }, { "routing", n.routing }, { "publicMod", n.publicMod },
		{ "ringBuffer", n.ringBuffer }, { "fixedParameters", n.fixedParameters } });
}

static var encode(const Documentation& help)
{
	if (help.empty()) return {};
	Array<var> members, notes, examples;
	for (const auto& m : help.members)
		members.add(object({ { "kind", (int)m.kind }, { "id", m.id }, { "text", m.text }, { "details", m.details } }));
	for (const auto& note : help.notes)
		notes.add(object({ { "kind", note.kind }, { "title", note.title }, { "body", note.body } }));
	for (const auto& example : help.examples)
		examples.add(object({ { "language", example.language }, { "code", example.code } }));
	return object({ { "summary", help.summary }, { "details", help.details }, { "returns", help.returns },
		{ "tags", var(help.tags) }, { "admonitions", notes }, { "examples", examples },
		{ "related", var(help.related) }, { "members", members } });
}

static var encode(const TargetBinding& t)
{
	Array<var> bindings;
	for (const auto& b : t.arguments)
	{
		Array<var> translations;
		for (auto& m : b.translations)
			translations.add(object({ { "symbol", m.name.toString() }, { "value", m.value } }));
		auto binding = object({ { "id", b.id.toString() }, { "layer", (int)b.layer }, { "index", b.index },
			{ "setter", b.setter }, { "translations", translations } });
		if (b.requiredOnTarget) binding.getDynamicObject()->setProperty("requiredOnTarget", true);
		bindings.add(binding);
	}
	return object({ { "type", t.type }, { "childIndex", t.childIndex },
		{ "access", (int)t.access }, { "arguments", bindings } });
}

static Result decode(const var& data, TargetBinding& t)
{
	t.type = data["type"].toString();
	t.childIndex = (int)data["childIndex"];
	if (!isPositiveAndBelow((int)data["access"], (int)TargetBinding::GetSelf + 1))
		return Result::fail("Invalid wrapper access");
	t.access = (TargetBinding::Access)(int)data["access"];
	if (auto items = data["arguments"].getArray())
		for (const auto& item : *items)
		{
			ArgumentBinding b;
			b.id = Identifier(item["id"].toString());
			int layer = item["layer"];
			if (!isPositiveAndBelow(layer, (int)ConfigurationLayer::BeforeSetExternalData + 1))
				return Result::fail("Invalid configuration layer: " + b.id.toString());
			b.layer = (ConfigurationLayer)layer;
			b.index = item["index"];
			b.setter = item["setter"].toString();
			b.requiredOnTarget = (bool)item["requiredOnTarget"];
			if (auto mappings = item["translations"].getArray())
				for (const auto& m : *mappings)
				{
					Identifier key(m["symbol"].toString());
					if (b.translations.contains(key))
						return Result::fail("Duplicate translation: " + key.toString());
					b.translations.set(key, m["value"]);
				}
			t.arguments.push_back(std::move(b));
		}
	return Result::ok();
}
}

var Catalogue::toJSON() const
{
	using namespace catalogue_json;
	Array<var> records;
	for (const auto& entry : nodes)
	{
		const auto& n = entry.second;
		Array<var> params, callbacks, config, slots, properties, conversions;
		for (const auto& c : n.conversions)
			conversions.add(object({ { "mode", c.mode }, { "input", unitName(c.input) }, { "output", unitName(c.output) } }));
		for (const auto& p : n.properties)
			properties.add(object({ { "id", p.id }, { "kind", (int)p.kind }, { "defaultValue", p.defaultValue },
				{ "minimum", p.minimum }, { "maximum", p.maximum }, { "choices", var(p.choices) },
				{ "cppTypes", var(p.cppTypes) } }));
		for (const auto& entry : n.externalSlots)
			slots.add(object({ { "name", entry.first }, { "count", entry.second } }));
		for (const auto& p : n.parameters)
		{
			const auto& d = p.info;
			params.add(object({ { "id", d.getId() }, { "index", d.index },
				{ "min", d.min }, { "max", d.max }, { "step", d.interval }, { "skew", d.skew },
				{ "defaultValue", d.defaultValue }, { "inverted", d.inverted }, { "ok", d.ok },
				{ "converter", (int)d.textConverter }, { "page", String(d.pageName) }, { "group", String(d.subGroupName) },
				{ "names", var(p.names) }, { "unscaled", p.unscaled }, { "unit", unitName(p.unit) } }));
		}
		for (const auto& c : n.callbacks)
			callbacks.add(object({ { "id", (int)c.id }, { "implementation", (int)c.implementation } }));
		for (const auto& a : n.configuration.arguments)
			config.add(object({ { "id", a.id.toString() }, { "kind", (int)a.kind }, { "symbols", var(a.symbols) },
				{ "optional", a.optional }, { "defaultValue", a.defaultValue },
				{ "help", a.help.isEmpty() ? var() : var(a.help) } }));
		var composition;
		const auto& mapping = n.composition;
		if (mapping.base != ContainerComposition::None)
			composition = object({ { "base", (int)mapping.base }, { "wrapper", mapping.wrapper },
				{ "source", (int)mapping.source }, { "argument", mapping.argument }, { "value", mapping.value } });
		records.add(object({ { "factoryPath", n.factoryPath }, { "kind", (int)n.kind }, { "composition", composition },
			{ "native", encode(n.native) }, { "documentation", encode(n.documentation) }, { "properties", properties },
			{ "outputCountProperty", n.outputCountProperty }, { "normalizedOutput", (int)n.normalizedOutput },
			{ "outputUnit", unitName(n.outputUnit) }, { "forwardUnit", n.forwardUnit },
			{ "snexExclusion", (int)n.snexExclusion },
			{ "snexImplementation", (int)n.snexImplementation },
			{ "compilation", n.compilation == Node::Support::Yes ? "required" :
			                 n.compilation == Node::Support::No ? "forbidden" : "either" },
			{ "needsMidiParent", n.needsMidiParent },
			{ "unitGroup", var(n.unitGroup) }, { "conversions", conversions },
			{ "dynamicFactory", n.oversampling.dynamicFactory }, { "xmlFactorParameter", n.oversampling.xmlParameter },
			{ "fixedFactories", var(n.oversampling.fixedFactories) },
			{ "controlNode", (int)n.controlNode }, { "polyphonic", (int)n.polyphonic },
			{ "voicePolicy", (int)n.voicePolicy }, { "fixedChannels", n.fixedChannels }, { "cloneCable", (int)n.cloneCable },
			{ "hasTail", (int)n.hasTail }, { "suspendedOnSilence", (int)n.suspendedOnSilence },
			{ "parameters", params }, { "callbacks", callbacks },
			{ "configuration", config }, { "cpp", encode(n.configuration.cpp) }, { "snex", encode(n.configuration.snex) },
			{ "parameterPrefix", n.parameterPrefix }, { "modulationOutput", n.modulationOutput },
			{ "externalSlots", slots }, { "outputNames", var(n.outputNames) },
			{ "needsModulationWrapper", n.needsModulationWrapper }, { "illegalPoly", n.illegalPoly },
			{ "outsideSignalPath", (int)n.outsideSignalPath }, { "snexChannels", n.snexChannels },
			{ "processesAudio", (int)n.processesAudio }, { "processesEvents", (int)n.processesEvents },
			{ "snexInclude", n.snexInclude } }));
	}
	return object({ { "schemaVersion", catalogue_json::kVersion }, { "nodes", records } });
}

Result Catalogue::load(const var& data)
{
	if ((int)data["schemaVersion"] != catalogue_json::kVersion || !data["nodes"].isArray())
		return Result::fail("Expected version " + String(catalogue_json::kVersion) + " node catalogue");
	auto schema = catalogue_json::makeSchema();
	schema = data;
	if (!schema.wasOk()) return schema.getResult();
	Catalogue next;
	const auto records = schema["nodes"];
	int nodeIndex = 0;
	for (const auto& item : *data["nodes"].getArray())
	{
		const auto record = records[nodeIndex++];
		Node n;
		n.factoryPath = item["factoryPath"].toString();
		if (const auto& c = item["composition"]; c.isObject())
		{
			using C = ContainerComposition;
			int base = c["base"], source = c["source"];
			if (base <= C::None || base > C::Branch || source < C::NoArgument || source > C::Context)
				return Result::fail(n.factoryPath + ": invalid composition");
			n.composition = { (C::Base)base, c["wrapper"].toString(), (C::Source)source,
			                  c["argument"].toString(), c["value"] };
		}
		const auto& native = item["native"];
		if (native.isObject())
		{
			n.native.fixedTarget = (Node::Native::Target)(int)native["fixedTarget"];
			n.native.modeNamespace = native["modeNamespace"].toString();
			n.native.needsModConfig = native["needsModConfig"];
			n.native.voiceTemplateArgument = native["voiceTemplateArgument"];
			n.native.optionalSnex = native["optionalSnex"];
			n.native.routing = native["routing"];
			n.native.publicMod = native["publicMod"];
			n.native.ringBuffer = native["ringBuffer"];
			n.native.fixedParameters = native["fixedParameters"];
		}
		n.outputUnit = (Unit)(int)record["outputUnit"];
		n.forwardUnit = item["forwardUnit"];
		n.needsMidiParent = item["needsMidiParent"];
		n.compilation = (Node::Support)(int)record["compilation"];
		if (item.hasProperty("snexImplementation"))
		{
			if (!item["snexImplementation"].isInt())
				return Result::fail(n.factoryPath + ": expected integer SNEX implementation");
			n.snexImplementation = (Node::SnexImplementation)(int)item["snexImplementation"];
		}
		if (item.hasProperty("snexExclusion"))
			n.snexExclusion = (Node::SnexExclusion)(int)item["snexExclusion"];
		if (auto group = item["unitGroup"].getArray())
			for (const auto& id : *group) n.unitGroup.add(id.toString());
		if (auto modes = item["conversions"].getArray())
		{
			const auto signatures = record["conversions"];
			for (int i = 0; i < modes->size(); ++i)
			{
				const auto c = signatures[i];
				n.conversions.push_back({ c["mode"].toString(), (Unit)(int)c["input"], (Unit)(int)c["output"] });
			}
		}
		if (!isPositiveAndBelow((int)item["kind"], (int)Node::Container + 1))
			return Result::fail(n.factoryPath + ": invalid kind");
		n.kind = (Node::Kind)(int)item["kind"];
		n.outputCountProperty = item["outputCountProperty"].toString();
		n.oversampling.dynamicFactory = item["dynamicFactory"].toString();
		n.oversampling.xmlParameter = item["xmlFactorParameter"].toString();
		if (auto paths = item["fixedFactories"].getArray())
			for (const auto& path : *paths) n.oversampling.fixedFactories.add(path.toString());
		for (auto id : { "controlNode", "polyphonic", "processesAudio", "processesEvents", "outsideSignalPath",
		                 "hasTail", "suspendedOnSilence", "cloneCable" })
			if (!isPositiveAndBelow((int)item[id], (int)Node::Support::Yes + 1))
				return Result::fail(n.factoryPath + ": invalid " + id);
		if (!isPositiveAndBelow((int)item["normalizedOutput"], (int)Node::Support::Yes + 1))
			return Result::fail(n.factoryPath + ": invalid output scaling");
		n.normalizedOutput = (Node::Support)(int)item["normalizedOutput"];
		n.controlNode = (Node::Support)(int)item["controlNode"];
		n.polyphonic = (Node::Support)(int)item["polyphonic"];
		n.voicePolicy = (Node::VoicePolicy)(int)item["voicePolicy"];
		n.fixedChannels = (int)item["fixedChannels"];
		n.hasTail = (Node::Support)(int)item["hasTail"];
		n.cloneCable = (Node::Support)(int)item["cloneCable"];
		n.suspendedOnSilence = (Node::Support)(int)item["suspendedOnSilence"];
		if (auto properties = item["properties"].getArray())
			for (const auto& p : *properties)
			{
				int kind = p["kind"];
				if (!isPositiveAndBelow(kind, (int)Node::Property::Choice + 1))
					return Result::fail(n.factoryPath + ": invalid property kind");
				Node::Property property{ p["id"].toString(), (Node::Property::Kind)kind, p["defaultValue"],
				                         (int)p["minimum"], (int)p["maximum"] };
				if (auto types = p["cppTypes"].getArray())
					for (const auto& type : *types) property.cppTypes.add(type.toString());
				if (auto choices = p["choices"].getArray())
					for (const auto& choice : *choices) property.choices.add(choice.toString());
				n.properties.push_back(std::move(property));
			}
		const auto& help = item["documentation"];
		if (help.isObject())
		{
			auto& d = n.documentation;
			d.summary = help["summary"].toString();
			d.details = help["details"].toString();
			d.returns = help["returns"].toString();
			if (auto tags = help["tags"].getArray())
				for (const auto& tag : *tags) d.tags.add(tag.toString());
			if (auto notes = help["admonitions"].getArray())
				for (const auto& note : *notes)
					d.notes.add({ note["kind"].toString(), note["title"].toString(), note["body"].toString() });
			if (auto examples = help["examples"].getArray())
				for (const auto& example : *examples)
					d.examples.add({ example["code"].toString(), example["language"].toString() });
			if (auto related = help["related"].getArray())
				for (const auto& path : *related) d.related.add(path.toString());
			if (auto members = help["members"].getArray())
				for (const auto& m : *members)
				{
					int kind = m["kind"];
					if (!isPositiveAndBelow(kind, (int)Documentation::OutputHelp + 1))
						return Result::fail(n.factoryPath + ": invalid documentation kind");
					d.members.push_back({ (Documentation::Kind)kind, m["id"].toString(),
					                      m["text"].toString(), m["details"].toString() });
				}
		}
		n.parameterPrefix = item["parameterPrefix"].toString();
		n.modulationOutput = item["modulationOutput"];
		if (auto labels = item["outputNames"].getArray())
			for (const auto& label : *labels) n.outputNames.add(label.toString());
		n.needsModulationWrapper = item["needsModulationWrapper"];
		n.illegalPoly = item["illegalPoly"];
		n.outsideSignalPath = (Node::Support)(int)item["outsideSignalPath"];
		n.processesAudio = (Node::Support)(int)item["processesAudio"];
		n.processesEvents = (Node::Support)(int)item["processesEvents"];
		n.snexChannels = item["snexChannels"];
		n.snexInclude = item["snexInclude"].toString();
		if (auto slots = item["externalSlots"].getArray())
			for (const auto& entry : *slots)
				if (!n.externalSlots.emplace(entry["name"].toString(), (int)entry["count"]).second)
					return Result::fail(n.factoryPath + ": duplicate external data type");
		const auto parameters = record["parameters"];
		if (auto params = item["parameters"].getArray())
			for (auto& p : *params)
			{
				Parameter parameterData;
				auto& d = parameterData.info;
				if (!d.setId(p["id"].toString())) return Result::fail(n.factoryPath + ": invalid parameter ID");
				d.index = p["index"];
				d.min = (float)p["min"];
				d.max = (float)p["max"];
				d.interval = (float)p["step"];
				d.skew = (float)p["skew"];
				d.defaultValue = (float)p["defaultValue"];
				d.inverted = p["inverted"];
				d.ok = p["ok"];
				d.textConverter = (parameter::pod::TextValueConverters)(int)p["converter"];
				d.setPageGroup(p["page"].toString(), p["group"].toString());
				parameterData.unscaled = p["unscaled"];
				parameterData.unit = (Unit)(int)parameters[(int)n.parameters.size()]["unit"];
				if (auto names = p["names"].getArray())
					for (auto& name : *names) parameterData.names.add(name.toString());
				n.parameters.push_back(std::move(parameterData));
			}
		if (auto callbacks = item["callbacks"].getArray())
			for (auto& c : *callbacks)
				n.callbacks.push_back({ (Callback::Id)(int)c["id"], (Callback::Implementation)(int)c["implementation"] });
		if (auto config = item["configuration"].getArray())
			for (auto& a : *config)
			{
				ConfigurationArgument arg;
				arg.id = Identifier(a["id"].toString());
				if (!isPositiveAndBelow((int)a["kind"], (int)ConfigurationArgument::Type + 1))
					return Result::fail(n.factoryPath + ": invalid argument " + arg.id.toString());
				arg.kind = (ConfigurationArgument::Kind)(int)a["kind"];
				arg.optional = a["optional"];
				arg.defaultValue = a["defaultValue"];
				arg.help = a["help"].toString();
				if (auto options = a["symbols"].getArray())
					for (auto& option : *options) arg.symbols.add(option.toString());
				n.configuration.arguments.push_back(std::move(arg));
			}
		if (auto r = catalogue_json::decode(item["cpp"], n.configuration.cpp); r.failed())
			return Result::fail(n.factoryPath + ": " + r.getErrorMessage());
		if (auto r = catalogue_json::decode(item["snex"], n.configuration.snex); r.failed())
			return Result::fail(n.factoryPath + ": " + r.getErrorMessage());
		// Serialized documentation has already been bound. Do not append generated collections twice.
		if (auto r = next.addValidated(std::move(n)); r.failed()) return r;
	}
	if (auto r = next.validateCompositions(); r.failed()) return r;
	*this = std::move(next);
	return Result::ok();
}
}
