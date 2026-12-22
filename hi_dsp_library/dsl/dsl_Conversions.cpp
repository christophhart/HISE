namespace scriptnode
{
namespace dsl
{

bool Evaluator::compatible(Unit a, Unit b)
{
	if (a == b || a == Unit::None || b == Unit::None || (normalised(a) && normalised(b))) return true;
	auto ratio = [](Unit u) { return u == Unit::Gain || u == Unit::Pitch; };
	return (a == Unit::Percent && ratio(b)) || (b == Unit::Percent && ratio(a));
}

// A domain is either a unit literal or an optionally typed numerical range. Only a
// custom formula can use $any. The language never searches for multi-hop conversions.
void Evaluator::convert(GraphAST::Expression& node, const metadata::Catalogue& catalogue)
{
	struct Domain
	{
		Unit unit = Unit::None;
		Property bounds;
		var interval;
		bool literal = false;
	};
	auto domain = [&]()
	{
		Domain d;
		if (currentType == T::dollar)
		{
			d.literal = true;
			d.unit = readUnit(true);
			return d;
		}
		auto it = ast.constants.find(currentValue.toString());
		if (currentType == T::identifier && it != ast.constants.end() && it->second.kind == Constant::Range)
		{
			if (it->second.declaredAt >= expression.body.offset) fail("Declare range before use");
			Transform use{ it->second };
			skip();
			if (matchIf(T::lessThan))
			{
				do { use.arguments.add(number()); } while (matchIf(T::comma));
				if (!matchIf(T::greaterThan)) fail("Expected '>' after range arguments");
			}
			if (use.arguments.size() != use.body.formals.size()) fail("Wrong range arity");
			Evaluator(ast, use).range(d.bounds, d.interval, &d.unit);
		}
		else range(d.bounds, d.interval, &d.unit, true);
		return d;
	};
	const bool symbolic = expression.arguments.isEmpty() && !expression.body.formals.isEmpty();
	auto from = domain();
	if (!matchIf(T::arrow)) fail("Expected '->' after source domain");
	const auto start = location.location;
	const int offset = getOffset();
	auto look = static_cast<const TokenIterator<T>&>(*this);
	look.skipToBoundary({ T::arrow });
	const bool custom = look.currentType == T::arrow;
	String code;
	if (custom)
	{
		skipToBoundary({ T::arrow });
		Transform body = expression;
		body.body.content = String(start, location.location).trim();
		body.body.offset += offset;
		const int formal = expression.body.formals.indexOf(body.body.content);
		if (formal >= 0)
		{
			auto it = expression.formulas.find(formal);
			if (it != expression.formulas.end()) code = it->second;
			else if (!symbolic) fail("Expected an expression argument: " + body.body.content);
		}
		else
		{
			if (!expression.formulas.empty()) fail("Expected scalar arguments in formula");
			code = Evaluator(ast, body).formula();
		}
		skip();
	}
	const auto to = domain();
	if (!isEOF()) fail("Unexpected token after conversion");
	node.inputUnit = from.unit;
	node.outputUnit = to.unit;
	if (custom)
	{
		if (!from.literal || !to.literal) fail("Custom conversions require unit literals");
		node.path = "control.cable_expr";
		node.typedFormula = true;
		node.properties.push_back({ "Code", code, node.offset });
	}
	else if ((from.literal && from.unit == Unit::None) || (to.literal && to.unit == Unit::None))
		fail("$any requires a custom expression");
	else if (!from.literal && normalised(to.unit))
	{
		if (!symbolic) rangeNode(node, from.bounds.value, from.interval, true);
		return;
	}
	else if (!to.literal && normalised(from.unit))
	{
		if (!symbolic) rangeNode(node, to.bounds.value, to.interval, false);
		return;
	}
	else
	{
		if (from.unit == Unit::None || to.unit == Unit::None) fail("Conversion requires a unit on each domain");
		if (compatible(from.unit, to.unit))
		{
			if (!from.literal || !to.literal) fail("Unit assertions require unit literals");
			node.path = "$assertUnit";
			return;
		}
		const auto* record = catalogue.find("control.converter");
		const auto* mode = record ? record->conversion(from.unit, to.unit) : nullptr;
		if (!mode) fail("Invalid conversion from $" + unitName(from.unit) + " to $" + unitName(to.unit));
		node.path = "control.converter";
		node.properties.push_back({ "Mode", mode->mode, node.offset, Property::Symbol });
		if (!from.literal || from.unit == Unit::MidiNorm)
		{
			// The legacy Midi2Freq editor shows 0..127, but the native formula multiplies by 127.
			// Only typed shorthand supplies the actual 0..1 numeric contract to matching inputs.
			const auto bounds = from.literal ? var(Array<var>{ 0.0, 1.0 }) : from.bounds.value;
			Property input{ "Value", {}, node.offset };
			input.fields.push_back({ "Range", bounds, node.offset });
			input.fields.push_back({ "Interval", from.interval.isVoid() ? var(0) : from.interval, node.offset });
			node.properties.push_back(std::move(input));
		}
	}
	if (normalised(to.unit))
	{
		auto& adapter = node.outputs.emplace_back().emplace_back();
		adapter.reference = false;
		adapter.path = "control.normaliser";
		adapter.offset = node.offset;
		adapter.scope = node.scope;
	}
}

} // namespace dsl
} // namespace scriptnode
