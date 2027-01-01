#pragma once

#include <JuceHeader.h>

static juce::Result registerPlaygroundTools(hise::mcp::Registry& registry)
{
	using namespace juce;
	using Context = hise::mcp::Context;

	const auto empty = JSON::fromString(R"({"type":"object","properties":{},"additionalProperties":false})");
	const auto numbers = JSON::fromString(R"({
		"type":"object",
		"properties":{"numbers":{"type":"array","items":{"type":"number"},"minItems":1}},
		"required":["numbers"],"additionalProperties":false
	})");
	const auto statistics = JSON::fromString(R"({
		"type":"object","properties":{"mean":{"type":"number"}},
		"required":["mean"],"additionalProperties":false
	})");
	const auto count = JSON::fromString(R"({
		"type":"object","properties":{"count":{"type":"integer"}},
		"required":["count"],"additionalProperties":false
	})");
	const auto delay = JSON::fromString(R"({
		"type":"object","properties":{"milliseconds":{"type":"integer","minimum":0,"maximum":60000}},
		"required":["milliseconds"],"additionalProperties":false
	})");

	// Both callbacks run under the same registry's execution gate.
	auto entries = std::make_shared<int64>(0);
	auto calculate = [entries](const Context& context, const var& input, var& output)
	{
		++*entries;
		double mean = 0.0;
		int n = 0;
		for (const auto& value : *input["numbers"].getArray())
		{
			if ((n & 255) == 0 && context.shouldStop())
				return Result::fail("Calculation cancelled or deadline exceeded");

			// Avoid overflow both in a running sum and in a difference of opposite signs.
			const auto x = (double)value;
			++n;
			if ((x < 0.0) == (mean < 0.0))
				mean += (x - mean) / n;
			else
				mean = mean * ((n - 1.0) / n) + x / n;
		}

		output = new DynamicObject();
		output.getDynamicObject()->setProperty("mean", mean);
		return Result::ok();
	};

	if (auto r = registry.add("calculate_statistics", "Calculate the arithmetic mean of a non-empty array.",
	                          numbers, statistics, calculate); r.failed())
		return r;

	auto readCount = [entries](const Context&, const var&, var& output)
	{
		output = new DynamicObject();
		output.getDynamicObject()->setProperty("count", *entries);
		return Result::ok();
	};

	if (auto r = registry.add("counter", "Read the number of calculate_statistics callback entries.",
	                          empty, count, readCount); r.failed())
		return r;

	auto broken = [](const Context&, const var&, var& output)
	{
		output = new DynamicObject();
		output.getDynamicObject()->setProperty("mean", "not a number");
		return Result::ok();
	};

	if (auto r = registry.add("broken_result", "Deliberately violate the output schema.",
	                          empty, statistics, broken); r.failed())
		return r;

	auto wait = [](const Context& context, const var& input, var& output)
	{
		const auto milliseconds = (int)input["milliseconds"];
		std::cout << "Wait entered: " << milliseconds << std::endl;
		if (milliseconds > 0 && context.wait(milliseconds))
			return Result::fail("Wait cancelled or deadline exceeded");

		output = input;
		return Result::ok();
	};

	return registry.add("wait", "Wait cooperatively for the requested milliseconds.", delay, delay, wait);
}
