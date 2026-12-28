> Original proposal - read-only historical reference.
> The actual implementation is subject to change. Consult PLAN.md and SPEC.md for current requirements.
> Do not update this snapshot during implementation. Compare it with HISTORY.md at completion.
> Original location for resolving relative links: guidelines/proposals/hise-cli-sample-accurate-sequence.md

# Sample-Accurate Offline Sequences for hise-cli

Extend the existing `hise-cli` sequence mode with deterministic, sample-accurate offline rendering, enabling automated DSP regression testing and reproducible audio comparisons without introducing another testing API.

## First delivery: B6.5 network scaling verification

**Decision:** target an existing network inside a running HISE backend. Use the existing `hise-cli`
launch, project setup, sequence and REST machinery. Do not build a headless XML loader, a separate
network test API or a full-chain renderer for this milestone. The contract below is the basic feature
set. The wider DriveVolume, MIDI and full-chain ideas later in this proposal are follow-ups.

The first consumer is `snex-graph-dsl#B6.5`. The maintainer verified the `control.minmax2norm`
editor. Graph foundation, CLI round trips and LSP checks cover structure and diagnostics. What is
missing is numerical evidence that the interpreted network and its native C++ project DLL both
implement the intended scaling. Comparing two copies of the interpreter is not evidence.

### Implementation responsibilities

- **HISE** handles most of the work: REST request validation, sample-accurate scheduling, network
  processing and render results. Follow the [REST API development guidelines](../api/rest-api-development.md)
  when changing the API.
- **`hise-cli`** keeps the existing `sequence` mode and wires it to the appropriate REST calls.
  A CLI argument selects the existing Timer-based scheduler or the new sample-accurate offline
  scheduler in HISE. The argument syntax is TBD; `render` below is illustrative, not a new CLI mode.

### One command, one network, one backend

Illustrative CLI spelling, using the existing sequence language. The fixture is a Script FX named
`ProbeFX` with a network named `RangeProbe` and an unsmoothed public parameter named `Value`.
The caller provisions the project and builds/loads the matching DLL before the compiled run.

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

- Resolve the processor and network by exact ID. Verify ownership and resolve public parameters by
  ID on each backend, not by assuming matching index order. Reject missing or ambiguous targets,
  unknown parameters, non-finite values and requests targeting another processor. Values use declared
  network units, not normalized host automation. Declare a wide enough input range for clamp tests.
- Support `interpreted` and `dll` explicitly. The backend option can be a checked precondition if
  project setup already selects the implementation. Do not require automatic switching or DLL builds.
  Verify the actual processing object, not just the requested mode, DLL presence or AllowCompilation.
  Report the resolved network, backend and artifact identity. Reject missing, stale or mismatched
  exports and silent fallback. Pair results with the same fixture revision and DLL build identity.
- Start from `DspNetwork::Holder::getActiveNetwork()` and `DspNetwork::processBlock()` in
  `hi_scripting/scripting/scriptnode/api/DspNetwork.cpp` for the interpreted path. Trace the loaded
  project DLL's actual processing and parameter dispatch separately. Calling `processBlock()` twice
  does not establish that the second call executed compiled code. Fail if processing is skipped due
  to initialization, network errors or lock contention instead of accepting an unchanged buffer.
- Render the network alone, not the master output. Use bounded, explicit sample rate, maximum block
  size, channel count and frame count. Support silence and a constant per-channel input (DC) first.
  Reject unsupported settings rather than substituting device settings. WAV input is not needed yet.
- Start each run from the same declared defaults and clean DSP state. Prepare and reset before
  sample zero, then apply sample-zero events. Use an isolated instance of the selected implementation
  or safely suspend live processing and restore it and the original parameter values on every exit.
  Prevent concurrent modification, stale pointers on recompile and destructive changes to the project.
  Repeat renders in either order. Abort safely on cancellation, timeout or target replacement.

### Exact timing and result contract

- Use integer sample offsets in `[0, samples)` for this offline mode. Reject invalid schedules before
  processing. Preserve declaration order at equal offsets. Apply all changes synchronously before the
  addressed frame; the last write to the same parameter wins. No UI timer or async setter in the path.
- Split each nominal block at interior events, process the remainder to the original block boundary,
  and truncate the final block. No zero-length calls, padding, implicit tails or latency compensation.
  Example: in `[64,128)` process 17 frames at 20, then 47 at 65. The final block is 17 frames.
  **Do not round isolated parameter events to `HISE_EVENT_RASTER`.** Frame 81 tests this explicitly.
  MIDI and full-chain timing are separate contracts. Keep existing real-time and E2E behavior intact.
- Return an unambiguous success/failure status and machine-readable result through REST and the CLI.
  Include requested and actual backend, processor/network and revision, build identity, effective
  rate/block size/channels, frames written per channel, applied parameter IDs, values and actual
  sample offsets, and output path. Fail with a useful diagnostic and nonzero CLI exit on errors.
- Write an unclipped IEEE float32 WAV directly from the processed buffers, without normalization,
  integer conversion, dither or device capture. Preserve values outside `[-1, 1]` for physical units.
  Reject non-finite output, empty data, wrong dimensions and incomplete writes. Never report an old
  or partial file as a successful render. A single render request should not need per-block REST calls.

### B6.5 acceptance fixtures

Use small, independently observable probes derived from `tools/snex_compiler/graph_tests/RawCables.snex`
and `Conversions.snex`, not the final audio of their composite chains. Exercise the authored graph
and its actual lowering. Feed silence into `math.add` with the observed value as the addend, or DC 1
into `math.mul`. Use an identity sink with no smoothing, range remapping or clipping unless the mapping
is itself under test. Isolate branches in separate renders if necessary. Verify the sink first with a
known nonzero constant above unity. Do not add a generic internal-node inspection API.

| Probe | Independent expectation |
|---|---|
| Linear `20 .. 200` to normalized | Above sequence yields `0, 0, 0.25, 0.5, 0.75, 1, 1` from each event until the next. |
| Inverse and skew | Inversion gives `1 - y`; crossed bounds toggle direction. A non-central declared midpoint maps to 0.5. Test endpoints and clipping in both directions. |
| Equal bounds | Below the bound gives 0; at and above give 1. Repeat inverted. |
| Raw `\|=>` vs scaled `=>` | Drive 0, 0.5 and 1 into a non-identity target range. Raw preserves the numbers, scaled uses the declared mapping. Compare bare range normalization with explicit `control.minmax2norm` and legacy `control.normaliser` passthrough. |
| Xfader sparse fan-out | Keep the empty middle output. Sweep across the three slots; observe `c`, `d`, `e` separately. The last two follow the same third output, not the second. Retain the structural check for two xfader unscalers. |
| Native typed conversions | 100/1000 Hz give 10/1 ms; `Freq2Norm` maps 10000 Hz to 0.5. Raw notes 69/81 through `0 .. 127` to `$midiNorm` then `Midi2Freq` give 440/880 Hz. |
| Reverse and custom conversions | Normalized 0/0.5/1 to `30 .. 500 .. 18000 $hz` gives 30/500/18000. Test `Half<20000>` at 10000 and the specialized `Limit<0.5>` expression. Check compatible assertions add no extra scaling. |

Keep assertions outside the renderer. A small runner should replay each sequence against both backends,
check each channel against independent expected values **and** compare the two renders sample by sample.
Start with `abs(actual - expected) <= 1e-6 + 1e-6 * abs(expected)`; record any justified fixture-specific
exceptions. No time alignment or discarded transition samples. Include a same-sample double write, a
block boundary, an off-grid event and a short final block. Repeat a render to detect retained state.
Verify a missing DLL and an unknown parameter fail rather than producing plausible audio.

Save the fixture revision, sequence, render settings, backend evidence, expected/observed endpoints,
maximum absolute and RMS error, failure count and first failing channel/sample with values. Report the
results to the maintainer for B6.5 review. This is the reusable baseline for future DspNetwork regression
tests; a generic comparison service, MIDI, external data and SNOB execution are not prerequisites.

## Motivation

The D0 experiment for `snex-network-to-snob` demonstrated that a handwritten SNEX network compiled to a standalone O3 SNOB produces audio equivalent to the original interpreted HISE scriptnode network.

However, obtaining the reference render required temporary processor creation, HiseScript buffer manipulation, manual processing block splitting and cleanup.

The existing `hise-cli` sequence infrastructure already provides much of the functionality needed to automate this process:

- Event sequencing and management.
- Signal generation.
- Parameter automation.
- MIDI events.
- HiseScript evaluation.
- REST transport.
- WAV recording.

The missing capability is deterministic offline execution with sample-accurate event timing.

## Existing limitations

Investigation of `hise-cli` v0.9.4 and the HISE REST implementation established the following:

| Mode | Timing | Execution |
|---|---|---|
| `sequence create` | Milliseconds | Event definition |
| `sequence record` | Milliseconds | Real-time recording |
| `sequence e2e` | Milliseconds | UI interaction and screenshots |
| `DspNetwork.createTest()` | Samples | Offline DSP testing |

The existing sequence modes reject sample-based timestamps. Recording uses real-time event injection and the DebugLogger recorder in `RestHelpers.cpp`, making it unsuitable for exact sample-by-sample comparisons.

`DspNetwork.createTest()` supports sample-accurate parameter events in principle, but returned zero channels during the D0 experiment. Its workbench implementation skips processing when the code provider returns an empty string, despite interpreted networks having nothing to compile.

MIDI event deserialization is also guarded by `HI_RUN_UNIT_TESTS`.

## Design direction

**Reuse the sequence language and event representation, not the real-time event scheduler.**

Introduce an offline rendering mode alongside the existing real-time functionality.

| Command | Execution | Purpose |
|---|---|---|
| `play` | Real-time | Interactive testing |
| `record` | Real-time | Live audio capture |
| `render` | Offline, sample-accurate | Deterministic regression testing |

Existing real-time and E2E behavior should remain unchanged.

## Later extension: WAV and MIDI syntax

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

The syntax illustrates the intended behavior rather than a finalized command specification.

Sample-based timestamps and durations would complement the existing time units. WAV input would allow identical test signals to be supplied to independent execution engines.

## Extended offline execution semantics

The offline renderer would operate on a sample cursor rather than wall-clock time.

- Explicitly configure sample rate and processing block size.
- Prepare and reset the processing target before rendering.
- Process supplied audio files or generated signals.
- Split processing blocks at parameter automation boundaries.
- Deliver MIDI events with sample-accurate offsets.
- Preserve deterministic event ordering.
- Write the rendered audio directly to a WAV file.
- Return structured results suitable for automated inspection.

The renderer should not depend on audio device timing, real-time callbacks or UI interaction.

## Rendering targets

The isolated network is first. Full-chain rendering is a separate extension.

### Entire HISE signal chain

Render an instrument or effect through its complete processing chain.

This enables integration testing of MIDI handling, modulation, routing, scripting and effects.

### Individual scriptnode network

Render an interpreted DSP network in isolation, without interference from the surrounding project.

This is particularly valuable for differential testing against compiled SNEX and SNOB implementations.

## Differential testing

The same test stimuli should be reproducible across independent execution engines.

| | HISE | snex_compiler |
|---|---|---|
| Source | Network XML | SNEX / SNOB |
| Execution | Interpreted scriptnode | Interpreter / MIR JIT |
| Input | Identical WAV | Identical WAV |
| Events | Identical sample schedule | Identical sample schedule |
| Output | WAV | WAV |

The execution engines must remain independent so that implementation errors are detectable through comparison.

Audio comparison, assertions and tolerance evaluation can initially remain external to HISE.

## Reference use case: DriveVolume

The existing D0 fixture provides a concrete example of the required behavior.

```text
Drive (dB)                       Volume (dB)
    |                                 |
    v                                 v
core.gain ------> math.tanh ------> core.gain
```

| Parameter | Default | Range |
|---|---|---|
| Drive | +6 dB | -24 to +24 dB |
| Volume | -6 dB | -24 to 0 dB |
| Smoothing | 10 ms | Fixed |

Processing specifications:

- Sample rate: 48000 Hz.
- Block size: 64.
- Input length: 2049 samples per channel.
- Mono and stereo variants.

| Sample | Event |
|---:|---|
| 0 | Initialize declared defaults |
| 641 | Drive +12 dB |
| 1280 | Volume -12 dB |
| 1280 | NoteOn 60, velocity 96 |
| 1537 | NoteOff 60 |

The manually implemented reference render using `DspNetwork.processBlock()` produced the following results against the standalone O3 SNOB:

| Measurement | Mono | Stereo |
|---|---:|---:|
| Samples compared | 2049 | 4098 |
| Maximum error | 1.04e-7 | 1.15e-7 |
| RMS error | 4.82e-8 | 5.60e-8 |
| Samples outside tolerance | 0 | 0 |

This establishes a known audio reference for offline sequence rendering. MIDI delivery and mid-stream reset behavior remain unverified.

## Relationship to createTest()

The preferred direction is to consolidate offline testing into the existing sequence infrastructure rather than maintain two overlapping testing systems.

Useful capabilities of `createTest()` should be preserved where appropriate:

- Sample-accurate parameter automation.
- MIDI event buffers.
- Custom input signals.
- Explicit preparation and reset.
- External data support.
- Programmatic access to rendered audio.

Legacy workbench compilation dependencies, dummy code providers and UI-specific testing machinery are unnecessary for offline sequence rendering.

Retiring `createTest()` becomes a possibility once its useful functionality is covered by the replacement.

## Broader applications

Deterministic offline sequencing would allow developers and coding agents to:

- Verify newly implemented DSP nodes.
- Reproduce reported audio bugs.
- Compare network revisions.
- Validate automation, smoothing and reset behavior.
- Detect silence, NaNs and unexpected gain changes.
- Establish regression fixtures before DSP refactoring.
- Test complete instruments and effects without manual interaction.

## Open questions for later extensions

- Should sample timestamps use `smp`, `samples` or another unit?
- How should mixed millisecond and sample-based timestamps be converted and rounded?
- How should simultaneous parameter, MIDI and reset events be ordered?
- How should render duration and effect tails be specified?
- Should mid-stream reset be an explicit sequence event?
- How should whole-chain rendering isolate state in the active project?
- Can the sequence event specification be shared directly with `snex_compiler`?
- Which existing `createTest()` capabilities warrant compatibility support?
- Should offline rendering also be exposed directly through HiseScript?

## Related work

- `snex-graph-dsl#B6.5` - First consumer: interpreted versus project DLL scaling evidence.
- `snex-network-to-snob#M5` - Automated differential testing of generated networks.
- `snex-network-to-snob#D.library-parity` - Systematic DSP implementation comparisons.
- `snex-workbench-retirement` - Removal of legacy workbench dependencies.

Offline sequencing is independent of M4 network generation. The existing manual reference capture method already provides sufficient evidence to continue that work.

## Follow-up: reuse the existing offline renderer for full-chain playback

These are candidate design decisions and verification tasks, not validated render behavior.

`POST /api/testing/e2e` drives UI interactions. `POST /api/testing/sequence` uses a real-time timer and captures live output through `recordOutput`. Neither exposes the existing full-chain offline renderer. HiseScript's `Engine.renderAudio()` uses `AudioRendererBase`, which takes MIDI events with sample timestamps, aligns them to `HISE_EVENT_RASTER`, and delivers them as block-relative offsets. Evaluate extending this path for full-chain sequence rendering rather than introducing a second render loop. The isolated network contract above does not depend on this extension.

### Event format and timing

- Use an event list modeled on the metadata consumed by `snex_compiler`. The intended HISE-specific difference is module-scoped parameter IDs, for example `Interface.Slider1` and `Script FX1.MyParameter`. Resolve those IDs to a processor and parameter index before rendering, and reject unknown or ambiguous targets.
- For full-chain playback only, evaluate `HISE_EVENT_RASTER` (8 samples in the standard configuration) as the canonical event grid. Timestamps can still be expressed in samples; that does not imply arbitrary one-sample scheduling. Verify the existing alignment rule and use it consistently for MIDI and parameter changes. Compare HISE and SNOB using identical resolved event positions. The off-grid DriveVolume events at 641 and 1537 can verify alignment; the output must still contain exactly 2049 samples per channel.
- Start with a typed parameter-change event rather than a generic lambda queue. Split processing chunks at interior parameter boundaries, apply same-position changes in list order before the next chunk, and keep MIDI on the existing block-relative offset path. Under this proposed ordering, MIDI at that position sees the new parameter values. Verify that shorter chunks preserve full-chain processing and MIDI alignment. If a second kind of boundary action needs the same mechanism, consider a private callback hook without exposing callbacks in the event format.
- Verify that both an interface control and a script FX parameter update DSP synchronously before the next chunk. The live REST `set_attribute` path requests asynchronous notifications; verify which parts of each setter are synchronous and whether either depends on a message-thread callback to reach DSP. UI notifications may be asynchronous, but the scheduled DSP update must not depend on them.

### REST execution

Follow the reportedly common REST pattern: start an offline render worker from the dedicated REST request thread and have that thread wait for completion while the UI message thread keeps pumping messages. Verify the proposed route's actual dispatch thread and the renderer's audio suspension and locking behavior before adopting this pattern. In particular, do not block the UI thread or hold a lock while waiting if render completion needs that lock. Define how timeout or cancellation stops the worker and restores live processing before returning a result.

`AudioRendererBase` currently uses the active chain's sample rate and block size. Explicit render settings, WAV input, and exact output length independent of the last MIDI event still need to be worked out.
