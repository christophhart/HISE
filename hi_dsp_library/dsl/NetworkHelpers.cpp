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
			{ "pan", Pod::Pan }, { "percent", Pod::NormalizedPercentage }, { "db", Pod::Decibel }
		};
		auto names = Pod::getTextValueConverterNames();
		for (const auto& unit : units)
		{
			if (reverse && name == names[unit.second]) return unit.first;
			if (!reverse && name == unit.first) return names[unit.second];
		}
		return {};
	}

	static Data::DataType dataType(const String& plural)
	{
		auto result = Data::DataType::numDataTypes;
		Data::forEachType([&](auto t) { if (Data::getDataTypeName(t, true) == plural) result = t; });
		return result;
	}

	static bool isNodeProperty(const String& path, const String& key)
	{
		return key == "IsVertical" || (path == "container.soft_bypass" && key == "SmoothingTime")
		    || (path == "control.xfader" && (key == "Mode" || key == "NumParameters"))
		    || (path == "control.cable_expr" && (key == "Code" || key == "Debug"));
	}

	static String spelling(const String& id) { return id.removeCharacters(" \t\r\n"); }

	static bool serial(const String& path)
	{
		return path == "container.chain" || path == "container.modchain" || path == "container.soft_bypass"
		    || path == "container.offline" || path.startsWith("wrap.");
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
		if (node.path != "wrap.oversample") return node.path;
		const auto* p = GraphAST::find(node.properties, "Factor");
		if (p == nullptr) return "container.oversample2x";
		if (p->value.isInt() || p->value.isInt64())
			for (int factor : { 2, 4, 8, 16 })
				if ((int64)p->value == factor) return "container.oversample" + String(factor) + "x";
		return {};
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
		for (int factor : { 2, 4, 8, 16 })
		{
			if (path != "container.oversample" + String(factor) + "x") continue;
			node.path = "wrap.oversample";
			node.properties.push_back({ "Factor", factor });
			return true;
		}
		return false;
	}

	static bool isPresentation(const String& key)
	{
		return key == "Name" || key == "Comment" || key == "NodeColour" || key == "ShowParameters"
		    || key == "Folded" || key == "Bypassed" || key == "IsVertical";
	}
};

} // namespace dsl
} // namespace scriptnode
