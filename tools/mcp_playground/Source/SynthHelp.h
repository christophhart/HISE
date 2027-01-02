#pragma once

namespace
{
/** The manual describes the shared model, not a particular mount or its current state. */
hise::mcp::Resources synthHelp(bool large = false)
{
	hise::mcp::Resources pages {
		{ "hise://playground/synth/overview", "Playground Synth: structure",
		  "Start here for the instrument layout, what the simulator models and where to find values.",
		  "text/markdown", R"md(# Playground Synth

The playground models a patch as three independent numbers. Think of them as three sections:

- Tone: FilterCutoff controls brightness.
- Space: ReverbMix controls the balance of dry sound and reverb.
- Output: Volume controls the overall level.

These are conceptual roles, not a DSP wiring diagram. This simulator stores values but does not
render audio or model oscillators, envelopes, modulation, filter slopes or reverb decay.

The manual is shared. Piano and Bass mounts are identity examples, not different synthesis engines.
The external mount tools report identity, not live settings. In the embedded prompt simulator,
get_values reads the current patch. A new prompt starts a fresh synth at Init.

See hise://playground/synth/controls for adjustment advice and hise://playground/synth/presets
for the two complete patches. Preset settings are reference values, not a live reading.
See hise://playground/synth/sequencer for note timing and simulated playback.
)md" },
		{ "hise://playground/synth/controls", "Playground Synth: controls",
		  "Map darker, brighter, distant, dry or quieter to control IDs, ranges and example adjustments.",
		  "text/markdown", R"md(# Control reference

All three values run from 0 to 1 inclusive. Divide a percentage by 100: 45% is 0.45.
The simulator defines no conversion to Hz or dB.

## FilterCutoff - tone
Lower values represent a darker, more muted tone. Higher values represent a brighter tone.
For a darker patch without more space, try lowering just FilterCutoff from 0.75 to 0.45.

## ReverbMix - space
0 represents fully dry, 1 fully wet. Raise this for a more distant sound or reduce it for a
closer, clearer sound. This changes the balance, not the length of the reverb tail.

## Volume - output
Lower this for a quieter patch without changing the tone or wet/dry balance. 0 represents silence.
Volume is not a separate reverb level. If only the effect should be more prominent, use ReverbMix.

In the embedded simulator, set_values changes just the supplied IDs. For example,
`{"values":{"FilterCutoff":0.45,"ReverbMix":0.35}}` leaves Volume unchanged.
These are examples, not a request to edit the patch.
)md" },
		{ "hise://playground/synth/presets", "Playground Synth: presets",
		  "Compare Init and Dark Fantasy, including exact values and what a preset load replaces.",
		  "text/markdown", R"md(# Preset comparison

| Preset | FilterCutoff | ReverbMix | Volume |
| --- | ---: | ---: | ---: |
| Init | 0.75 | 0.25 | 0.50 |
| Dark Fantasy | 0.20 | 0.70 | 0.40 |

Compared with Init, Dark Fantasy is designed to sound darker, wetter and a little quieter.
For its tone alone, copy FilterCutoff = 0.20 rather than loading the entire preset.

In the embedded simulator, load_preset asks for confirmation and replaces all three controls.
Loading Init restores the initial values; it does not undo just the last change. The simulator
has no preset saving. Use get_values for live settings rather than inferring them from this table.
)md" },
		{ "hise://playground/synth/sequencer", "Playground Synth: sequencer",
		  "Build a single line of MIDI notes using absolute ticks and interpret the simulated piano roll.",
		  "text/markdown", R"md(# Sequencer

In --prompt and --serve, play_notes previews one 4/4 bar. No audio, MIDI output or file is produced.
Pass a notes array with 1 to 16 records. Each record requires exactly four integers:

- note: MIDI pitch 0..127. Middle C is 60 (C4). An octave is 12 semitones.
- start: absolute tick from the start of the bar, 0..3839, not a delay from the previous note.
- length: duration in ticks, at least 1. The last note must end by tick 3840.
- velocity: attack strength 1..127. Use 100 for an even exercise unless specified otherwise.

A quarter is 960 ticks, an eighth 480, a sixteenth 240. A note ends at start + length.
Submit notes in order. The next start must be at or after the previous end. Gaps are rests.
For a one-octave ascending major scale, add 0, 2, 4, 5, 7, 9, 11, 12 to the starting pitch.

The preview has 16 columns. X marks an onset, - a continuation, * multiple onsets of one pitch
in a column, and . an empty cell. The grid is approximate; validation uses exact ticks.
)md" }
	};
	if (large)
	{
		pages[0].description = "Large virtual analogue synth layout and discovery workflow.";
		pages[0].text = R"md(# Large playground synth

Two oscillators plus noise and sub feed a filter and amplitude stage. Two envelopes, two LFOs
and eight modulation slots shape the sound. Effects and global output finish the patch.
This is a parameter simulation, not a DSP engine. list_sections returns the catalog structure.
Use search_controls for IDs and native units, then get_values for live values. Use search_presets
for the factory library. Each command starts with the same initial patch.
)md";
		pages[1].description = "Distinguish envelope, filter, compressor and effects controls; native units.";
		pages[1].text = R"md(# Controls

For a softer note onset increase AmpAttack in ms. FilterAttack changes the brightness envelope,
not the amplitude. FilterEnvelopeAmount determines its influence. CompressorAttack controls how
quickly compression engages. Curve controls change shape rather than duration.
Lower FilterCutoff in Hz for a darker tone. ReverbMix is a percentage from 0 to 100, not a fraction.
ReverbDecay changes tail duration in seconds. Volume is the global output in dB.
Use short keywords such as attack or reverb in search_controls. Read before editing; set_values
accepts up to 16 unique IDs and absolute values in the units reported for each control.
)md";
		pages[2].description = "Browsing banks, categories, optional tags and unambiguous preset paths.";
		pages[2].text = R"md(# Preset library

Use list_sections for banks, categories and tag vocabulary. Each preset has a Bank/Category/Preset
path. Names repeat across banks. Tags are optional. search_presets matches all requested tags;
query matches space-separated keywords across the path and tags, ignoring case. Omit filters to
browse. Advance offset by 8 to page. Return paths for recommendations. Only load a preset on an
explicit request; the user must confirm before the entire patch is replaced.
)md";
	}
	return pages;
}
}
