# History - hise-cli-sample-accurate-sequence

### Source-reported history

- Source: `guidelines/proposals/hise-cli-sample-accurate-sequence.md`. For `snex-graph-dsl#B6.5`, the maintainer verified the `control.minmax2norm` editor; graph foundation, CLI round trips and LSP checks cover structure and diagnostics. Numerical scaling evidence for the interpreter and actual project DLL is still missing; two interpreter runs are not independent evidence.
- Investigation of hise-cli v0.9.4 found millisecond timing in `sequence create`, `sequence record` and `sequence e2e`; existing modes reject sample timestamps. Recording injects events in real time and uses the DebugLogger recorder in `RestHelpers.cpp`.
- The external `snex-network-to-snob` D0 experiment compared a handwritten standalone O3 SNOB with an interpreted scriptnode DriveVolume network. Manual reference capture used temporary processor creation, HiseScript buffers, explicit `DspNetwork.processBlock()` splitting and cleanup. Mono/stereo respectively: 2049/4098 samples compared, maximum error 1.04e-7/1.15e-7, RMS error 4.82e-8/5.60e-8, and zero samples outside tolerance. MIDI delivery and mid-stream reset were not verified.
- `DspNetwork.createTest()` supports sample-accurate parameter events in principle but returned zero channels in D0: the workbench skips processing when its code provider returns an empty string, even for an interpreted network with nothing to compile. MIDI deserialization is guarded by `HI_RUN_UNIT_TESTS`.
- Offline sequencing is independent of M4 network generation; manual reference capture already provides sufficient evidence for that work to continue.
