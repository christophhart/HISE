namespace scriptnode::metadata
{
namespace catalogue_json
{
using V = hise::ValidatedJSON;
using K = V::MetadataItem::Key;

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
	field(n, "description", "String");
	field(n, "kind", "int");
	field(n, "snexChannels", "int");
	field(n, "parameterPrefix", "String");
	field(n, "outputNames", "Array[String]", true);
	for (auto id : { "modulationOutput", "needsModulationWrapper", "illegalPoly", "outsideSignalPath" })
		field(n, id, "int");
	auto slots = list(n, "externalSlots");
	field(slots, "name", "String");
	field(slots, "count", "int");
	auto p = list(n, "parameters");
	for (auto id : { "id", "description", "page", "group" }) field(p, id, "String");
	for (auto id : { "index", "inverted", "converter", "unscaled", "ok" }) field(p, id, "int");
	for (auto id : { "min", "max", "step", "skew", "defaultValue" }) field(p, id, "int|double");
	field(p, "names", "Array[String]", true);
	auto cb = list(n, "callbacks");
	field(cb, "id", "int");
	field(cb, "description", "String");
	auto a = list(n, "configuration");
	field(a, "id", "String");
	field(a, "kind", "int");
	field(a, "symbols", "Array[String]", true);
	field(a, "optional", "int");
	field(a, "defaultValue", "int|double|String", true);
	field(a, "help", "String");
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

static var encode(const TargetBinding& t)
{
	Array<var> bindings;
	for (const auto& b : t.arguments)
	{
		Array<var> translations;
		for (auto& m : b.translations)
			translations.add(object({ { "symbol", m.name.toString() }, { "value", m.value } }));
		bindings.add(object({ { "id", b.id.toString() }, { "layer", (int)b.layer }, { "index", b.index },
			{ "setter", b.setter }, { "translations", translations } }));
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
		Array<var> params, callbacks, config, slots;
		for (const auto& entry : n.externalSlots)
			slots.add(object({ { "name", entry.first }, { "count", entry.second } }));
		for (const auto& p : n.parameters)
		{
			const auto& d = p.info;
			params.add(object({ { "id", d.getId() }, { "index", d.index }, { "description", p.description },
				{ "min", d.min }, { "max", d.max }, { "step", d.interval }, { "skew", d.skew },
				{ "defaultValue", d.defaultValue }, { "inverted", d.inverted }, { "ok", d.ok },
				{ "converter", (int)d.textConverter }, { "page", String(d.pageName) }, { "group", String(d.subGroupName) },
				{ "names", var(p.names) }, { "unscaled", p.unscaled } }));
		}
		for (const auto& c : n.callbacks)
			callbacks.add(object({ { "id", (int)c.id }, { "description", c.description } }));
		for (const auto& a : n.configuration.arguments)
			config.add(object({ { "id", a.id.toString() }, { "kind", (int)a.kind }, { "symbols", var(a.symbols) },
				{ "optional", a.optional }, { "defaultValue", a.defaultValue }, { "help", a.help } }));
		records.add(object({ { "factoryPath", n.factoryPath }, { "kind", (int)n.kind },
			{ "description", n.description }, { "parameters", params }, { "callbacks", callbacks },
			{ "configuration", config }, { "cpp", encode(n.configuration.cpp) }, { "snex", encode(n.configuration.snex) },
			{ "parameterPrefix", n.parameterPrefix }, { "modulationOutput", n.modulationOutput },
			{ "externalSlots", slots }, { "outputNames", var(n.outputNames) },
			{ "needsModulationWrapper", n.needsModulationWrapper }, { "illegalPoly", n.illegalPoly },
			{ "outsideSignalPath", n.outsideSignalPath }, { "snexChannels", n.snexChannels } }));
	}
	return object({ { "schemaVersion", 1 }, { "nodes", records } });
}

Result Catalogue::load(const var& data)
{
	auto schema = catalogue_json::makeSchema();
	schema = data;
	if (!schema.wasOk()) return schema.getResult();
	if ((int)data["schemaVersion"] != 1 || !data["nodes"].isArray())
		return Result::fail("Expected version 1 node catalogue");
	Catalogue next;
	for (const auto& item : *data["nodes"].getArray())
	{
		Node n;
		n.factoryPath = item["factoryPath"].toString();
		if (!isPositiveAndBelow((int)item["kind"], (int)Node::Container + 1))
			return Result::fail(n.factoryPath + ": invalid kind");
		n.kind = (Node::Kind)(int)item["kind"];
		n.description = item["description"].toString();
		n.parameterPrefix = item["parameterPrefix"].toString();
		n.modulationOutput = item["modulationOutput"];
		if (auto labels = item["outputNames"].getArray())
			for (const auto& label : *labels) n.outputNames.add(label.toString());
		n.needsModulationWrapper = item["needsModulationWrapper"];
		n.illegalPoly = item["illegalPoly"];
		n.outsideSignalPath = item["outsideSignalPath"];
		n.snexChannels = item["snexChannels"];
		if (auto slots = item["externalSlots"].getArray())
			for (const auto& entry : *slots)
				if (!n.externalSlots.emplace(entry["name"].toString(), (int)entry["count"]).second)
					return Result::fail(n.factoryPath + ": duplicate external data type");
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
				parameterData.description = p["description"].toString();
				if (auto names = p["names"].getArray())
					for (auto& name : *names) parameterData.names.add(name.toString());
				n.parameters.push_back(std::move(parameterData));
			}
		if (auto callbacks = item["callbacks"].getArray())
			for (auto& c : *callbacks)
				n.callbacks.push_back({ (Callback::Id)(int)c["id"], c["description"].toString() });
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
		if (auto r = next.add(std::move(n)); r.failed()) return r;
	}
	*this = std::move(next);
	return Result::ok();
}
}
