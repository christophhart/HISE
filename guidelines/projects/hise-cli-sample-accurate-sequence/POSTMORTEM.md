# Retrospectives - hise-cli-sample-accurate-sequence

## 2026-12-28 - Completed

### Closure against the North Star

The project met its North Star: developers can replay resolved snex_compiler scenarios through the standard HISE audio engine and compare the resulting audio reproducibly. PLAN.md marks M1-M5 accepted, and HISTORY.md records explicit maintainer sign-off on M5 and project completion. The pending interview fields do not contradict that decision.

The decisive evidence was two stereo VoiceReplay renders matching the compiler WAV byte-for-byte, including overlapping voices, simultaneous automation and a partial final block. This demonstrates the delivered workflow, not universal equivalence between DSP engines. [HISTORY.md, M5; tools/snex_compiler/examples/Readme.md]

### Minimal usage

Run from the repository root with HISE running and the `M5Voices` fixture loaded as in [Polyphonic offline replay](../../../tools/snex_compiler/examples/Readme.md#polyphonic-offline-replay). The fixture must still be present when rendering; the full recipe creates it and removes it on exit.

```sh
out=$(mktemp -d)
snex_compiler process --input:tools/snex_compiler/examples/simulator/VoiceReplay.snex --backend:jit \
  --block-size:512 --output:"$out/ref.wav" --export-metadata
hise-cli hise specs --agent
# Check stereo, 48000 Hz, block size 512 and raster 8 before continuing.
hise-cli hise render --input "$out/ref.json" --output "$out/replay.wav" --processor-id M5Voices --agent
cmp "$out/ref.wav" "$out/replay.wav"
```

The compiler writes the reference WAV and the resolved `ref.json` sidecar. For this fixture `cmp` should exit successfully with no output.

### Proposal versus delivery

The original proposal put an isolated network renderer behind sequence mode, with arbitrary sample offsets and explicit interpreted/DLL selection. The accepted design instead adopted the proposal's later full-chain direction: replay resolved metadata through AudioRendererBase, isolate the network in the fixture and leave backend identity and numerical assertions to consumers. This avoided a second rendering loop and removed the need to translate compiler scenarios into the real-time sequence language. [Original proposal, First delivery and Follow-up; SPEC.md, Scope and ownership; HISTORY.md, M2-M4]

Sample accuracy consequently means accuracy at resolved HISE raster positions, not arbitrary one-sample scheduling. The compiler rounds to the nearest raster position, breaks ties downward and backs up when rounding reaches the signal end. REST validates those resolved offsets. The original isolated-network requirement to preserve frame 81 without rounding was superseded, not demonstrated. [hi_tools/hi_tools/HiseEventBuffer.h, HiseEvent::alignToRaster; hi_snex/snex_cli/snex_CommandLineHelpers.cpp; tools/snex_compiler/test_cli_additions.py, test_replay_metadata]

### Architecture and lessons

- M1 exports a resolved JSON sidecar alongside the reference WAV. M4 queries the active HISE context with `hise-cli hise specs` and submits metadata with `hise-cli hise render`. Live specs are preconditions, not overrides. Sharing resolved stimuli makes timing differences observable without sharing the DSP implementation. [snex_CommandLineRunner.cpp; snex_CommandLineHelpers.cpp, createReplayMetadata; SPEC.md, M4 refinement]
- M2 extends AudioRendererBase with explicit duration, MIDI-free rendering and parameter-boundary splits that preserve nominal block boundaries. Parameters precede MIDI at shared offsets; modules retain responsibility for voice context. Exact exported frame count does not imply exactly that many DSP frames execute: warmup and discarded processing remain. [hi_core/hi_core/MainControllerHelpers.cpp, AudioRendererBase; NodeBase.cpp, Parameter::setValueAsync]
- M3 validates and binds targets, initializes and restores bound parameters, and publishes validated float WAV output through a temporary file. The REST worker waits for rendering; after 30 seconds it requests cancellation and waits for exit rather than guaranteeing a hard response deadline. [hi_backend/backend/ai_tools/OfflineRender.cpp, Renderer and handleOfflineRender]

The strongest design lesson is to separate reproducible stimulus, execution and independent measurement. A successful response reports supplied metadata and output location, not a measured journal of DSP writes. Waveform comparisons supplied the stronger evidence. [OfflineRender.cpp, handleOfflineRender; HISTORY.md, M2 and M5]

### HISE tool friction

The original sequence recorder used real-time injection and live capture. The D0 attempt with `DspNetwork.createTest()` returned zero channels because the workbench skipped processing with an empty code provider. These were limitations of the available testing paths, not failures of the delivered renderer. Reusing the standard offline engine bypassed both dependencies. [HISTORY.md, Source-reported history; SPEC.md, Scope and ownership]

### Implementation obstacles and discarded approaches

The REST integration encountered route-registration compilation errors, a HISE lock-hierarchy assertion and incorrect controller deserialization. Registration moved into static methods in enum order; the extra MessageManagerLock was removed in favor of existing request serialization; controller events were corrected to use controller setters. The accepted binding contract does not promise protection against arbitrary concurrent IDE edits. [HISTORY.md, M3; SPEC.md, M3 refinement]

Renderer-local execution tracking, DSP reporting hooks, backend-specific checks and network resets were removed. The resulting boundary keeps the renderer independent of network implementation, but leaves backend identity, complete state isolation and execution telemetry outside its guarantees. [HISTORY.md, M2-M3; OfflineRender.cpp, beginOfflineReplay and endOfflineReplay]

### Verification and limits

M1 records ten focused Debug CLI tests. M2 records zero stereo waveform mismatches for automation, equal-offset ordering, delayed MIDI and partial blocks, with bit-identical repeats. M3 records ten successful live REST cases, rejection checks, parameter restoration and unclipped output reaching 1.31768. M4 received maintainer sign-off on hise-cli 0.9.5. M5 supplied the independent reference comparison over 2065 stereo frames. [HISTORY.md, M1-M5; tools/snex_compiler/examples/simulator/VoiceReplay.js and VoiceReplay.snex]

Legacy offline-consumer regression results and maintainer REST unit-test results were not independently reported. The endpoint mixed-event unit test checks success and restoration rather than waveform correctness. This review did not rerun historical verification; the external CLI implementation and retained live artifacts were unavailable. These are evidence limits, not demonstrated regressions. [HISTORY.md, M2-M3; ServerUnitTests.cpp:6899-6970; retrospective research, Contract boundaries]

Bound-parameter restoration is not a complete chain-state snapshot. Custom interface callbacks can be deferred. REST accepts NoteOn, NoteOff and Controller, not lossless HiseEvent serialization; it does not replay the compiler's additional RuntimeTargets or GlobalCableEvents data. These boundaries matter when extending the fixture set. [OfflineRender.cpp, prepareMidi and bind; ScriptProcessor.cpp, controlCallback; HiseEventBuffer.cpp, toMidiMesage; snex_CommandLineHelpers.cpp, createReplayMetadata]

### Consumer handovers

- `snex-graph-dsl#B6.5` completed the original scaling objective separately. Its accepted evidence covers 21/21 fixtures, independent expectations, repeatability and 42 native renders against a matching rebuilt DLL. That project owned fixture and artifact identity verification; this project's M5 supplied replay, not scaling approval. [snex-graph-dsl/PLAN.md and HISTORY.md, B6.5]
- `snex-network-to-snob#M5` completed independent generated deployment and reload comparisons. Its review excludes fresh HISE capture, MIDI delivery and mid-stream reset, so it does not close the proposed DriveVolume full-chain scenario. Systematic library parity remains separate. [snex-network-to-snob/reference/m5-review.md; PLAN.md]
- `snex-runtime-targets#M8` subsequently used offline HardcodedMasterFX renders for its own accepted numerical verification. This demonstrates reuse, not local implementation of runtime-target integration. [snex-runtime-targets/HISTORY.md, M8; guidelines/proposals/hise-cli-test-feedback.md]

### Remaining proposal disposition and knowledge transfer

The shared renderer, REST worker, explicit duration, event ordering, raster policy and CLI syntax are settled. WAV input, mixed-unit sequence semantics, mid-stream reset, complete chain isolation and direct HiseScript metadata replay remain extensions rather than closure conditions. `createTest()` replacement or retirement is not approved; compatibility investigation remains with `snex-workbench-retirement`. [SPEC.md; FUTURE.md; snex-workbench-retirement/PLAN.md and FUTURE.md]

The replay project's M1-M3 owners should document raster rounding, supported event types, restoration limits and response semantics alongside the existing M5 recipe in `tools/snex_compiler/examples/Readme.md`. The `snex-graph-dsl#B6.5` evidence owner should retain backend identity and independent-oracle guidance in that project's verification documentation, distinct from the renderer contract.

### Maintainer feedback

- What tradeoff mattered most when choosing metadata replay over extending sequence mode?
  existing audio renderer architecture was almost in place, sequence mode can be used for non-dsp type tests

### Possible follow-ups

- Add optional WAV-input replay and exercise the original 2049-frame DriveVolume scenario against an independently generated reference using identical resolved stimuli.
- Define explicit handling for unsupported provider metadata so RuntimeTargets and GlobalCableEvents cannot be mistaken for replayed events.
- Define a replay-safe interface-control contract distinguishing synchronous processor forwarding from deferred custom script callbacks.
- Specify mid-stream reset ordering and state guarantees as a separate replay extension, with fixtures that expose retained DSP state.
- Document the distinction between validated input metadata and independently observed execution in the REST result contract.
