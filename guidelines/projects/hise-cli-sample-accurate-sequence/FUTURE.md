# Outstanding work - hise-cli-sample-accurate-sequence

### Initialization review

- The first-delivery scheduler argument is undecided; the illustrated `render` spelling is not an approved command specification.
- Later extensions have unresolved syntax and timing decisions: sample unit spelling (`smp`, `samples`, or another unit), mixed millisecond/sample rounding, simultaneous parameter/MIDI/reset ordering, exact duration and tails, and whether mid-stream reset is an explicit event.
- Later compatibility and integration decisions remain open: whole-chain state isolation, sharing the event specification with `snex_compiler`, which `createTest()` capabilities to support, and direct HiseScript access.

### Outstanding notes

### Full-chain investigation
- `POST /api/testing/e2e` drives UI interactions; `POST /api/testing/sequence` runs a real-time timer and captures live output through `recordOutput`. Neither exposes the existing offline renderer. HiseScript `Engine.renderAudio()` uses `AudioRendererBase`, which aligns MIDI sample timestamps to `HISE_EVENT_RASTER` and delivers block-relative offsets. Verify the alignment rule, shared resolved HISE/SNOB event positions and whether shorter chunks preserve full-chain processing and MIDI alignment.
- Verify synchronous DSP updates for both an interface control and a script FX parameter: the live REST `set_attribute` path requests asynchronous notifications, so trace whether either setter relies on the message thread to reach DSP. Verify actual route dispatch, audio suspension and locks before adopting the worker pattern. `AudioRendererBase` currently uses the active chain's rate and block size; explicit settings, WAV input and exact output length independent of the last MIDI event remain to be worked out.

### DriveVolume reference
`core.gain -> math.tanh -> core.gain`, with Drive default +6 dB (range -24 to +24 dB), Volume default -6 dB (range -24 to 0 dB), and fixed 10 ms smoothing. Use 48000 Hz, 64-frame blocks, mono and stereo, and exactly 2049 samples per channel. Initialize defaults at 0; set Drive +12 dB at 641; set Volume -12 dB and send NoteOn 60 velocity 96 at 1280; send NoteOff 60 at 1537. Positions 641 and 1537 can probe full-chain raster alignment without changing the output length. Illustrative extension syntax:

```text
/sequence
create "drive-test"
0smp play "input.wav"
641smp set DriveVolume.Drive 12
1280smp set DriveVolume.Volume -12
1280smp play C3 at 96 for 257smp
flush

render "drive-test" as "reference.wav" --sample-rate 48000 --block-size 64
```

### External roadmap
- `snex-graph-dsl#B6.5`: first consumer and maintainer review of scaling evidence, not a local milestone.
- `snex-network-to-snob#M5`: automated differential testing of generated networks. `snex-network-to-snob#D.library-parity`: systematic DSP implementation comparisons.
- `snex-workbench-retirement`: removal of legacy workbench dependencies.

## isolated-network-render - Deliver isolated-network offline rendering and scaling evidence

- Implement REST validation, scheduling, network processing and result reporting in HISE. Wire the existing hise-cli sequence mode to those REST calls and settle the CLI argument that chooses the Timer-based or offline scheduler. `render` is illustrative syntax, not a new CLI mode.
- Trace the interpreted path from `DspNetwork::Holder::getActiveNetwork()` and `DspNetwork::processBlock()` in `hi_scripting/scripting/scriptnode/api/DspNetwork.cpp`. Separately trace the loaded project DLL's actual processing and parameter dispatch; calling `processBlock()` twice does not prove native execution.
- Build independently observable probes of the authored graph and its actual lowering from `tools/snex_compiler/graph_tests/RawCables.snex` and `Conversions.snex`, rather than using composite-chain output. Feed silence into `math.add` with the observed value as the addend, or DC 1 into `math.mul`. Use an identity sink without smoothing, remapping or clipping unless mapping is under test; isolate branches in separate renders as needed. Declare an input range wide enough for clamp tests.
- Build a small external runner to replay each fixture against both backends. Save the fixture revision, sequence, render settings, backend evidence, expected and observed endpoints, maximum absolute and RMS error, failure count, and first failing channel/sample with values. Report results to the maintainer for `snex-graph-dsl#B6.5` review.

### Acceptance

Verify the sink first with a known nonzero constant above unity. The linear probe uses Script FX `ProbeFX`, network `RangeProbe`, and unsmoothed public parameter `Value`. Illustrative sequence and render settings:

```text
/sequence
create "range-sweep"
0smp set ProbeFX.Value 0
64smp set ProbeFX.Value 20
81smp set ProbeFX.Value 65
128smp set ProbeFX.Value 110
192smp set ProbeFX.Value 155
240smp set ProbeFX.Value 200
256smp set ProbeFX.Value 250
flush

render "range-sweep" as "interpreted.wav" --processor ProbeFX --network RangeProbe --backend interpreted --input silence --channels 2 --sample-rate 48000 --block-size 64 --samples 273
render "range-sweep" as "dll.wav" --processor ProbeFX --network RangeProbe --backend dll --input silence --channels 2 --sample-rate 48000 --block-size 64 --samples 273
```

- Linear `20 .. 200` normalization yields `0, 0, 0.25, 0.5, 0.75, 1, 1` from each event until the next. In `[64,128)`, process 17 frames with `Value` at 20, then 47 at 65; the final block is 17 frames. Frame 81 verifies off-grid timing.
- Inverse and skew: inversion gives `1 - y`; crossed bounds toggle direction; a non-central declared midpoint maps to 0.5. Check endpoints and clipping in both directions. Equal bounds give 0 below the bound and 1 at and above it; repeat inverted.
- Raw `|=>` versus scaled `=>`: drive 0, 0.5 and 1 into a non-identity target range. Raw preserves the numbers; scaled uses the declared mapping. Compare bare range normalization with explicit `control.minmax2norm` and legacy `control.normaliser` passthrough.
- Xfader sparse fan-out: retain the empty middle output and sweep all three slots. Observe `c`, `d`, and `e` separately; the last two follow the third output, not the second. Retain the structural check for two xfader unscalers.
- Native typed conversions: 100/1000 Hz yield 10/1 ms; `Freq2Norm` maps 10000 Hz to 0.5. Raw notes 69/81 through `0 .. 127` to `$midiNorm` and then `Midi2Freq` yield 440/880 Hz.
- Reverse and custom conversions: normalized 0/0.5/1 to `30 .. 500 .. 18000 $hz` yields 30/500/18000. Test `Half<20000>` at 10000 and the specialized `Limit<0.5>` expression. Compatible assertions add no extra scaling.
- Check every channel against independent expected values and compare interpreted and DLL renders sample by sample. Start with `abs(actual - expected) <= 1e-6 + 1e-6 * abs(expected)` and record justified fixture-specific exceptions. No time alignment or discarded transition samples.
- Include a same-sample double write, a block boundary, an off-grid event and a short final block. Repeat a render to detect retained state and exercise both backend orders. Missing DLL and unknown parameter must fail, not produce plausible audio.
