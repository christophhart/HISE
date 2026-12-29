namespace scriptnode
{
namespace dsl
{

// Only the pilot factory projections live here. Property and parameter IDs retain their XML spelling.
struct NetworkHelpers
{
	using Data = snex::ExternalData;

	static String converter(const String& name, bool reverse = false)
	{
		using Pod = parameter::pod;
		const std::pair<const char*, Pod::TextValueConverters> units[] = {
			{ "hz", Pod::Frequency }, { "ms", Pod::Time }, { "tempo", Pod::TempoSync },
			{ "pan", Pod::Pan }, { "percent", Pod::NormalizedPercentage }, { "db", Pod::Decibel },
			{ "st", Pod::Semitones }, { "seconds", Pod::Seconds }, { "samples", Pod::Samples },
			{ "gain", Pod::Gain }, { "pitch", Pod::PitchRatio }, { "cents", Pod::Cents }, { "bpm", Pod::BPM },
			{ "midi", Pod::MidiNote }, { "midiNorm", Pod::NormalizedMidiNote }, { "norm", Pod::Normalized }
		};
		auto names = Pod::getTextValueConverterNames();
		for (const auto& unit : units)
		{
			if (reverse && name == names[unit.second]) return unit.first;
			if (!reverse && name == unit.first) return names[unit.second];
		}
		return {};
	}

	static void factoryInput(const GraphAST::Expression& node, const parameter::pod& info, GraphAST::Row& row)
	{
		row.name = info.getId();
		row.range = info.toRange();
		if (info.textConverter != parameter::pod::Undefined)
			row.unit = converter(parameter::pod::getTextValueConverterNames()[(int)info.textConverter], true);
		if (node.path != "control.converter" || row.name != "Value") return;
		using Logic = conversion_logic::dynamic;
		using Mode = Logic::Mode;
		const auto* mode = GraphAST::find(node.properties, "Mode");
		const int index = mode ? Logic::getConverterNames().indexOf(mode->value.toString()) : 0;
		if (index < 0) return;
		const auto m = (Mode)index;
		row.range.rng = Logic::inputRange(m);
		row.range.checkIfIdentity();
		switch (m)
		{
		case Mode::Freq2Ms:
		case Mode::Freq2Samples:
		case Mode::Freq2Norm: row.unit = "hz"; break;
		case Mode::Ms2Freq:
		case Mode::Ms2Samples:
		case Mode::Ms2BPM: row.unit = "ms"; break;
		case Mode::dB2Gain: row.unit = "db"; break;
		case Mode::St2Pitch: row.unit = "st"; break;
		default: break;
		}
	}

	static Data::DataType dataType(const String& plural)
	{
		auto result = Data::DataType::numDataTypes;
		Data::forEachType([&](auto t) { if (Data::getDataTypeName(t, true) == plural) result = t; });
		return result;
	}

	static bool isNodeProperty(const String& path, const String& key)
	{
		return key == "IsVertical" || (path == "container.soft_bypass" && key == "SmoothingTime");
	}

	static String spelling(const String& id) { return id.removeCharacters(" \t\r\n"); }

	static String optionConverter(const StringArray& labels)
	{
#if JUCE_MODULE_AVAILABLE_hi_zstd || HI_ZSTD_INCLUDED
		return hise::ValueToTextConverter::createForOptions(labels).toString();
#else
		ignoreUnused(labels);
		return {};
#endif
	}

	static bool serial(const String& path)
	{
		return path == "container.chain" || path == "container.modchain" || path == "container.soft_bypass"
		    || path == "container.offline" || path.startsWith("wrap.");
	}

	// Structural wrappers are DSL syntax, not standalone catalogue records.
	static String structuralWrapper(const String& name)
	{
		if (name.containsChar('.'))
			return {};

		if (name == "frame" || name == "fix_block")
			return "wrap." + name;

		const auto path = "container." + name;
		return serial(path) ? path : String();
	}

	static String wrapperPath(const String& name, const metadata::Catalogue& catalogue)
	{
		if (auto path = structuralWrapper(name); path.isNotEmpty())
			return path;

		const auto path = name.containsChar('.') ? name : "wrap." + name;

		if (path.startsWith("wrap."))
			if (auto record = catalogue.find(path); record && record->oversampling.enabled())
				return path;

		return {};
	}

	/** Resolve an authored factory after local, formal and imported names have been considered. */
	static Result checkFactory(const String& name, const metadata::Catalogue& catalogue)
	{
		if (name == "empty" || name == "container.chain" || name == "container.multi" || name == "container.split"
		    || wrapperPath(name, catalogue).isNotEmpty())
			return Result::ok();

		const auto path = name.containsChar('.') ? name : "wrap." + name;

		if (!catalogue.find(path))
			return Result::fail("Unknown node or reference: " + name);

		if (path.startsWith("wrap."))
			return Result::fail("No network binding for " + path);

		return Result::ok();
	}

	static String factoryPath(const GraphAST::Expression& node)
	{
		if (node.path == "wrap.fix_block")
		{
			if (auto p = GraphAST::find(node.properties, "BlockSize"))
				for (int size : { 8, 16, 32, 64, 128, 256 })
					if ((p->value.isInt() || p->value.isInt64()) && (int64)p->value == size)
						return "container.fix" + String(size) + "_block";
			return {};
		}
		if (node.path == "wrap.frame")
		{
			if (auto p = GraphAST::find(node.properties, "Channels"))
				if ((p->value.isInt() || p->value.isInt64()) && ((int64)p->value == 1 || (int64)p->value == 2))
					return "container.frame" + p->value.toString() + "_block";
			return {};
		}
		return node.xmlFactory.isEmpty() ? node.path : node.xmlFactory;
	}

	static bool readFactory(GraphAST::Expression& node, const String& path)
	{
		node.path = path;
		if (!path.startsWith("container.")) return path.containsChar('.');
		if (serial(path) || path == "container.multi" || path == "container.split" || path == "container.branch")
			return true;
		for (int size : { 8, 16, 32, 64, 128, 256 })
		{
			if (path != "container.fix" + String(size) + "_block") continue;
			node.path = "wrap.fix_block";
			node.properties.push_back({ "BlockSize", size });
			return true;
		}
		if (path == "container.frame1_block" || path == "container.frame2_block")
		{
			node.path = "wrap.frame";
			node.properties.push_back({ "Channels", path == "container.frame1_block" ? 1 : 2 });
			return true;
		}
		return false;
	}

	enum class PropertyTarget { Consumed, Nested, Attribute, Unsupported };

	static PropertyTarget propertyTarget(const String& path, const metadata::Node* record, const String& key)
	{
		if ((key == "Dynamic" && record && record->oversampling.enabled()) ||
		    (key == "Channels" && path == "wrap.frame") || (key == "BlockSize" && path == "wrap.fix_block") ||
		    (record && record->findParameter(key))) return PropertyTarget::Consumed;
		if ((record && record->findProperty(key)) || isNodeProperty(path, key)) return PropertyTarget::Nested;
		return isPresentation(key) ? PropertyTarget::Attribute : PropertyTarget::Unsupported;
	}

	static bool isPresentationEdit(const String& key)
	{
		// Bypass is serialized as an attribute but changes the sound.
		return key != "Bypassed" && isPresentation(key);
	}

	static bool isPresentation(const String& key)
	{
		return key == "Name" || key == "Comment" || key == "NodeColour" || key == "ShowParameters"
		    || key == "Folded" || key == "Locked" || key == "Bypassed" || key == "IsVertical";
	}
};

} // namespace dsl
} // namespace scriptnode
