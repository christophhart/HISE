# Outstanding work - hise-cli-sample-accurate-sequence

### Initialization review

- Decide command placement and flag syntax during hise-cli integration. Aim to reuse `snex_compiler process` conventions without depending on sequence mode or adding a scheduler switch.
- Later extensions have unresolved syntax and timing decisions: sample unit spelling (`smp`, `samples`, or another unit), mixed millisecond/sample rounding, simultaneous parameter/MIDI/reset ordering, exact duration and tails, and whether mid-stream reset is an explicit event.
- Later compatibility and integration decisions remain open: whole-chain state isolation, final sidecar schema details, which `createTest()` capabilities to support, and direct HiseScript access.

### Outstanding notes

### Full-chain investigation
- `POST /api/testing/e2e` drives UI interactions; `POST /api/testing/sequence` runs a real-time timer and captures live output through `recordOutput`. Neither exposes the existing offline renderer. HiseScript `Engine.renderAudio()` uses `AudioRendererBase`, which aligns MIDI sample timestamps to `HISE_EVENT_RASTER` and delivers block-relative offsets. Verify the alignment rule, shared resolved HISE/SNOB event positions and whether shorter chunks preserve full-chain processing and MIDI alignment.
- Verify synchronous DSP updates for both an interface control and a script FX parameter: the live REST `set_attribute` path requests asynchronous notifications, so trace whether either setter relies on the message thread to reach DSP. Verify actual route dispatch, audio suspension and locks before adopting the worker pattern. `AudioRendererBase` currently uses the active chain's rate and block size; spec discovery and validation, WAV input and exact output length independent of the last MIDI event remain to be worked out.

### DriveVolume reference
`core.gain -> math.tanh -> core.gain`, with Drive default +6 dB (range -24 to +24 dB), Volume default -6 dB (range -24 to 0 dB), and fixed 10 ms smoothing. Use the queried HISE specs and exactly 2049 samples per channel. Initialize defaults at 0; set Drive +12 dB at 641; set Volume -12 dB and send NoteOn 60 velocity 96 at 1280; send NoteOff 60 at 1537. Positions 641 and 1537 can probe full-chain raster alignment without changing the output length. Replay the resolved event metadata with identical input audio.

### External roadmap
- `snex-graph-dsl#B6.5`: first consumer and maintainer review of scaling evidence, not a local milestone.
- `snex-network-to-snob#M5`: automated differential testing of generated networks. `snex-network-to-snob#D.library-parity`: systematic DSP implementation comparisons.
- `snex-workbench-retirement`: removal of legacy workbench dependencies.

## M1 - Export resolved snex_compiler metadata and align events

- Export a JSON sidecar per reference WAV. Verify effective raster timestamps, ordering, both event lists and resolved specs without serializing source JS.

## M2 - Extend AudioRendererBase with duration and parameter scheduling

- Follow DebugRenderer. Keep existing consumers and MIDI dispatch intact. Allow explicit frame count with empty event lists. Split at parameter boundaries, apply writes synchronously with all-voice scope, then release scope before rendering. Check warmup, reset, trimming and cancellation.

## M3 - Expose processing specs and offline replay over REST

- Validate M1 metadata against live specs, resolve targets, verify actual backend and invoke M2. Report structured errors and unclipped float WAV results. Reject unsupported event types rather than silently dropping them.

## M4 - Integrate offline replay in hise-cli

- Query specs and submit metadata to M3. Prefer snex_compiler process conventions, not sequence mode. Decide command syntax here. Preserve JSON and agent reporting.

## M5 - Verify deterministic roundtrips and polyphonic automation

- Query HISE specs, generate a matching reference and replay via M4. Compare every sample, repeat runs and test partial blocks, simultaneous events and mixed MIDI/automation. Verify active and newly started voices on interpreted and DLL paths.

## isolated-network-render - M6: Deliver scaling evidence with isolated fixtures

- Use M5 for the following B6.5 probes. Retain the milestone ID for its existing downstream dependency.
- Trace the interpreted path from `DspNetwork::Holder::getActiveNetwork()` and `DspNetwork::processBlock()` in `hi_scripting/scripting/scriptnode/api/DspNetwork.cpp`. Separately trace the loaded project DLL's actual processing and parameter dispatch; calling `processBlock()` twice does not prove native execution.
- Build independently observable probes of the authored graph and its actual lowering from `tools/snex_compiler/graph_tests/RawCables.snex` and `Conversions.snex`, rather than using composite-chain output. Feed silence into `math.add` with the observed value as the addend, or DC 1 into `math.mul`. Use an identity sink without smoothing, remapping or clipping unless mapping is under test; isolate branches in separate renders as needed. Declare an input range wide enough for clamp tests.
- Build a small external runner to replay each fixture against both backends. Save the fixture revision, sequence, render settings, backend evidence, expected and observed endpoints, maximum absolute and RMS error, failure count, and first failing channel/sample with values. Report results to the maintainer for `snex-graph-dsl#B6.5` review.

### Acceptance

Verify the sink first with a known nonzero constant above unity. The linear probe uses Script FX `ProbeFX`, network `RangeProbe`, and unsmoothed public parameter `Value`. For an illustrative queried block size of 64, render 273 frames of silence with requested offsets `[0, 64, 81, 128, 192, 240, 256]` and values `[0, 20, 65, 110, 155, 200, 250]`. Replay the same resolved metadata for interpreted and DLL runs. Adapt boundary probes and duration to the actual block size.

- Linear `20 .. 200` normalization yields `0, 0, 0.25, 0.5, 0.75, 1, 1` from each event until the next. Frame 81 tests off-grid scheduling. With the standard 8-sample raster and HISE's nearest-grid alignment, the effective offset is 80: in `[64,128)`, expect 16 frames at `Value` 20, then 48 at 65. The final block contributes 17 output frames.
- Inverse and skew: inversion gives `1 - y`; crossed bounds toggle direction; a non-central declared midpoint maps to 0.5. Check endpoints and clipping in both directions. Equal bounds give 0 below the bound and 1 at and above it; repeat inverted.
- Raw `|=>` versus scaled `=>`: drive 0, 0.5 and 1 into a non-identity target range. Raw preserves the numbers; scaled uses the declared mapping. Compare bare range normalization with explicit `control.minmax2norm` and legacy `control.normaliser` passthrough.
- Xfader sparse fan-out: retain the empty middle output and sweep all three slots. Observe `c`, `d`, and `e` separately; the last two follow the third output, not the second. Retain the structural check for two xfader unscalers.
- Native typed conversions: 100/1000 Hz yield 10/1 ms; `Freq2Norm` maps 10000 Hz to 0.5. Raw notes 69/81 through `0 .. 127` to `$midiNorm` and then `Midi2Freq` yield 440/880 Hz.
- Reverse and custom conversions: normalized 0/0.5/1 to `30 .. 500 .. 18000 $hz` yields 30/500/18000. Test `Half<20000>` at 10000 and the specialized `Limit<0.5>` expression. Compatible assertions add no extra scaling.
- Check every channel against independent expected values and compare interpreted and DLL renders sample by sample. Start with `abs(actual - expected) <= 1e-6 + 1e-6 * abs(expected)` and record justified fixture-specific exceptions. No time alignment or discarded transition samples.
- Include a same-sample double write, a block boundary, an off-grid event and a short final block. Repeat a render to detect retained state and exercise both backend orders. Missing DLL and unknown parameter must fail, not produce plausible audio.
