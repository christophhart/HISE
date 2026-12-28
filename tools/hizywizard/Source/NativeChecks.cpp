// Included by Main.cpp only. These checks do not register or run HISE unit tests.

/** Setup: Reusable record schema with scalar alternatives, an enum and optional collections.
 *  Scenario: Project sparse and populated rows, then corrupt the tree and attempt reentry.
 *  Expected: Exact types, spelling, presence and order survive. Failures never publish partial data.
 */
static Result checkProjection()
{
	using K = ValidatedJSON::MetadataItem::Key;
	ValidatedJSON schema({ { K::id, "Rows" }, { K::type, "Array[JSON]" } });
	auto row = schema.addProperty({ { K::id, "Row" }, { K::type, "JSON" } });
	row.addProperty({ { K::id, "mode" }, { K::type, "enum:On,Off" },
	                  { K::optional, true }, { K::defaultValue, "Off" } });
	row.addProperty({ { K::id, "values" }, { K::type, "Array[int|double|String]" }, { K::optional, true } });
	auto child = row.addProperty({ { K::id, "child" }, { K::type, "JSON" }, { K::optional, true } });
	child.addProperty({ { K::id, "index" }, { K::type, "int" } });

	var input = JSON::parse(R"json([{}, {"mode":"Off","values":[]},
		{"mode":"On","values":[true,1,4294967296,1.0,"1"],"child":{"index":2}}])json");
	ValueTree restored;
	if (auto r = roundTrip(schema, input, restored); r.failed())
		return r;
	if (!restored.hasType("Rows") || restored.getNumChildren() != 3 || !restored.getChild(0).hasType("Row")
	    || restored.getChild(0).hasProperty("mode") || restored.getChild(1)["mode"].toString() != "Off")
		return Result::fail("Record types or explicit defaults changed");

	const auto& values = restored.getChild(2)["values"];
	if (values.size() != 5 || !values[0].isBool() || !values[1].isInt() || !values[2].isInt64()
	    || !values[3].isDouble() || !values[4].isString())
		return Result::fail("Primitive array types changed");

	var target("unchanged");
	auto rejects = [&](const ValueTree& tree)
	{
		return schema.readValueTree(target, tree).failed() && target.equalsWithSameType(var("unchanged"));
	};
	auto bad = restored.createCopy();
	bad.appendChild(ValueTree("Other"), nullptr);
	if (!rejects(bad) || !rejects(ValueTree("WrongRoot")))
		return Result::fail("Accepted wrong record or root type");
	bad = restored.createCopy();
	bad.getChild(2).appendChild(ValueTree("child"), nullptr);
	if (!rejects(bad))
		return Result::fail("Accepted duplicate child");
	bad = restored.createCopy();
	bad.getChild(1).setProperty("mode", "off", nullptr);
	if (!rejects(bad))
		return Result::fail("Accepted invalid enum spelling");

	ValueTree sentinel("Unchanged");
	auto output = sentinel;
	if (schema.writeValueTree(output, JSON::parse("[{}, {\"unknown\":1}]")).wasOk() || output != sentinel)
		return Result::fail("Invalid row changed write target");
	{
		ValidatedJSON::ScopedEvaluator outer(schema);
		auto alias = schema;
		if (alias.writeValueTree(output, input).wasOk() || output != sentinel || !rejects(restored))
			return Result::fail("Reentrant projection was not rejected");
	}
	return roundTrip(schema, JSON::parse("[{\"values\":[1]}]"), restored);
}

/** Setup: Values without a JSON representation and a mapped live comment.
 *  Scenario: Attempt native projections and resolve an unknown tag across a CRLF boundary.
 *  Expected: Rejected inputs leave targets unchanged; both span boundaries use the supplied map.
 */
static Result runNative()
{
	if (auto r = checkProjection(); r.failed())
		return r;

	using K = ValidatedJSON::MetadataItem::Key;
	for (auto type : { "function", "Signal", "String|JSON" })
	{
		ValidatedJSON schema({ { K::id, "Test" }, { K::type, "JSON" } });
		schema.addProperty({ { K::id, "value" }, { K::type, type } });
		var input(new DynamicObject());
		var value("text");
		if (String(type) == "function")
			value = var(var::NativeFunction([](const var::NativeFunctionArgs&) { return var(); }));
		else if (String(type) == "Signal")
			value = var(new VariantBuffer(8));
		input.getDynamicObject()->setProperty("value", value);
		ValueTree before("Sentinel");
		auto output = before;
		if (schema.writeValueTree(output, input).wasOk() || output != before)
			return Result::fail("Unexpected projection of " + String(type));
	}

	const String text = "/** Summary.\r\n * @bad text\r\n */";
	auto report = JavadocParser::parse(text, [](int offset)
	{
		UriLocation location;
		location.uri = "fixture.snex";
		location.charIndex = 100 + offset;
		return location;
	});
	if (report.findings.size() != 1)
		return Result::fail("Expected one mapped warning");
	const auto& finding = report.findings.getReference(0);
	const auto start = 100 + text.indexOf("@bad");
	if (finding.warning.uri != "fixture.snex" || finding.warning.charIndex != start
	    || finding.span.start.charIndex != start || finding.span.end.charIndex != start + 4)
		return Result::fail("Incorrect mapped diagnostic");
	return Result::ok();
}
