# Outstanding work - hise-cli-sample-accurate-sequence

### Initialization review

- Decide command placement and flag syntax during hise-cli integration. Aim to reuse `snex_compiler process` conventions without depending on sequence mode or adding a scheduler switch.
- Later extensions have unresolved syntax and timing decisions: sample unit spelling (`smp`, `samples`, or another unit), mixed millisecond/sample rounding, simultaneous parameter/MIDI/reset ordering, exact duration and tails, and whether mid-stream reset is an explicit event.
- Later compatibility and integration decisions remain open: whole-chain state isolation, final sidecar schema details, which `createTest()` capabilities to support, and direct HiseScript access.

### Outstanding notes

### Full-chain investigation
- `POST /api/testing/e2e` drives UI interactions; `POST /api/testing/sequence` runs a real-time timer and captures live output through `recordOutput`. Neither exposes the existing offline renderer. HiseScript `Engine.renderAudio()` uses `AudioRendererBase`, which aligns MIDI sample timestamps to `HISE_EVENT_RASTER` and delivers block-relative offsets. Verify the alignment rule, shared resolved HISE/SNOB event positions and whether shorter chunks preserve full-chain processing and MIDI alignment.
- Direct Script FX network writes are synchronous (see M2). Separately verify whether interface controls require the message thread to reach DSP. Verify actual route dispatch, audio suspension and locks before adopting the worker pattern. `AudioRendererBase` currently uses the active chain's rate and block size; spec discovery and validation, WAV input and exact output length independent of the last MIDI event remain to be worked out.

### DriveVolume reference
`core.gain -> math.tanh -> core.gain`, with Drive default +6 dB (range -24 to +24 dB), Volume default -6 dB (range -24 to 0 dB), and fixed 10 ms smoothing. Use the queried HISE specs and exactly 2049 samples per channel. Initialize defaults at 0; set Drive +12 dB at 641; set Volume -12 dB and send NoteOn 60 velocity 96 at 1280; send NoteOff 60 at 1537. Positions 641 and 1537 can probe full-chain raster alignment without changing the output length. Replay the resolved event metadata with identical input audio.

### External roadmap
- `snex-graph-dsl#B6.5`: first consumer and maintainer review of scaling evidence, not a local milestone.
- `snex-network-to-snob#M5`: automated differential testing of generated networks. `snex-network-to-snob#D.library-parity`: systematic DSP implementation comparisons.
- `snex-workbench-retirement`: removal of legacy workbench dependencies.

## M2 - Extend AudioRendererBase with duration and parameter scheduling

- Follow DebugRenderer. Keep existing consumers and MIDI dispatch intact. Allow explicit frame count with empty event lists. Split at parameter boundaries and call `processor->setAttribute(index, value, dontSendNotification)` before rendering the next chunk. Check warmup, reset, trimming and cancellation.
- The module owns voice context. `Processor::setAttribute()` calls `setInternalAttribute()` before editor notification. For forwarded Script FX parameters, `Parameter::setValueAsync()` in `NodeBase.cpp` calls DSP synchronously under `DspNetwork::NoVoiceSetter`. `HardcodedSwappableEffect::setHardcodedAttribute()` uses `ScopedAllVoiceSetter` for direct callbacks. Do not duplicate these guards in the renderer. M5 checks polyphonic behavior.

- Sync progress: archive - [History](HISTORY.md#m2---extend-audiorendererbase-with-duration-and-parameter-scheduling)

- Sync progress: implemented - [History](HISTORY.md#m2---extend-audiorendererbase-with-duration-and-parameter-scheduling)

- Sync progress: Audible waveform verification found zero sample mismatches across both channels for automation at samples 504, 512 and 536, equal-timestamp last-write ordering, a partial final block and MIDI delayed by 504 samples. Repeated renders were bit-identical.

- Sync progress: Regression checks of existing offline rendering consumers remain outstanding.

## M3 - Expose processing specs and offline replay over REST

- Validate M1 metadata against live specs, resolve parameter targets and invoke M2 on the current chain. Report structured errors and unclipped float WAV results. Reject unsupported event types rather than silently dropping them.

- Sync progress: archive - [History](HISTORY.md#m3---expose-processing-specs-and-offline-replay-over-rest)

- Sync progress: implemented - [History](HISTORY.md#m3---expose-processing-specs-and-offline-replay-over-rest)

- Sync progress: All 10 live REST cases passed, covering automation, combined MIDI, repeatability, timestamp and metadata rejection, unknown parameters, single-frame and exact-block renders. Successful outputs had correct stereo float32 dimensions and master gain was restored.

- Sync progress: Verified qualified parameter binding, master and synth gain restoration and unclipped float32 output with peak 1.31768. Removed the temporary ReplayProbe fixture and confirmed the original builder tree was restored byte-for-byte.

- Sync progress: Both REST endpoints were verified live and both Debug assertion fixes retested. Maintainer-run unit tests remain outstanding.

## M4 - Integrate offline replay in hise-cli

- Query specs and submit metadata to M3. Prefer snex_compiler process conventions, not sequence mode. Decide command syntax here. Preserve JSON and agent reporting.

## M5 - Verify deterministic roundtrips and polyphonic automation

- Query HISE specs, generate a matching reference and replay via M4. Compare every sample, repeat runs and test partial blocks, simultaneous events and mixed MIDI/automation. Verify that automation reaches both active and newly started voices. A reproducible snex_compiler-to-HISE roundtrip completes this project.
