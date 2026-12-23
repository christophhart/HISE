namespace scriptnode
{
namespace dsl
{

// Read a captured body independently of the graph grammar. No expression compiler or live DSP objects.
struct Evaluator : TokenIterator<GraphToken>
{
	using T = GraphToken;
	using Constant = GraphAST::Constant;
	using Transform = GraphAST::Transform;
	using Property = GraphAST::Property;

	Evaluator(const GraphAST& source, const Transform& use) :
		TokenIterator<T>(use.body.content), ast(source), expression(use) {}

	[[noreturn]] void fail(const String& message) const
	{
		throw TokenLocation::Error{ expression.body.offset + getOffset(), message };
	}

	var lookup(const String& name) const
	{
		const int index = expression.body.formals.indexOf(name);
		if (index >= 0) return expression.arguments.isEmpty() ? var() : expression.arguments[index];
		auto it = ast.constants.find(name);
		if (it == ast.constants.end()) return {};
		if (it->second.declaredAt >= expression.body.offset) fail("Declare constant before use: " + name);
		if (it->second.kind != Constant::Value) fail("Expected a literal constant: " + name);
		return it->second.literal;
	}

	var number()
	{
		const bool negative = matchIf(T::minus);
		if (!negative) matchIf(T::plus);
		var value;
		// During declaration checks a formal is symbolic. Check its numerical constraints at use sites.
		if (currentType == T::identifier && expression.arguments.isEmpty()
		    && expression.body.formals.contains(currentValue.toString()))
		{
			skip();
			return {};
		}
		if (currentType == T::literal) value = currentValue;
		else if (currentType == T::identifier) value = lookup(currentValue.toString());
		if (!(value.isInt() || value.isInt64() || value.isDouble()) || !std::isfinite((double)value))
			fail("Expected a numeric literal or earlier numeric constant");
		skip();
		return negative ? var(-(double)value) : value;
	}

	using Unit = metadata::Unit;

	Unit readUnit(bool allowAny = false)
	{
		if (!matchIf(T::dollar) || currentType != T::identifier) fail("Expected a $unit");
		auto name = currentValue.toString();
		auto unit = metadata::parseUnit(name);
		if (allowAny && name == "any") unit = Unit::None;
		else if ((int)unit <= 0) fail("Unknown unit: $" + name);
		skip();
		return unit;
	}

	void range(Property& result, var& interval, Unit* unit = nullptr, bool domain = false)
	{
		Array<var> values;
		do { values.add(number()); } while (matchIf(T::range));
		if (values.size() < 2 || values.size() > 3) fail("Expected two or three range bounds");
		const auto a = (double)values.getFirst(), b = (double)values.getLast();
		if (std::none_of(values.begin(), values.end(), [](const var& v) { return v.isVoid(); }))
		{
			if (a == b) fail("Expected distinct range bounds");
			if (values.size() == 3 && !((double)values[1] > jmin(a, b) && (double)values[1] < jmax(a, b)))
				fail("Midpoint outside range");
		}
		if (currentType == T::dollar)
		{
			const auto u = readUnit();
			if (unit) *unit = u;
		}
		if (matchIf(T::comma))
		{
			if (!expression.body.braced) fail("Use braces for a range with Interval");
			if (currentType != T::identifier || currentValue.toString() != "Interval") fail("Expected Interval");
			skip();
			if (!matchIf(T::colon)) fail("Expected ':' after Interval");
			interval = number();
			if (!interval.isVoid() && (double)interval <= 0) fail("Range interval must be positive");
		}
		if (!isEOF() && !(domain && currentType == T::arrow)) fail("Unexpected token in range");
		result.value = var(values);
	}

	Constant::Kind classify() const
	{
		if (expression.body.kind != Constant::Anonymous) return expression.body.kind;
		if (matchesAny(T::addAssign, T::subAssign) || matchesAny(T::mulAssign, T::divAssign)) return Constant::Operator;
		auto scan = static_cast<const TokenIterator<T>&>(*this);
		scan.skipToBoundary({ T::arrow });
		if (scan.currentType == T::arrow) return Constant::Convert;
		auto ranges = static_cast<const TokenIterator<T>&>(*this);
		ranges.skipToBoundary({ T::range });
		return ranges.currentType == T::range ? Constant::Range : Constant::Formula;
	}

	String formula()
	{
		String result, delimiters;
		auto start = program.getCharPointer();
		bool member = false;
		if (isEOF()) fail("Empty expression");
		while (!isEOF())
		{
			if (matchesAny(T::openParen, T::openBracket)) delimiters << (currentType == T::openParen ? ")" : "]");
			else if (matchesAny(T::closeParen, T::closeBracket))
			{
				if (!delimiters.endsWith(currentType)) fail("Mismatched expression delimiter");
				delimiters = delimiters.dropLastCharacters(1);
			}
			else if (currentType == T::semicolon)
			{
				result << String(start, location.location);
				skip();
				if (!isEOF()) fail("Expected one expression");
				start = location.location;
			}
			else if (matchesAny(T::openBrace, T::closeBrace, T::range)) fail("Unexpected expression delimiter");
			else if (currentType == T::identifier && !member)
			{
				auto value = lookup(currentValue.toString());
				if (!value.isVoid())
				{
					result << String(start, location.location) << "(" << JSON::toString(value, true, 17) << ")";
					start = p;
				}
			}
			if (isEOF()) break;
			member = currentType == T::dot;
			skip();
		}
		if (delimiters.isNotEmpty()) fail("Unclosed expression delimiter");
		result << String(start, location.location);
		if (result.trim().isEmpty()) fail("Empty expression");
		return result.trim();
	}

	void arithmetic(GraphAST::Expression& node, bool cable)
	{
		const auto op = currentType;
		if (!(matchesAny(T::addAssign, T::subAssign) || matchesAny(T::mulAssign, T::divAssign)))
			fail("Expected +=, -=, *= or /=");
		skip();
		auto operandValue = number();
		if (!isEOF()) fail("Expected a single arithmetic operand");
		if (operandValue.isVoid()) return;
		double value = operandValue;
		if (op == T::divAssign && value == 0) fail("Division by zero");
		// Capture the authored operation before cable scaling or reciprocal lowering.
		const auto symbol = op == T::addAssign ? "+" : op == T::subAssign ? "-" : op == T::mulAssign ? "*" : "/";
		node.operatorTitle = String(symbol) + String(value);
		if (cable)
		{
			node.path = "control.pma";
			node.inferScaling = true;
			if (op == T::divAssign) value = 1.0 / value;
			if (op == T::subAssign) value = -value;
			if (!std::isfinite(value)) fail("Non-finite arithmetic operand");
			Property operand{ op == T::addAssign || op == T::subAssign ? "Add" : "Multiply", value, node.offset };
			if (std::abs(value) > 1.0)
			{
				Array<var> bounds{ jmin(-1.0, value), jmax(1.0, value) };
				operand.fields = { { "Range", var(bounds), node.offset }, { "Value", value, node.offset } };
				operand.value = var();
			}
			node.properties.push_back(std::move(operand));
		}
		else
		{
			// math.div mutes non-positive divisors. Use the reciprocal for negative division.
			if (op == T::divAssign && value < 0)
			{
				value = 1.0 / value;
				node.path = "math.mul";
			}
			else node.path = op == T::addAssign ? "math.add" : op == T::subAssign ? "math.sub"
			               : op == T::mulAssign ? "math.mul" : "math.div";
			if (!std::isfinite((float)value)) fail("Arithmetic operand outside float range");
			node.properties.push_back({ "Value", value, node.offset });
		}
	}

	static void rangeNode(GraphAST::Expression& node, const var& bounds, const var& step, bool inverse)
	{
		node.path = inverse ? "control.minmax2norm" : "control.minmax";
		const auto& values = *bounds.getArray();
		const double a = values.getFirst(), b = values.getLast();
		const auto lo = jmin(a, b), hi = jmax(a, b);
		auto set = [&](const String& id, double value, double lower, double upper)
		{
			Property p{ id, value, node.offset };
			if (lower < 0 || upper > 1)
			{
				Array<var> editable{ jmin(0.0, lower), jmax(1.0, upper) };
				p.fields = { { "Range", var(editable), node.offset }, { "Value", value, node.offset } };
				p.value = var();
			}
			node.properties.push_back(std::move(p));
		};
		set("Minimum", lo, lo, hi);
		set("Maximum", hi, lo, hi);
		if (values.size() == 3)
		{
			NormalisableRange<double> r(lo, hi);
			r.setSkewForCentre((double)values[1]);
			if (r.skew < 0.1 || r.skew > 10.0)
				throw TokenLocation::Error{ node.offset, "Range midpoint requires Skew outside 0.1 .. 10" };
			node.properties.push_back({ "Skew", r.skew, node.offset });
		}
		if (!step.isVoid()) set("Step", (double)step, 0, (double)step);
		if (a > b) node.properties.push_back({ "Polarity", 1, node.offset });
	}

	static bool normalised(Unit u) { return u == Unit::Norm || u == Unit::MidiNorm; }
	static bool compatible(Unit a, Unit b);
	void convert(GraphAST::Expression& node, const metadata::Catalogue& catalogue);

	void lower(GraphAST::Expression& node, bool cable, const metadata::Catalogue& catalogue)
	{
		switch (classify())
		{
		case Constant::Convert:
			if (!cable) fail("Conversion requires a cable");
			convert(node, catalogue);
			break;
		case Constant::Range:
		{
			if (!cable) fail("A range requires a cable or parameter context");
			Property bounds;
			var step;
			range(bounds, step, &node.inputUnit);
			rangeNode(node, bounds.value, step, true);
			break;
		}
		case Constant::Operator: arithmetic(node, cable); break;
		case Constant::Formula:
			node.path = cable ? "control.cable_expr" : "math.expr";
			node.properties.push_back({ "Code", formula(), node.offset });
#if HISE_DSL_EXPERIMENTAL
			// Only expose an exact, unsubstituted formula. Leave braces and padding in the document.
			if (expression.body.braced && expression.body.formals.isEmpty())
			{
				auto& code = node.properties.back();
				const auto& text = expression.body.content;
				const auto trimmed = text.trim();
				if (trimmed == code.value.toString() && !trimmed.contains("//") && !trimmed.contains("/*"))
				{
					code.literalRange = Range<int>::withStartAndLength(expression.body.offset + text.indexOf(trimmed),
					                                               trimmed.length());
					code.formulaBody = true;
				}
			}
#endif
			break;
		default: fail("A value constant cannot be used as a processing stage");
		}
	}

	const GraphAST& ast;
	const Transform& expression;
};

} // namespace dsl
} // namespace scriptnode
