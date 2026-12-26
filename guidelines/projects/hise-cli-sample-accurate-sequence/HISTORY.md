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


## M3 - Expose processing specs and offline replay over REST

- archive: Added GET /api/testing/processing_specs and POST /api/testing/render, plus REST unit tests for validation, exact duration, combined MIDI and parameter scheduling, and parameter restoration.

- archive: Fixed route registration compilation errors by moving both m.add() calls into static registration methods and registering them in enum order.

- archive: Removed backend-specific REST fields, DLL checks and network-specific resets. Restored OpaqueNode.h and HardcodedModuleBase.h. Static checks passed.

- implemented: REST integration implemented. HISE Debug rebuild, unit tests and live endpoint verification remain outstanding before CLI integration.

- archive: Removed MessageManagerLock and its failure check from OfflineRender.cpp after the HISE lock hierarchy assertion, without replacement synchronization.

- archive: Fixed shared HiseEvent::createFromJSON() controller deserialization to use controller setters rather than note setters. The previous lock assertion was resolved.
