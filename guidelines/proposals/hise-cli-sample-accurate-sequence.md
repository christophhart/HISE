# Sample-Accurate Offline Sequences for hise-cli

Extend the existing `hise-cli` sequence mode with deterministic, sample-accurate offline rendering, enabling automated DSP regression testing and reproducible audio comparisons without introducing another testing API.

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

## Proposed syntax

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

## Offline execution semantics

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

Two complementary rendering targets are worth considering.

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

## Open questions

- Should sample timestamps use `smp`, `samples` or another unit?
- How should mixed millisecond and sample-based timestamps be converted and rounded?
- How should simultaneous parameter, MIDI and reset events be ordered?
- How should render duration and effect tails be specified?
- Should mid-stream reset be an explicit sequence event?
- Should offline rendering operate on the active project or an isolated processing instance?
- How should individual scriptnode networks be addressed and provisioned?
- Can the sequence event specification be shared directly with `snex_compiler`?
- Which existing `createTest()` capabilities warrant compatibility support?
- Should offline rendering also be exposed directly through HiseScript?

## Related work

- `snex-network-to-snob#M5` - Automated differential testing of generated networks.
- `snex-network-to-snob#D.library-parity` - Systematic DSP implementation comparisons.
- `snex-workbench-retirement` - Removal of legacy workbench dependencies.

Offline sequencing is independent of M4 network generation. The existing manual reference capture method already provides sufficient evidence to continue that work.

## Follow-up: reuse the existing offline renderer

These are candidate design decisions and verification tasks, not validated render behavior.

`POST /api/testing/e2e` drives UI interactions. `POST /api/testing/sequence` uses a real-time timer and captures live output through `recordOutput`. Neither exposes the existing full-chain offline renderer. HiseScript's `Engine.renderAudio()` uses `AudioRendererBase`, which takes MIDI events with sample timestamps, aligns them to `HISE_EVENT_RASTER`, and delivers them as block-relative offsets. Evaluate extending this path for full-chain sequence rendering rather than introducing a second render loop. The isolated scriptnode target remains a separate question.

### Event format and timing

- Use an event list modeled on the metadata consumed by `snex_compiler`. The intended HISE-specific difference is module-scoped parameter IDs, for example `Interface.Slider1` and `Script FX1.MyParameter`. Resolve those IDs to a processor and parameter index before rendering, and reject unknown or ambiguous targets.
- Treat `HISE_EVENT_RASTER` (8 samples in the standard configuration) as the canonical event grid. Timestamps can still be expressed in samples; that does not imply arbitrary one-sample scheduling. Verify the existing alignment rule and use it consistently for MIDI and parameter changes. Compare HISE and SNOB using identical resolved event positions. The off-grid DriveVolume events at 641 and 1537 can verify alignment; the output must still contain exactly 2049 samples per channel.
- Start with a typed parameter-change event rather than a generic lambda queue. Split processing chunks at interior parameter boundaries, apply same-position changes in list order before the next chunk, and keep MIDI on the existing block-relative offset path. Under this proposed ordering, MIDI at that position sees the new parameter values. Verify that shorter chunks preserve full-chain processing and MIDI alignment. If a second kind of boundary action needs the same mechanism, consider a private callback hook without exposing callbacks in the event format.
- Verify that both an interface control and a script FX parameter update DSP synchronously before the next chunk. The live REST `set_attribute` path requests asynchronous notifications; verify which parts of each setter are synchronous and whether either depends on a message-thread callback to reach DSP. UI notifications may be asynchronous, but the scheduled DSP update must not depend on them.

### REST execution

Follow the reportedly common REST pattern: start an offline render worker from the dedicated REST request thread and have that thread wait for completion while the UI message thread keeps pumping messages. Verify the proposed route's actual dispatch thread and the renderer's audio suspension and locking behavior before adopting this pattern. In particular, do not block the UI thread or hold a lock while waiting if render completion needs that lock. Define how timeout or cancellation stops the worker and restores live processing before returning a result.

`AudioRendererBase` currently uses the active chain's sample rate and block size. Explicit render settings, WAV input, and exact output length independent of the last MIDI event still need to be worked out.
