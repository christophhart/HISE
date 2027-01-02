#pragma once

namespace
{
/** One disposable monophonic bar. The display is approximate; validation uses exact ticks. */
struct PlaygroundSequencer
{
	static juce::Result checkTiming(const juce::var& input)
	{
		int end = 0, index = 0;
		for (const auto& note : *input["notes"].getArray())
		{
			const auto path = "notes[" + juce::String(index++) + "]";
			const int start = note["start"];
			if (start < end)
				return juce::Result::fail(path + ".start: must be at least " + juce::String(end)
				                          + " (ordered notes, no overlap)");
			end = start + (int)note["length"];
			if (end > 3840)
				return juce::Result::fail(path + ".length: must end by tick 3840; maximum "
				                          + juce::String(3840 - start));
		}
		return juce::Result::ok();
	}

	static juce::String render(const juce::var& notes)
	{
		using namespace juce;
		String roll;
		for (int pitch = 127; pitch >= 0; --pitch)
		{
			char cells[] = "................";
			bool used = false;
			for (const auto& note : *notes.getArray())
			{
				if ((int)note["note"] != pitch)
					continue;
				used = true;
				const int start = note["start"];
				const int end = start + (int)note["length"];
				const int first = start / 240;
				cells[first] = cells[first] == 'X' || cells[first] == '*' ? '*' : 'X';
				for (int i = first + 1; i * 240 < end; ++i)
					cells[i] = '-';
			}
			if (used)
			{
				const auto label = MidiMessage::getMidiNoteName(pitch, true, true, 4);
				roll << label.paddedLeft(' ', 4) << " |" << cells << "|\n";
			}
		}
		return roll + "     |1...2...3...4...|";
	}

	static juce::Result add(hise::mcp::Registry& registry)
	{
		using namespace juce;
		const auto input = JSON::fromString(R"({
			"type":"object","properties":{"notes":{"type":"array","minItems":1,"maxItems":16,
			"items":{"type":"object","properties":{
				"note":{"type":"integer","minimum":0,"maximum":127,"description":"MIDI pitch; middle C = 60"},
				"start":{"type":"integer","minimum":0,"maximum":3839,"description":"Absolute tick from bar start"},
				"length":{"type":"integer","minimum":1,"maximum":3840,"description":"Duration in ticks"},
				"velocity":{"type":"integer","minimum":1,"maximum":127}},
				"required":["note","start","length","velocity"],"additionalProperties":false}}},
			"required":["notes"],"additionalProperties":false
		})");
		const auto output = JSON::fromString(R"({
			"type":"object","properties":{"numNotes":{"type":"integer"},"endTick":{"type":"integer"},
			"pianoRoll":{"type":"string"},"simulated":{"type":"boolean"}},
			"required":["numNotes","endTick","pianoRoll","simulated"],"additionalProperties":false
		})");
		auto play = [](const hise::mcp::Context&, const var& args, var& result)
		{
			const auto& notes = args["notes"];
			const auto& last = notes[notes.size() - 1];
			const auto roll = render(notes);
			result = new DynamicObject();
			auto* object = result.getDynamicObject();
			object->setProperty("numNotes", notes.size());
			object->setProperty("endTick", (int)last["start"] + (int)last["length"]);
			object->setProperty("pianoRoll", roll);
			object->setProperty("simulated", true);
			std::cout << "Simulated piano roll (sixteenths):\n" << roll << std::endl;
			return Result::ok();
		};
		return registry.add("play_notes", "Simulate one 4/4 bar as a piano roll, no sound. Ordered notes, no overlap. "
		                    "960 ticks per quarter, 240 per sixteenth. End by tick 3840.",
		                    input, output, play, { false, hise::mcp::Confirmation::Never }, checkTiming);
	}
};
}
