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
