# Outstanding work - hise-cli-sample-accurate-sequence

### Initialization review

- M4 settled command placement: use `hise-cli hise specs` and `hise-cli hise render --input <metadata.json> --output <output.wav> --processor-id <id>` with `--agent` for machine-readable reporting, independently of sequence mode.
- Replay uses explicit frame counts without exported tails and applies parameters before MIDI at shared resolved offsets. Future sequence-language extensions still need sample-unit spelling, mixed-unit rounding and any mid-stream reset semantics.
- M1 established the replay sidecar. Remaining compatibility questions include broader provider-event support, whole-chain state isolation, which `createTest()` capabilities to support, and direct HiseScript metadata replay.

### Outstanding notes

### Full-chain investigation
- Offline replay uses `AudioRendererBase` independently of E2E and real-time sequence capture. The compiler resolves events to the nearest raster position, ties downward, backing up one raster if rounding reaches the end. REST requires aligned offsets. M2 and M5 verified split-block scheduling and mixed MIDI/automation for the tested fixtures.
- M2-M3 established explicit output length, active-spec discovery and validation, audio suspension and REST-worker execution. Direct Script FX writes are synchronous; arbitrary interface callbacks can be deferred. WAV input and guarantees for custom scripted controls remain outside the verified replay contract.

### DriveVolume reference
`core.gain -> math.tanh -> core.gain`, with Drive default +6 dB (range -24 to +24 dB), Volume default -6 dB (range -24 to 0 dB), and fixed 10 ms smoothing. Use the queried HISE specs and exactly 2049 samples per channel. Initialize defaults at 0; set Drive +12 dB at 641; set Volume -12 dB and send NoteOn 60 velocity 96 at 1280; send NoteOff 60 at 1537. Positions 641 and 1537 can probe full-chain raster alignment without changing the output length. Replay the resolved event metadata with identical input audio.

### External roadmap
- `snex-graph-dsl#B6.5`: completed consumer handover and accepted scaling verification against independent expectations and a matching native DLL; not a local milestone.
- `snex-network-to-snob#M5` completed independent generated deployment and reload comparisons without fresh HISE capture. `snex-network-to-snob#D.library-parity` remains separate pending work on systematic DSP implementation comparisons.
- `snex-workbench-retirement`: removal of legacy workbench dependencies.
