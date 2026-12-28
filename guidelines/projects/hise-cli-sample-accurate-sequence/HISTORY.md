# History - hise-cli-sample-accurate-sequence

### Source-reported history

- Source: `guidelines/proposals/hise-cli-sample-accurate-sequence.md`. For `snex-graph-dsl#B6.5`, the maintainer verified the `control.minmax2norm` editor; graph foundation, CLI round trips and LSP checks cover structure and diagnostics. Numerical scaling evidence for the interpreter and actual project DLL is still missing; two interpreter runs are not independent evidence.
- Investigation of hise-cli v0.9.4 found millisecond timing in `sequence create`, `sequence record` and `sequence e2e`; existing modes reject sample timestamps. Recording injects events in real time and uses the DebugLogger recorder in `RestHelpers.cpp`.
- The external `snex-network-to-snob` D0 experiment compared a handwritten standalone O3 SNOB with an interpreted scriptnode DriveVolume network. Manual reference capture used temporary processor creation, HiseScript buffers, explicit `DspNetwork.processBlock()` splitting and cleanup. Mono/stereo respectively: 2049/4098 samples compared, maximum error 1.04e-7/1.15e-7, RMS error 4.82e-8/5.60e-8, and zero samples outside tolerance. MIDI delivery and mid-stream reset were not verified.
- `DspNetwork.createTest()` supports sample-accurate parameter events in principle but returned zero channels in D0: the workbench skips processing when its code provider returns an empty string, even for an interpreted network with nothing to compile. MIDI deserialization is guarded by `HI_RUN_UNIT_TESTS`.
- Offline sequencing is independent of M4 network generation; manual reference capture already provides sufficient evidence for that work to continue.


## M1 - Export resolved snex_compiler metadata and align events

- accepted: Maintainer requested verification and sign-off. Confirmed commit f3f991915 includes all 10 M1 files. Re-ran 10 focused Debug CLI tests successfully.

- Export a JSON sidecar per reference WAV. Verify effective raster timestamps, ordering, both event lists and resolved specs without serializing source JS.


## M2 - Extend AudioRendererBase with duration and parameter scheduling

- archive: Extended AudioRendererBase with explicit duration, MIDI-free rendering, synchronous parameter scheduling, block splitting that preserves nominal boundaries and realtime state restoration on cancellation. Existing MIDI dispatch and warmup retained.

- archive: Removed thread-local renderer tracking, DSP reporting hooks and per-chunk execution accounting. Both DSP processing files were restored.

- implemented: Renderer extensions implemented. HISE Debug rebuild and runtime verification of scheduling, lifecycle and existing consumers remain outstanding.


- accepted: Maintainer accepted following Debug rebuild and live sample-exact waveform verification. Legacy consumer regression checks not independently run.

- Follow DebugRenderer. Keep existing consumers and MIDI dispatch intact. Allow explicit frame count with empty event lists. Split at parameter boundaries and call `processor->setAttribute(index, value, dontSendNotification)` before rendering the next chunk. Check warmup, reset, trimming and cancellation.
- The module owns voice context. `Processor::setAttribute()` calls `setInternalAttribute()` before editor notification. For forwarded Script FX parameters, `Parameter::setValueAsync()` in `NodeBase.cpp` calls DSP synchronously under `DspNetwork::NoVoiceSetter`. `HardcodedSwappableEffect::setHardcodedAttribute()` uses `ScopedAllVoiceSetter` for direct callbacks. Do not duplicate these guards in the renderer. M5 checks polyphonic behavior.



- Sync progress: Audible waveform verification found zero sample mismatches across both channels for automation at samples 504, 512 and 536, equal-timestamp last-write ordering, a partial final block and MIDI delayed by 504 samples. Repeated renders were bit-identical.

- Sync progress: Regression checks of existing offline rendering consumers remain outstanding.

## M3 - Expose processing specs and offline replay over REST

- archive: Added GET /api/testing/processing_specs and POST /api/testing/render, plus REST unit tests for validation, exact duration, combined MIDI and parameter scheduling, and parameter restoration.

- archive: Fixed route registration compilation errors by moving both m.add() calls into static registration methods and registering them in enum order.

- archive: Removed backend-specific REST fields, DLL checks and network-specific resets. Restored OpaqueNode.h and HardcodedModuleBase.h. Static checks passed.

- implemented: REST integration implemented. HISE Debug rebuild, unit tests and live endpoint verification remain outstanding before CLI integration.

- archive: Removed MessageManagerLock and its failure check from OfflineRender.cpp after the HISE lock hierarchy assertion, without replacement synchronization.

- archive: Fixed shared HiseEvent::createFromJSON() controller deserialization to use controller setters rather than note setters. The previous lock assertion was resolved.


- accepted: Maintainer accepted following live REST and CLI verification including assertion fixes, state restoration, errors and unclipped output. Maintainer unit test results not reported.

- Validate M1 metadata against live specs, resolve parameter targets and invoke M2 on the current chain. Report structured errors and unclipped float WAV results. Reject unsupported event types rather than silently dropping them.



- Sync progress: All 10 live REST cases passed, covering automation, combined MIDI, repeatability, timestamp and metadata rejection, unknown parameters, single-frame and exact-block renders. Successful outputs had correct stereo float32 dimensions and master gain was restored.

- Sync progress: Verified qualified parameter binding, master and synth gain restoration and unclipped float32 output with peak 1.31768. Removed the temporary ReplayProbe fixture and confirmed the original builder tree was restored byte-for-byte.

- Sync progress: Both REST endpoints were verified live and both Debug assertion fixes retested. Maintainer-run unit tests remain outstanding.

## M4 - Integrate offline replay in hise-cli

- accepted: Maintainer signed off hise-cli 0.9.5 after live CLI verification.

- Query specs and submit metadata to M3. Prefer snex_compiler process conventions, not sequence mode. Decide command syntax here. Preserve JSON and agent reporting.


## M5 - Verify deterministic roundtrips and polyphonic automation

- accepted: Maintainer signed off M5 and project completion. Both stereo VoiceReplay renders matched the compiler reference byte-for-byte, including overlapping voices, simultaneous automation and partial final block. Reproduction documented in tools/snex_compiler/examples/Readme.md. Scaling and DLL comparisons remain with snex-graph-dsl#B6.5.

- Query HISE specs, generate a matching reference and replay via M4. Compare every sample, repeat runs and test partial blocks, simultaneous events and mixed MIDI/automation. Verify that automation reaches both active and newly started voices. A reproducible snex_compiler-to-HISE roundtrip completes this project.


## _lifecycle - Project transitions

- 2026-12-28: Active -> Completed
