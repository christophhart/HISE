namespace scriptnode
{
namespace dsl
{

/** Canonical structural DSL, not generated SNEX. Never invent reusable prototypes. */
struct Emitter : public PassBase
{
	std::map<String, String> imports;
	String spelling(const String& path) const
	{
		auto it = imports.find(path);
		return it == imports.end() ? path : it->second;
	}

	String emitCode(const GraphAST& ast)
	{
		String code;
		for (const auto& entry : imports) code << "import " << entry.second << ";" << newLine;
		for (const auto& entry : ast.declarations)
		{
			const auto& d = entry.second;
			code << (d.isInstance ? "define @" : "using ") << entry.first << " = ";
			code << emitNode(d.expression) << ";" << newLine;
		}
		if (!ast.declarations.empty()) code << newLine;
		code << "export" << newLine << "{" << newLine;
		for (const auto& p : ast.properties) code << "    " << property(p) << ";" << newLine;
		code << "    Graph:" << join(ast.graph, " -> ") << ";" << newLine;
		for (auto kind : { GraphAST::Row::Parameter, GraphAST::Row::External })
		{
			bool started = false;
			for (const auto& row : ast.rows)
			{
				if (row.kind != kind) continue;
				if (!started)
				{
					code << "    " << (kind == GraphAST::Row::Parameter ? "Parameters" : "ExternalData");
					code << ":" << newLine << "    {" << newLine;
					started = true;
				}
				code << "        " << NetworkHelpers::spelling(row.name);
				if (kind == GraphAST::Row::External) code << "[" << row.publicIndex << "]";
				else code << parameterFields(row);
				if (!row.outputs.empty()) code << arrow(row.outputs) << cable(row.outputs);
				code << ";" << newLine;
			}
			if (started) code << "    };" << newLine;
		}
		code << "};" << newLine;
		processed = true;
		return code;
	}

private:
	static String brackets(const StringArray& entries)
	{
		return entries.isEmpty() ? String() : "[" + entries.joinIntoString(", ") + "]";
	}

	static String parameterFields(const GraphAST::Row& row)
	{
		StringArray fields;
		if (NetworkHelpers::spelling(row.name) != row.name) fields.add("ID:" + JSON::toString(var(row.name), true));
		const auto& r = row.range.rng;
		auto number = [](double d) { return JSON::toString(var(d), true, 17); };
		if (!row.matchRange)
		{
			if (r.start != 0 || r.end != 1 || r.skew != 1 || row.range.inv)
			{
				String range = "Range:" + number(row.range.inv ? r.end : r.start) + " .. ";
				if (r.skew != 1) range << number(r.convertFrom0to1(0.5)) << " .. ";
				fields.add(range + number(row.range.inv ? r.start : r.end));
			}
			if (r.interval > 0) fields.add("Interval:" + number(r.interval));
		}
		if (row.unit.isNotEmpty()) fields.add("Unit:" + row.unit);
		if (row.matchRange ? !row.inheritDefault : row.defaultValue != r.start)
			fields.add("DefaultValue:" + number(row.defaultValue));
		if (row.value != row.defaultValue) fields.add("Value:" + number(row.value));
		return brackets(fields);
	}

	static String property(const GraphAST::Property& p)
	{
		String value;
		if (p.key == "ID") return "@" + p.value.toString();
		if (!p.fields.empty())
		{
			StringArray fields;
			for (const auto& field : p.fields) fields.add(property(field));
			return p.key + brackets(fields);
		}
		if (p.key == "Range" && p.value.isArray())
		{
			StringArray bounds;
			for (const auto& v : *p.value.getArray()) bounds.add(JSON::toString(v, true, 17));
			return "Range:" + bounds.joinIntoString(" .. ");
		}
		if (p.key == "NodeColour")
			value = "0x" + String::toHexString((int)p.value).toUpperCase().paddedLeft('0', 8);
		else if (p.kind == GraphAST::Property::Symbol)
			value = p.value.toString();
		else value = JSON::toString(p.value, true, 17);
		return p.key + ":" + value;
	}

	static bool rawArrow(const GraphAST::Outputs& outputs)
	{
		bool any = false;
		for (const auto& slot : outputs)
		{
			if (slot.empty()) continue;
			const auto& s = slot.front();
			if (slot.size() != 1 || s.reference || s.matchInput || s.path != "control.unscaler"
			    || !s.properties.empty() || s.next.size() != 1 || s.next.front().empty()
			    || s.next.front().front().matchInput) return false;
			any = true;
		}
		return any;
	}

	static const char* arrow(const GraphAST::Outputs& outputs)
	{
		if (rawArrow(outputs)) return " |=> ";
		for (const auto& slot : outputs)
			if (!slot.empty()) return slot.front().matchInput ? " <=> " : " => ";
		return " => ";
	}

	String cable(const GraphAST::Outputs& outputs) const
	{
		StringArray groups;
		const bool raw = rawArrow(outputs);
		for (const auto& group : outputs)
		{
			const auto& slot = raw && !group.empty() ? group.front().next.front() : group;
			StringArray targets;
			for (const auto& stage : slot)
			{
				String text;
				if (stage.reference)
				{
					text << "@" << stage.path;
					if (stage.localIndex >= 0) text << "[" << stage.localIndex << "]";
					else if (stage.parameter.isNotEmpty() && stage.parameter != "Value")
						text << "." << NetworkHelpers::spelling(stage.parameter);
				}
				else
				{
					StringArray fields;
					for (const auto& p : stage.properties) fields.add(property(p));
					if (stage.transform) text << "{ " << stage.transform->body.content << " }";
					else text << spelling(stage.path);
					text << brackets(fields);
				}
				if (!stage.next.empty()) text << arrow(stage.next) << cable(stage.next);
				targets.add(text);
			}
			groups.add(targets.isEmpty() ? "_" : targets.joinIntoString(", "));
		}
		auto body = groups.joinIntoString(" | ");
		if (outputs.size() == 1 && outputs.front().size() == 1
		    && (!raw || outputs.front().front().next.front().size() == 1)) return body;
		return "(" + body + ")";
	}

	String join(const GraphAST::Expression& e, const String& separator) const
	{
		StringArray terms;
		for (const auto& child : e.children) terms.add(emitNode(child));
		return terms.joinIntoString(separator);
	}

	String emitNode(const GraphAST::Expression& e) const
	{
		StringArray fields;
		if (e.explicitId) fields.add("@" + e.id);
		for (const auto& p : e.properties) fields.add(property(p));
		if (!e.rows.empty())
		{
			String parameters = "Parameters:{ ";
			for (const auto& row : e.rows)
			{
				parameters << NetworkHelpers::spelling(row.name) << parameterFields(row);
				if (!row.outputs.empty()) parameters << arrow(row.outputs) << cable(row.outputs);
				parameters << "; ";
			}
			fields.add(parameters + "}");
		}
		const auto props = brackets(fields);
		if (e.instanceReference) return "@" + e.path + props;
		if (e.path == "container.chain" && e.children.empty()) return "empty" + props;
		if (NetworkHelpers::serial(e.path))
			return e.stem() + props + ":(" + join(e, " -> ") + ")";
		if (e.path == "container.branch") return "(" + join(e, " ? ") + ")" + props;
		if (e.isContainer())
			return "(" + join(e, e.path == "container.multi" ? " | " : " + ") + ")" + props;
		auto text = e.transform ? "{ " + e.transform->body.content + " }" + props : spelling(e.path) + props;
		if (!e.outputs.empty()) text << arrow(e.outputs) << cable(e.outputs);
		return text;
	}
};

} // namespace dsl
} // namespace scriptnode
