namespace scriptnode::metadata
{
MidiContext MidiContext::entering(const Node& record) const
{
	const auto& wrapper = record.composition.wrapper;
	return { enabled || wrapper == "wrap.midi", suppressed || wrapper == "wrap.no_midi" };
}

bool Catalogue::isContainer(const String& path) const
{
	auto n = find(path);
	return n && n->kind == Node::Container;
}

bool Catalogue::isSerial(const String& path) const
{
	auto n = find(path);
	return n && (n->composition.base == ContainerComposition::Serial
	             || (n->kind == Node::Wrapper && getGraphArgumentName(*n).isNotEmpty()));
}

bool Catalogue::isOffline(const String& path) const
{
	auto n = find(path);
	return n && n->composition.wrapper == "wrap.offline";
}

bool Catalogue::isDynamicOversampling(const String& factory) const
{
	var factor;
	auto physical = find(factory);
	auto record = physical ? getGraphProjection(*physical, factor) : nullptr;
	return record && record->oversampling.enabled() && !factor.isVoid() && (int)factor == 0;
}

namespace graph_queries
{
static bool positional(const ContainerComposition& c)
{
	return c.base == ContainerComposition::Serial && c.source == ContainerComposition::Constant
	    && (c.value.isInt() || c.value.isInt64());
}

static String argumentKey(const Catalogue& catalogue, const Node& record)
{
	if (record.kind == Node::Wrapper)
		for (const auto& entry : catalogue.entries())
		{
			const auto& c = entry.second.composition;
			if (c.wrapper == record.factoryPath && positional(c)) return c.argument;
		}
	return {};
}
}

// Only dedicated integer specializations collapse to a positional graph family. Context and
// property factories retain their own identity, even when the current value matches a fixed one.
const Node* Catalogue::getGraphProjection(const Node& physical, var& argument) const
{
	argument = var();
	const auto& c = physical.composition;
	if (c.base == ContainerComposition::None) return nullptr;
	if (!graph_queries::positional(c)) return &physical;
	argument = c.value;
	return find(c.wrapper);
}

namespace graph_queries
{
// Only call for a resolved graph record. Preserve historical short names such as modchain.
static String spelling(const Node& record)
{
	if (record.composition.wrapper == "wrap.midi") return "midi";
	return record.factoryPath.fromLastOccurrenceOf(".", false, false);
}
}

String Catalogue::getGraphName(const Node& record) const
{
	if (record.kind == Node::Wrapper && getGraphArgumentName(record).isNotEmpty())
		return graph_queries::spelling(record);
	if (record.composition.base != ContainerComposition::Serial) return {};
	var value;
	if (auto projected = getGraphProjection(record, value)) return graph_queries::spelling(*projected);
	return {};
}

Result Catalogue::validateGraphName(const String& spelling) const
{
	if (findGraphWrapper(spelling)) return Result::ok();
	const auto path = spelling.containsChar('.') ? spelling : "wrap." + spelling;
	if (auto record = find(path))
	{
		if (record->kind == Node::Wrapper) return Result::fail("No network binding for " + path);
		if (record->kind == Node::Leaf || record->composition.base != ContainerComposition::None)
			return Result::ok();
	}
	return Result::fail("Unknown node or reference: " + spelling);
}

Result Catalogue::resolveGraphProperty(const Node& record, const Node::Property& property, var& value) const
{
	if (auto r = property.resolve(value); r.failed()) return r;
	const auto& c = record.composition;
	if (c.source != ContainerComposition::Property || c.value.toString() != property.id) return Result::ok();
	NamedValueSet properties;
	properties.set(Identifier(property.id), value);
	ContainerSpecialization resolved;
	return resolveContainer(record.factoryPath, properties, {}, resolved);
}

const Node* Catalogue::findGraphWrapper(const String& spelling) const
{
	if (spelling.isEmpty()) return nullptr;
	if (spelling.containsChar('.')) return isSerial(spelling) ? find(spelling) : nullptr;
	const Node* match = nullptr;
	for (const auto& entry : nodes)
	{
		const auto& n = entry.second;
		if (n.composition.base != ContainerComposition::Serial) continue;
		var argument;
		auto projected = getGraphProjection(n, argument);
		if (!projected || graph_queries::spelling(*projected) != spelling) continue;
		if (match && match != projected) return nullptr;
		match = projected;
	}
	return match;
}

StringArray Catalogue::getGraphWrappers() const
{
	std::map<String, const Node*> unique;
	for (const auto& entry : nodes)
	{
		if (entry.second.composition.base != ContainerComposition::Serial) continue;
		var argument;
		if (auto projected = getGraphProjection(entry.second, argument))
		{
			auto item = unique.emplace(graph_queries::spelling(*projected), projected);
			if (!item.second && item.first->second != projected) item.first->second = nullptr;
		}
	}
	StringArray names;
	for (const auto& item : unique) if (item.second) names.add(item.first);
	return names;
}

String Catalogue::getGraphArgumentName(const Node& record) const
{
	const auto key = graph_queries::argumentKey(*this, record);
	return key == "NumChannels" ? String("Channels") : key;
}

StringArray Catalogue::getGraphArgumentValues(const Node& record, const String& key) const
{
	if (record.oversampling.enabled() && key == "Dynamic") return { "true" };
	if (key.isEmpty() || key != getGraphArgumentName(record)) return {};
	StringArray values;
	for (const auto& entry : nodes)
	{
		const auto& c = entry.second.composition;
		if (c.wrapper == record.factoryPath && graph_queries::positional(c) && (int)c.value > 0)
			values.addIfNotAlreadyThere(c.value.toString());
	}
	values.sortNatural();
	return values;
}

Result Catalogue::resolveGraphFactory(const Node& record, const var& argument, String& factory) const
{
	const auto key = graph_queries::argumentKey(*this, record);
	if (key.isEmpty()) return Result::fail("No network binding for " + record.factoryPath);
	ContainerSpecialization s{ ContainerComposition::Serial, record.factoryPath, {}, {} };
	s.arguments.set(Identifier(key), argument);
	auto result = resolveContainerFactory(s, factory);
	if (result.wasOk() || record.oversampling.enabled()) return result;

	// Keep the familiar authoring diagnostics without hiding ambiguous reverse mappings.
	auto values = getGraphArgumentValues(record, getGraphArgumentName(record));
	if (values.isEmpty() || ((argument.isInt() || argument.isInt64()) && values.contains(argument.toString())))
		return result;
	if (key == "NumChannels")
		return Result::fail("Expected frame<" + values.joinIntoString("> or frame<") + ">");
	if (values.size() == 1) return Result::fail("Expected fixed " + key + " " + values[0]);
	const auto last = values[values.size() - 1];
	values.remove(values.size() - 1);
	return Result::fail("Expected fixed " + key + " " + values.joinIntoString(", ") + " or " + last);
}
}
