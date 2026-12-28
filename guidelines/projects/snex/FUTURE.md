# Outstanding work - snex

### Current roadmap

- Before R: [snex-runtime-targets](../snex-runtime-targets/FUTURE.md) M8 must demonstrate runtime connections in handwritten and generated networks, including SNOB reload and real HISE teardown. Use the accepted graph DSL snapshot and round-trip tools (B.offline and B.roundtrip) for fixture preparation where useful.
- Deployment baseline: `snex-network-to-snob` D0, M4, M4.alias and M5 are accepted. The [M5 review](../snex-network-to-snob/reference/m5-review.md) records execution and source-free reload for supported XML fixtures, not library-wide coverage or live-host acceptance.
- Ready in parallel: `snex-graph-dsl` C4.5 clone authoring after [B6.5 sign-off](../snex-graph-dsl/HISTORY.md) (21/21 scaling fixtures, 42 exact native/interpreted render comparisons). The mixed numeric promotion defect remains separate.
- After R: `snex-scriptnode-metadata` C4.1 also needs A and C2 acceptance before supplying qualified headless metadata to ValueTreeBuilder. `snex-network-to-snob` M4.1 waits for R and C4.1 before expanding modulation and external table forwarding. Neither expansion was required for M5.

### Other workstreams
- `snex-javadoc` parks J until R, then owns J-A parser and projection, J-C generated prose, builtin migration and parity pilots, then J-B live help. No parallel HiseScript rewrite. The three scriptnode pilots are not C5.
- `snex-scriptnode-metadata` owns C5 bulk consolidation, which needs J-B.4, C1 proof including docs-off and C4.5. Pilot expansion can run alongside D. Hold Width help for DSP review. The C++ exporter is a reference, not a migration or release gate.
- `snex-mir-instance-pointers` owns production A: ordinary JIT and SNOB instance isolation before live program caching, with cold/warm cost measurements. Sequential scenario reset is not simultaneous isolation.
- `snex-snob-project-integration` owns production B loading, specialization and safe replacement, C trust and distribution, and D frontend embedding. Existing factory/slot checks can proceed independently. Program reuse needs A; opt-in runtime configuration needs safe replacement. Delivery needs relevant loading and authorization contracts. Do not gate this entire stream on XML generation or vice versa.
- `snex-graph-dsl` owns C4.5 clone authoring and network-to-DSL snapshots. `snex-interactive-graph` owns H0-H5, live X0-X2 and general interpreter D2-D4 evidence. Reconcile live host checks and record the specific interactive evidence handed to C4.5 without requiring all editor polish. Production editor hardening waits for R. H owns the editor experience, J-B the structured help binding, and metadata the underlying factory facts.
- `snex-external-editor` combines LSP L1-L5 and standalone DAP D1-D3. Live Zed verification and explicit maintainer G1 acceptance of LSP precede DAP. Graph debugger checks cannot satisfy G1. External grammar publication, revision pinning and reinstall remain a handover, not local extension work.
- `snex-workbench-retirement` owns retirement of dedicated code editing and debugging UX and consumer checks before removal. `snex-hisescript-interop` owns callable bindings, buffer lifetime and consumer safety checks, with no dependency on a legacy session rewrite.
- `snex-api-catalogue` owns registration coverage, validation, OpenAPI and publishing. Strict mode and optional coverage are separate. Coordinate snapshots with J-C; publishing does not block G1.
- Intended document relationships after initialization, not existing graph entries or execution gates: record each once when the owner exists, using repository-relative paths. `maintains` [guidelines/snex/README.md](../../snex/README.md) for the domain index and authoritative destinations, leaving technical details with their maintainers. `references` [guidelines/snex/runtime.md](../../snex/runtime.md) for execution boundaries, [guidelines/snex/snob-format.md](../../snex/snob-format.md) for release compatibility and [guidelines/snex/graph-pipeline.md](../../snex/graph-pipeline.md) for R and handovers.

## R - Prototype review and experimental guard retirement

- [R1 - Agreed UX and deployment model](reference/r1-ux.md) is the target for subsequent review passes, not implementation evidence.
- [R2 - DSL compilation, XML ownership and reverse conversion](reference/r2-graph-pipeline.md) records the compiler boundary, detached graph rules and XML audit for R3.
- [R3 - Interactive graph lifecycle](reference/r3-interactive-graph.md) covers recall, callable refresh, session ownership, source synchronization and undo.
- [R4 - Debugger, graph UI and language services](reference/r4-editor-debugger.md) covers debug controls, breakpoint isolation, shared diagnostics and standalone DAP.

- [R5-R7 - Execution, runtime targets and guard retirement](reference/r5-r7-review.md) records the agreed decisions, M5 and M8 evidence limits, cleanup owners and checks. Both prerequisites are complete. Guard retirement and regression verification remain open.
- Inspect guarded and unguarded DSL and normalization, metadata, source/XML edits, imports, session ownership, debugger, graph UI, MCL/LSP, code generation, loading, tests, shared code, target settings and obsolete fallbacks. Start at `hi_dsp_library/dsl/dsl_Compiler.cpp`, `hi_scripting/scripting/scriptnode/api/DspNetwork.cpp` and `hi_snex/snex_snob/SnobRuntime.cpp`.
- Review `dsl::Emitter` and any XML fields used only to reconstruct DSL source. Keep inspection and migration separate from deployment and live write-back. Preserve runtime properties and live source mappings.
- Check F5 teardown and queued callbacks, realtime safety, debugger isolation, undo, diagnostic recovery, duplicated semantics, ABI and DSP parity.
- H4 live finding deferred to R by the maintainer: recalling a Script FX without a DSL file is broken in the experimental loader. Restore ordinary recall when no graph is selected; distinguish it from a selected graph failing compilation, which must not silently fall back to XML. Verify both on project reload.
- Agree dispositions before removal. Record severity, location, evidence, observable behavior, owner, risk, keep/simplify/replace/delete decision and verification for each finding. Separate useful behavior from its original workaround. Keep cleanup changes with their subsystem owners.
- Coordinate small owner-verified cleanup batches and compare them against baselines. Update handovers to reflect the result.

### Acceptance

- Classify both sides of every `HISE_DSL_EXPERIMENTAL` branch, including test workarounds, with no unexplained paths. Retain genuine `HISE_INCLUDE_GRAPH_PREPROCESSOR`, `USE_BACKEND` and GUI guards, not a renamed or always-on experimental switch.
- After the last use, remove the definition, overrides and obsolete matrix; preserve tests of retained paths.
- Require ordinary SNEX, graph round trips, editor/debug, LSP, D/E and non-DSL comparisons, plus maintainer backend, frontend, DLL and disabled-feature checks.
- Document residual risks. Any remaining switch dependency requires a specific blocker and explicit agreement before hardening.

- Sync progress: R7 reviewed 120 experimental conditional groups across 36 files, including seven explicit alternative branches. DspNetwork::Holder::getOrCreate() also clears unrelated networks when loading a SNEX graph. Both blanket teardown sites need selective invalidation and recall verification.

- Sync progress: archive - [History](HISTORY.md#r---prototype-review-and-experimental-guard-retirement)
