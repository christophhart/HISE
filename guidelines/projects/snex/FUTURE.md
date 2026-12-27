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

### Interview progress
- Decision: R1 UX direction agreed. Continue with lifecycle and diagnostics next.
- Review: R1 UX review completed. Agreed direction: one shared two-column workspace; authored .snex remains in the code editor; a #graph source uses DspNetworkGraph while live; frozen networks and .snex without #graph use a FrozenController. .snexpanded is hidden and disposable. Freeze is reversible. Debug mode and graph mode are unified, with SNOB/MIR as the normal optimized path and interpreter only when debugging. Navigation is separate from enabling debugging. All instances appear in the debugger dropdown. F5 applies source edits and preserves graph mode and per-instance debug selections by node ID. Freeze uses the running ValueTree for graph edits and latest source for pure SNEX. Failed freeze keeps the prior mode; failed F5 stops processing. Graph mode persists in processor ValueTree state and defaults to live. Freeze preserves parameters, automation, modulation and external data; internal DSP state may reset. Native DLL export remains independent. Export defaults to saved mode and supports As Saved, Force Frozen and Force Live overrides. Force Frozen fails on unsupported networks. SNOB is the optimized deployment and publication artifact. Project-generated SNOBs live with Networks; third-party source-free SNOBs live in DspNetworks/ThirdParty. Third-party SNOBs may require runtime callables and use project.*; incompatible Hardcoded use reports an error. ExposeSnobToProject controls public reuse and Hardcoded visibility; AllowCompilation remains independent. DLL discovery remains unchanged, and collisions are explicit errors. Export as SNOB belongs beside Compile to DSL. Published SNOB dependencies remain independent. A generic host-overridable SNOB collection hook supplies IDs, bytes and metadata; required artifact changes require a SNOB version bump. Hardcoded discovery moves away from the old SnobFiles directory. Plugin export rebuilds project SNOBs from authoritative source and validates source-free third-party artifacts.
<!-- end interview progress -->


- The M5 entry requirement is met. Review it alongside `snex-runtime-targets#M8` once accepted, including per-instance ownership, replacement and disconnection. Review authoring, debugging and deployment workflows with the maintainer and establish baselines before cleanup. Decide which per-instance paths justify their cost; whole-network JIT does not establish individual debugging capability.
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

- Sync progress: R1 UX direction agreed: shared two-column workspace, authored .snex in the editor, live #graph in DspNetworkGraph, frozen or graphless SNEX in FrozenController, and hidden disposable .snexpanded artifacts.

- Sync progress: Debugging direction agreed: graph mode and backend debug are unified; live graphs use MIR by default, selected instances can use the interpreter, navigation does not change execution, and F5 preserves selections by node ID.

- Sync progress: Graph mode persists in processor ValueTree state and defaults to live; freeze preserves public processor state while internal DSP state may reset.

- Sync progress: Failure behavior agreed: failed freeze retains the prior working mode, while failed F5 stops processing.

- Sync progress: Export direction agreed: execution mode is persisted, with As Saved, Force Frozen and Force Live export overrides; forced freezing fails on unsupported networks.

- Sync progress: SNOB is the optimized deployment artifact; native DLL export remains independent, and plugin export rebuilds project SNOBs from authoritative source while validating source-free third-party artifacts.

- Sync progress: Public SNOB exposure uses ExposeSnobToProject, independent of AllowCompilation; project and third-party nodes share project.* and identifier collisions are explicit errors.

- Sync progress: SNOB export is available beside Compile to DSL; dependency embedding is not selected, and host-overridable SNOB collection supplies IDs, bytes and metadata.
