namespace snex::cli
{
using namespace juce;
using namespace hise;

var BuildSettings::toJSON() const
{
	var result(new DynamicObject());
	auto* object = result.getDynamicObject();
	object->setProperty("NumChannels", channels);
	object->setProperty("Optimizations", optimizations);
	StringArray names;
	for (const auto& entry : definitions.getDynamicObject()->getProperties())
		names.add(entry.name.toString());
	names.sort(false);
	var sorted(new DynamicObject());
	for (const auto& name : names)
		sorted.getDynamicObject()->setProperty(name, definitions[Identifier(name)]);
	object->setProperty("Preprocessors", sorted);
	return result;
}

StringArray BuildSettings::passes(const String& level)
{
	const auto s = level.trim();
	if (s.isEmpty() || s == "O0") return {};
	if (s == "O1") return OptimizationIds::Helpers::getDefaultIds();
	if (s == "O2" || s == "O3") return OptimizationIds::Helpers::getAllIds();
	auto result = StringArray::fromTokens(s.unquoted(), ",", "");
	result.removeDuplicates(false);
	result.removeEmptyStrings();
	return result;
}

String BuildSettings::key() const
{
	auto canonical = toJSON();
	canonical.getDynamicObject()->setProperty("Optimizations", var(passes(optimizations)));
	return JSON::toString(canonical, true, 17);
}

String BuildConfig::javascript()
{
	auto object = BuildSettings().toJSON();
	object.getDynamicObject()->setProperty("Polyphonic", false);
	return "var BuildConfig = " + JSON::toString(object) + ";\n";
}

/** Read only a top-level literal. Executing the script to discover it would require knowing
    Preprocessors already, and would run user callbacks during inventory inspection. */
struct BuildLiteral
{
	String::CharPointerType cursor;

	String next()
	{
		for (;;)
		{
			cursor = cursor.findEndOfWhitespace();
			if (*cursor != '/' || (cursor[1] != '/' && cursor[1] != '*'))
				break;
			const bool line = cursor[1] == '/';
			cursor += 2;
			while (!cursor.isEmpty() && (line ? *cursor != '\n' : !(*cursor == '*' && cursor[1] == '/')))
				++cursor;
			if (!line && !cursor.isEmpty())
				cursor += 2;
		}
		auto start = cursor;
		if (cursor.isEmpty())
			return {};
		if (*cursor == '"' || *cursor == '\'')
		{
			const auto quote = cursor.getAndAdvance();
			while (!cursor.isEmpty())
			{
				const auto c = cursor.getAndAdvance();
				if (c == quote) break;
				if (c == '\\' && !cursor.isEmpty()) ++cursor;
			}
		}
		else if (cursor.isLetterOrDigit() || *cursor == '_')
		{
			while (cursor.isLetterOrDigit() || *cursor == '_') ++cursor;
		}
		else
			++cursor;
		return String(start, cursor);
	}

	var read()
	{
		int depth = 0;
		var config;
		for (auto token = next(); token.isNotEmpty(); token = next())
		{
			if (token == "{") ++depth;
			if (token == "}") --depth;
			if (depth != 0 || token != "var") continue;
			if (next() != "BuildConfig") continue;
			if (!config.isVoid() || next() != "=" || next() != "{")
				throw UriError::fail("Expected one var BuildConfig = { ... }; literal");
			String json("{");
			int level = 1;
			bool key = true;
			while (level > 0)
			{
				auto part = next();
				if (part.isEmpty()) throw UriError::fail("Unterminated BuildConfig");
				if (part == "{") ++level;
				if (part == "}") --level;
				if (key && isDefinitionName(part)) part = part.quoted();
				key = part == "{" || part == ",";
				json << part;
			}
			if (auto r = JSON::parse(json, config); r.failed())
				throw UriError::fail("Invalid BuildConfig literal: " + r.getErrorMessage());
			auto end = next();
			if (end.isNotEmpty() && end != ";") throw UriError::fail("Expected ';' after BuildConfig literal");
		}
		return config;
	}
};

BuildConfig BuildConfig::resolve(const String& script, const var& overrides, const BuildSettings& parent)
{
	BuildConfig result;
	result.settings = parent;
	result.settings.definitions = parent.definitions.clone();
	auto node = script.contains("BuildConfig") ? BuildLiteral { script.getCharPointer() }.read() : var();
	result.declared = !node.isVoid();
	result.declaresPolyphonic = node.hasProperty("Polyphonic");
	for (auto layer : { node, overrides })
	{
		if (layer.isVoid()) continue;
		for (const auto& entry : layer.getDynamicObject()->getProperties())
		{
			const auto& v = entry.value;
			if (entry.name == Identifier("NumChannels") && v.isInt() && (int)v >= 1 && (int)v <= NUM_MAX_CHANNELS)
				result.settings.channels = (int)v;
			else if (entry.name == Identifier("Optimizations") && v.isString())
			{
				const auto s = v.toString().trim();
				if (s.isEmpty()) throw UriError::fail("Empty BuildConfig.Optimizations");
				if (s != "O0" && s != "O1" && s != "O2" && s != "O3")
					for (auto pass : StringArray::fromTokens(s, ",", ""))
						if (!OptimizationIds::Helpers::getAllIds().contains(pass))
							throw UriError::fail("Unknown BuildConfig optimization: " + pass);
				result.settings.optimizations = s == "O3" ? "O2" : s;
			}
			else if (entry.name == Identifier("Preprocessors") && v.getDynamicObject() != nullptr)
			{
				for (const auto& item : v.getDynamicObject()->getProperties())
				{
					const auto& n = item.value;
					if (!validDefinition(item.name, n, false))
						throw UriError::fail("Invalid BuildConfig.Preprocessors." + item.name.toString());
					result.settings.definitions.getDynamicObject()->setProperty(item.name, n);
				}
			}
			else if (entry.name == Identifier("Polyphonic") && v.isBool())
				result.polyphonic = (bool)v;
			else
				throw UriError::fail("Invalid BuildConfig property or value: " + entry.name.toString());
		}
	}
	return result;
}

bool BuildRequests::request(const String& variant, const BuildSettings& settings)
{
	auto key = settings.key();
	auto added = keys.emplace(variant, key);
	if (!added.second && added.first->second != key)
		throw UriError::fail("Conflicting inherited settings for " + variant + "; specify an explicit BuildConfig");
	return added.second;
}
}
