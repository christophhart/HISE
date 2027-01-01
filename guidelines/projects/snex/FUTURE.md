# Outstanding work - snex

### Current roadmap

- Post-R baseline: [R](HISTORY.md) and [runtime targets M8](../snex-runtime-targets/HISTORY.md) are accepted. M8 covers representative handwritten and generated networks, SNOB reload and live teardown, not general processor replacement. R host builds remain unverified; live UX checks are deferred. Use the accepted graph DSL snapshot and round-trip tools (B.offline and B.roundtrip) for fixture preparation where useful.
- Deployment baseline: `snex-network-to-snob` D0, M4, M4.alias and M5 are accepted. The [M5 review](../snex-network-to-snob/reference/m5-review.md) records execution and source-free reload for supported XML fixtures, not library-wide coverage or live-host acceptance.
- Ready in parallel: `snex-graph-dsl` C4.5 clone authoring after [B6.5 sign-off](../snex-graph-dsl/HISTORY.md) (21/21 scaling fixtures, 42 exact native/interpreted render comparisons). The mixed numeric promotion defect remains separate.
- `snex-scriptnode-metadata` C4.1 still needs A and C2 acceptance before supplying qualified headless metadata to ValueTreeBuilder. `snex-network-to-snob` M4.1 waits for C4.1 before expanding modulation and external table forwarding. Neither expansion was required for M5.

## Libraries.verify - Verify integrated library correctness

This project owns the former `snex-dsl-libraries#L7` directly. [L6.3 and L6.4](../snex-dsl-libraries/HISTORY.md) are accepted. Run the integrated checks on the main machine after merging into `snex_fft`. Revisit the [consumer checklist](../snex-dsl-libraries/reference/l0-resolution.md#consumer-checklist).

### Acceptance

- Establish playground and CLI baselines. Recheck repeated loops, templated span copies and generated clamped indices.
- Compare version isolation, template specialization, wrapper composition, graph equivalence and shared MIR instance state. Run exhaustive system verification.
- Record automated CLI evidence including exported consumer reload without library sources or a library SNOB. Verify private helpers do not appear in project node discovery. JIT alone is insufficient.

### Verification evidence

- Windows Debug, `snex_fft` at `8e2186ea7` with `5b2abcb4d` merged and local fixes. Baseline: 1320 playground cases and 25 CLI project-context tests passed.
- Final playground: 1320 default, 289 standard, 1076 exhaustive and 96 stress passed. The [library family](../../../tools/snex_playground/system_tests/libraries/Tests.cpp) contributes 40 exhaustive cases. Graph parity checks tree identity and native nodes driven by lowered parameters against handwritten SNEX, not a live graph render.
- Debug CLI: 194 passed, one Python 3.14-only zstd inspection skipped on Python 3.13. Suites: `test_project_context`, `test_project_nodes`, `test_project_report`, `test_project_build`, `test_project_dependencies`, `test_project_inventory`, `test_cli_additions`, `test_lsp`.
- The repeated frame loop passed. Reduced span copy and clamped index regressions passed on interpreter, JIT and SNOB at O0/O3. Project tests verify linked-source invalidation, private helper exclusion and fresh-process mono/poly playback after removing the consumer and library sources.

### Downstream handoff

After verification, integrate the verified revision into the exporter branch before C4.1. Examples and live checks need not block it.

## Libraries.examples - Publish library examples and verify live use

The example selection interview is pending. Complete the remaining former L7 proof after Libraries.verify.

### Acceptance

- Publish runnable examples and transfer the reusable library asset to a clean project. Compare graph DSL and handwritten SNEX processing with local equivalents, including a pinned earlier release.
- Update the [graph DSL](../../snex/graph-dsl.md), [pipeline](../../snex/graph-pipeline.md) and compiler documentation. Cover supported syntax, unsupported cases, vendor compatibility responsibilities and L4-L6.4 outcomes. Do not claim generated DSL types or global library support.
- Record focused automated CLI checks and maintainer-run HISE evidence. JIT success alone does not establish SNOB deployment support.

### Deferred HISE verification

Live cable probes were confirmed. Check original-source interpreter breakpoints, placement filtering, stepping and resume separately in HISE. These checks do not reopen L6.4.

## Other workstreams
- `snex-javadoc` completed J-A foundation, J-C builtin migration and parity pilots, and J-B live help. No parallel HiseScript rewrite. The three scriptnode pilots are not C5.
- `snex-scriptnode-metadata` owns C5.1-C5.4 and C5 verification. Retain J-B.4 and C1 proof including docs-off. C4.5 is independent. Pilot expansion can run alongside D. Hold Width help for DSP review. The C++ exporter is a reference, not a migration or release gate.
- `snex-mir-instance-pointers` owns production A: ordinary JIT and SNOB instance isolation before live program caching, with cold/warm cost measurements. Sequential scenario reset is not simultaneous isolation.
- `snex-snob-project-integration` owns production B loading, specialization and safe replacement, C trust and distribution, and D frontend embedding. Existing factory/slot checks can proceed independently. Program reuse needs A; opt-in runtime configuration needs safe replacement. Delivery needs relevant loading and authorization contracts. Do not gate this entire stream on XML generation or vice versa.
- `snex-graph-dsl` owns C4.5 clone authoring and network-to-DSL snapshots. `snex-interactive-graph` owns H0-H5, live X0-X2 and general interpreter D2-D4 evidence. Reconcile live host checks and record the specific interactive evidence handed to C4.5 without requiring all editor polish. The review prerequisite for editor hardening is satisfied. H owns the editor experience, J-B the structured help binding, and metadata the underlying factory facts.
- `snex-external-editor` combines LSP L1-L5 and standalone DAP D1-D3. [G1 acceptance in Zed](../snex-external-editor/HISTORY.md) opens D1. Standalone debugger implementation and G2 verification remain separate. External grammar publication, revision pinning and reinstall remain a handover, not local extension work.
- `snex-workbench-retirement` owns retirement of dedicated code editing and debugging UX and consumer checks before removal. `snex-hisescript-interop` owns callable bindings, buffer lifetime and consumer safety checks, with no dependency on a legacy session rewrite.
- `snex-api-catalogue` owns registration coverage, validation, OpenAPI and publishing. Strict mode and optional coverage are separate. Coordinate snapshots with J-C.
- This project maintains [guidelines/snex/README.md](../../snex/README.md) for the domain index and authoritative destinations, leaving technical details with their maintainers. It references [guidelines/snex/runtime.md](../../snex/runtime.md) for execution boundaries, [guidelines/snex/snob-format.md](../../snex/snob-format.md) for release compatibility and [guidelines/snex/graph-pipeline.md](../../snex/graph-pipeline.md) for graph compilation and handovers.
