#pragma once

namespace
{
using namespace juce;

/** A synthetic parameter and factory preset catalog, not an audio engine. */
struct LargeSynth
{
	using Context = hise::mcp::Context;
	using Registry = hise::mcp::Registry;

	struct Control
	{
		String section, id, label, unit;
		double minimum, maximum, initial, value;
	};

	struct Preset
	{
		String bank, category, name;
		StringArray tags;
		String path() const { return bank + "/" + category + "/" + name; }
	};

	std::vector<Control> controls;
	std::vector<Preset> presets;
	StringArray sections;
	const StringArray banks { "Factory", "Neon", "Vintage", "Cinema", "Studio" };
	const StringArray categories { "Bass", "Lead", "Pad", "Keys", "Pluck", "Strings", "Brass", "Bell", "FX", "Organ" };
	const StringArray characters { "Warm", "Dark", "Bright", "Soft", "Deep", "Glass", "Dusty", "Wide", "Cold", "Raw" };
	const StringArray textures { "Analogue", "Ambient", "Digital", "Clean", "Gritty" };

	LargeSynth()
	{
		String section, prefix;
		auto group = [&](String name, String stem)
		{
			section = name;
			prefix = stem;
			sections.add(name);
		};
		auto add = [&](String label, double initial, String unit = "%", double low = 0, double high = 100)
		{
			controls.push_back({ section, prefix + label.removeCharacters(" "), label, unit, low, high, initial, initial });
		};
		for (const String osc : { "A", "B" })
		{
			group("Oscillator " + osc, "Osc" + osc);
			add("Level", osc == "A" ? 80 : 40);
			add("Tune", 0, "semitones", -24, 24);
			add("Fine Tune", 0, "cents", -100, 100);
			add("Shape", 50);
			add("Pulse Width", 50);
			add("Phase", 0, "degrees", 0, 360);
			add("Detune", 5, "cents", 0, 50);
			add("Spread", 20);
			add("Pan", 0, "%", -100);
			add("Sync Amount", 0);
		}
		group("Noise and Sub", "");
		add("Noise Pan", 0, "%", -100);
		for (const auto* label : { "Noise Level", "Noise Tone", "Sub Level", "Sub Shape", "Sub Drive" })
			add(label, 0);
		group("Filter", "Filter");
		add("Cutoff", 8000, "Hz", 20, 20000);
		add("Resonance", 15);
		add("Envelope Amount", 0, "%", -100);
		for (const auto* label : { "Drive", "Tracking", "Velocity", "Slope Blend", "Morph", "Mix", "LFO Amount" })
			add(label, String(label) == "Mix" ? 100 : 0);
		for (const String env : { "Amp", "Filter" })
		{
			group(env + " Envelope", env);
			add("Attack", 12, "ms", 0, 5000);
			add("Decay", 250, "ms", 0, 5000);
			add("Sustain", 75);
			add("Release", 400, "ms", 0, 10000);
			add("Attack Curve", 50);
			add("Decay Curve", 50);
		}
		for (int i = 1; i <= 2; ++i)
		{
			group("LFO " + String(i), "LFO" + String(i));
			add("Rate", 2, "Hz", 0.01, 30);
			add("Depth", 0);
			add("Phase", 0, "degrees", 0, 360);
			add("Fade", 0, "ms", 0, 5000);
			add("Shape", 0);
			add("Smoothing", 0);
		}
		group("Modulation Matrix", "Mod");
		for (int i = 1; i <= 8; ++i)
		{
			add(String(i) + " Amount", 0, "%", -100);
			add(String(i) + " Slew", 0, "ms", 0, 2000);
		}
		group("Effects", "");
		add("Reverb Mix", 25);
		add("Reverb Decay", 2, "s", 0.1, 20);
		add("Reverb Pre Delay", 20, "ms", 0, 500);
		add("Reverb Size", 50);
		add("Reverb Damping", 40);
		add("Delay Time", 300, "ms", 1, 2000);
		add("Chorus Rate", 1, "Hz", 0.1, 10);
		add("Compressor Attack", 15, "ms", 0, 200);
		add("Compressor Release", 100, "ms", 1, 2000);
		add("Compressor Threshold", -12, "dB", -60, 0);
		for (const auto* label : { "Delay Mix", "Delay Feedback", "Delay Width", "Delay Tone", "Chorus Depth",
		                           "Chorus Mix", "Chorus Spread", "Drive Mix", "Drive Gain", "Compressor Mix" })
			add(label, 0);
		group("Global", "");
		add("Volume", -6, "dB", -60, 6);
		add("Pan", 0, "%", -100);
		add("Glide", 0, "ms", 0, 2000);
		add("Master Tune", 440, "Hz", 400, 480);
		add("Stereo Width", 100, "%", 0, 200);
		add("Velocity Sensitivity", 50);
		add("Pitch Bend Range", 2, "semitones", 0, 24);
		add("Drift", 0);

		// Names deliberately repeat across banks. Tags are optional, not part of the path.
		const StringArray motifs { "Horizon", "Pulse", "Shadow", "Echo", "Drift" };
		for (int b = 0; b < banks.size(); ++b)
			for (const auto& category : categories)
				for (int c = 0; c < characters.size(); ++c)
				{
					auto name = characters[c] + " " + category;
					if (c > 1)
						name << " " << motifs[(b + c) % motifs.size()];
					Preset preset { banks[b], category, name, {} };
					if (c != 9)
						preset.tags = StringArray { characters[c], textures[(b + c) % textures.size()] };
					presets.push_back(preset);
				}
		jassert(controls.size() == 104 && presets.size() == 500);
	}

	static var object(std::initializer_list<std::pair<Identifier, var>> fields)
	{
		var result(new DynamicObject());
		for (const auto& field : fields)
			result.getDynamicObject()->setProperty(field.first, field.second);
		return result;
	}

	Control* find(const String& id)
	{
		for (auto& c : controls)
			if (c.id == id)
				return &c;
		return nullptr;
	}

	const Preset* findPreset(const String& path) const
	{
		for (const auto& preset : presets)
			if (preset.path() == path)
				return &preset;
		return nullptr;
	}

	void load(const Preset& preset)
	{
		// Derive a reproducible snapshot from the full path, independent of previous edits.
		Random random(preset.path().hashCode64());
		for (auto& c : controls)
		{
			const auto jitter = (random.nextDouble() - 0.5) * 0.1 * (c.maximum - c.minimum);
			c.value = jlimit(c.minimum, c.maximum, std::round((c.initial + jitter) * 100.0) / 100.0);
		}
		if (preset.category == "Pad" || preset.category == "Strings")
			find("AmpAttack")->value = 600;
		if (preset.category == "Bass")
			find("SubLevel")->value = 70;
		if (preset.category == "Pluck")
			find("AmpSustain")->value = 0;
		if (preset.tags.contains("Dark") || preset.tags.contains("Warm"))
			find("FilterCutoff")->value = 1800;
		if (preset.tags.contains("Bright"))
			find("FilterCutoff")->value = 14000;
		if (preset.tags.contains("Ambient"))
			find("ReverbMix")->value = 65;
	}

	static bool matches(const var& args, const Identifier& field, const String& value)
	{
		return !args.hasProperty(field) || args[field].toString().equalsIgnoreCase(value);
	}

	static bool search(const String& text, const String& query)
	{
		for (const auto& token : StringArray::fromTokens(query, " ", ""))
			if (token.isNotEmpty() && !text.containsIgnoreCase(token))
				return false;
		return true;
	}

	Result browse(bool patches, const var& args, var& output) const
	{
		const int offset = args.getProperty("offset", 0);
		const auto query = args["query"].toString();
		int count = 0;
		Array<var> items;
		auto include = [&] { return count++ >= offset && items.size() < 8; };
		if (patches)
		{
			for (const auto& p : presets)
			{
				if (!matches(args, "bank", p.bank) || !matches(args, "category", p.category)
				    || !search(p.path() + " " + p.tags.joinIntoString(" "), query))
					continue;
				bool match = true;
				if (auto* tags = args["tags"].getArray())
					for (const auto& tag : *tags)
						match = match && p.tags.contains(tag.toString(), true);
				if (match && include())
					items.add(object({ { "path", p.path() }, { "tags", var(p.tags) } }));
			}
		}
		else
		{
			for (const auto& c : controls)
				if (matches(args, "section", c.section) && search(c.section + " " + c.label + " " + c.id, query)
				    && include())
					items.add(object({ { "id", c.id }, { "section", c.section }, { "label", c.label },
					                   { "unit", c.unit }, { "min", c.minimum }, { "max", c.maximum } }));
		}
		output = object({ { "total", count }, { "offset", offset }, { "items", items } });
		return Result::ok();
	}

	Result checkValues(const var& args, bool write)
	{
		const String key = write ? "changes" : "ids";
		StringArray seen;
		int index = 0;
		for (const auto& entry : *args[Identifier(key)].getArray())
		{
			const auto id = (write ? entry["id"] : entry).toString();
			const auto path = key + "[" + String(index++) + "]";
			auto* c = find(id);
			if (c == nullptr || seen.contains(id))
				return Result::fail(path + ": unknown or duplicate ID " + id + "; use search_controls");
			seen.add(id);
			if (write && ((double)entry["value"] < c->minimum || (double)entry["value"] > c->maximum))
				return Result::fail(path + ".value: " + id + " requires " + String(c->minimum) + ".."
				                    + String(c->maximum) + " " + c->unit);
		}
		return Result::ok();
	}

	Result registerTools(Registry& tools, bool readOnly)
	{
		const auto empty = JSON::fromString(R"({"type":"object","properties":{},"additionalProperties":false})");
		auto list = [this](const Context&, const var&, var& out)
		{
			auto tags = characters;
			tags.removeString("Raw");
			tags.addArray(textures);
			out = object({ { "sections", var(sections) }, { "controlCount", (int)controls.size() },
			               { "banks", var(banks) }, { "categories", var(categories) }, { "tags", var(tags) },
			               { "presetCount", (int)presets.size() } });
			return Result::ok();
		};
		if (auto r = tools.add("list_sections", "List sections, banks, categories, available tags and counts.",
		                       empty, {}, list, { true }); r.failed())
			return r;

		const auto controlSearch = JSON::fromString(R"({"type":"object","properties":{
			"query":{"type":"string"},"section":{"type":"string"},"offset":{"type":"integer","minimum":0}},
			"additionalProperties":false})");
		const auto presetSearch = JSON::fromString(R"({"type":"object","properties":{
			"query":{"type":"string"},"bank":{"type":"string"},"category":{"type":"string"},
			"tags":{"type":"array","items":{"type":"string"},"maxItems":14},
			"offset":{"type":"integer","minimum":0}},"additionalProperties":false})");
		for (const bool patches : { false, true })
		{
			auto callback = [this, patches](const Context&, const var& args, var& out)
			{
				return browse(patches, args, out);
			};
			auto r = tools.add(patches ? "search_presets" : "search_controls",
			    patches ? "Find preset paths by keywords, exact bank/category and ALL tags. Eight per page; offset from 0."
			            : "Find IDs and native ranges by keywords or exact section. Eight per page; offset from 0.",
			    patches ? presetSearch : controlSearch, {}, callback, { true });
			if (r.failed())
				return r;
		}

		const auto readSchema = JSON::fromString(R"({"type":"object","properties":{
			"ids":{"type":"array","items":{"type":"string"},"minItems":1,"maxItems":16}},
			"required":["ids"],"additionalProperties":false})");
		const auto writeSchema = JSON::fromString(R"({"type":"object","properties":{
			"changes":{"type":"array","items":{"type":"object","properties":{
			"id":{"type":"string"},"value":{"type":"number"}},"required":["id","value"],
			"additionalProperties":false},"minItems":1,"maxItems":16}},
			"required":["changes"],"additionalProperties":false})");
		for (const bool write : { false, true })
		{
			if (write && readOnly)
				return Result::ok();
			auto access = [this, write](const Context&, const var& args, var& out)
			{
				Array<var> values;
				for (const auto& item : *args[write ? "changes" : "ids"].getArray())
				{
					auto& c = *find((write ? item["id"] : item).toString());
					if (write)
						c.value = item["value"];
					values.add(object({ { "id", c.id }, { "value", c.value }, { "unit", c.unit } }));
				}
				out = object({ { "values", values } });
				return Result::ok();
			};
			auto check = [this, write](const var& args) { return checkValues(args, write); };
			auto r = tools.add(write ? "set_values" : "get_values",
			    write ? "Edit discovered IDs in native units in one batch." : "Read selected IDs from search_controls.",
			    write ? writeSchema : readSchema, {}, access, { !write, hise::mcp::Confirmation::Never }, check);
			if (r.failed())
				return r;
		}

		const auto path = JSON::fromString(R"({"type":"object","properties":{"path":{"type":"string"}},
			"required":["path"],"additionalProperties":false})");
		auto checkPath = [this](const var& args)
		{
			return findPreset(args["path"].toString()) != nullptr ? Result::ok()
			    : Result::fail("Unknown preset path; use search_presets and the exact Bank/Category/Preset path");
		};
		auto loadPatch = [this](const Context&, const var& args, var& out)
		{
			load(*findPreset(args["path"].toString()));
			out = object({ { "path", args["path"] }, { "controlsReplaced", (int)controls.size() } });
			return Result::ok();
		};
		return tools.add("load_preset", "Replace the whole patch using the exact path from search_presets.",
		                 path, {}, loadPatch, {}, checkPath);
	}
};
}
