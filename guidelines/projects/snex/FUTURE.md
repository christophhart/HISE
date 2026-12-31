# Outstanding work - snex

### Current roadmap

- Post-R baseline: [R](HISTORY.md) and [runtime targets M8](../snex-runtime-targets/HISTORY.md) are accepted. M8 covers representative handwritten and generated networks, SNOB reload and live teardown, not general processor replacement. R host builds remain unverified; live UX checks are deferred. Use the accepted graph DSL snapshot and round-trip tools (B.offline and B.roundtrip) for fixture preparation where useful.
- Deployment baseline: `snex-network-to-snob` D0, M4, M4.alias and M5 are accepted. The [M5 review](../snex-network-to-snob/reference/m5-review.md) records execution and source-free reload for supported XML fixtures, not library-wide coverage or live-host acceptance.
- Ready in parallel: `snex-graph-dsl` C4.5 clone authoring after [B6.5 sign-off](../snex-graph-dsl/HISTORY.md) (21/21 scaling fixtures, 42 exact native/interpreted render comparisons). The mixed numeric promotion defect remains separate.
- `snex-scriptnode-metadata` C4.1 still needs A and C2 acceptance before supplying qualified headless metadata to ValueTreeBuilder. `snex-network-to-snob` M4.1 waits for C4.1 before expanding modulation and external table forwarding. Neither expansion was required for M5.

### Other workstreams
- `snex-javadoc` completed J-A foundation, J-C builtin migration and parity pilots, and J-B live help. No parallel HiseScript rewrite. The three scriptnode pilots are not C5.
- `snex-scriptnode-metadata` owns C5.1-C5.4 and C5 verification. Retain J-B.4 and C1 proof including docs-off. C4.5 is independent. Pilot expansion can run alongside D. Hold Width help for DSP review. The C++ exporter is a reference, not a migration or release gate.
- `snex-mir-instance-pointers` owns production A: ordinary JIT and SNOB instance isolation before live program caching, with cold/warm cost measurements. Sequential scenario reset is not simultaneous isolation.
- `snex-snob-project-integration` owns production B loading, specialization and safe replacement, C trust and distribution, and D frontend embedding. Existing factory/slot checks can proceed independently. Program reuse needs A; opt-in runtime configuration needs safe replacement. Delivery needs relevant loading and authorization contracts. Do not gate this entire stream on XML generation or vice versa.
- `snex-graph-dsl` owns C4.5 clone authoring and network-to-DSL snapshots. `snex-interactive-graph` owns H0-H5, live X0-X2 and general interpreter D2-D4 evidence. Reconcile live host checks and record the specific interactive evidence handed to C4.5 without requiring all editor polish. The review prerequisite for editor hardening is satisfied. H owns the editor experience, J-B the structured help binding, and metadata the underlying factory facts.
- `snex-external-editor` combines LSP L1-L5 and standalone DAP D1-D3. [G1 acceptance in Zed](../snex-external-editor/HISTORY.md) opens D1. Standalone debugger implementation and G2 verification remain separate. External grammar publication, revision pinning and reinstall remain a handover, not local extension work.
- `snex-workbench-retirement` owns retirement of dedicated code editing and debugging UX and consumer checks before removal. `snex-hisescript-interop` owns callable bindings, buffer lifetime and consumer safety checks, with no dependency on a legacy session rewrite.
- `snex-api-catalogue` owns registration coverage, validation, OpenAPI and publishing. Strict mode and optional coverage are separate. Coordinate snapshots with J-C.
- This project maintains [guidelines/snex/README.md](../../snex/README.md) for the domain index and authoritative destinations, leaving technical details with their maintainers. It references [guidelines/snex/runtime.md](../../snex/runtime.md) for execution boundaries, [guidelines/snex/snob-format.md](../../snex/snob-format.md) for release compatibility and [guidelines/snex/graph-pipeline.md](../../snex/graph-pipeline.md) for graph compilation and handovers.

## Correctness - Establish native-reference compiler system tests

Owned directly by `snex` on `snex_fft`, independent of the DSL libraries and exporter workstreams. Use the [compiler correctness proposal](../../proposals/snex-compiler-correctness.md) as the design reference. Keep the existing compiler fixes and six regression fixtures separate from the new system suite.

### Implementation checkpoints

1. Review existing playground parity tests and reuse their compilation, execution and reporting helpers where practical.
2. Add a C++ playground runner with single-source fixtures under `tools/snex_playground/system_tests/` and family-local `Tests.cpp` registration. Keep Python limited to the existing build launcher.
3. Cover coexisting template specializations, qualified root construction and shared storage, and repeated range loops with inlining and loop optimization enabled together.
4. Extend coverage to function dispatch and stateful DSP, preserving state across calls and isolating instances between runs.
5. Provide smoke, standard and exhaustive coverage tiers, focused selection and reproducible failure reports. Document authoring and execution in `tools/snex_playground/system_tests/README.md`.

### Acceptance

- Compare the same fixture against native C++ using SNEX types, the interpreter, MIR at O0 and O3, selected optimization combinations and reloaded SNOB. Check independent expected results for all three motivating defects, even when backends agree.
- Demonstrate deterministic family, fixture and permutation selection. Report the failing input, configuration and expected versus actual behavior so a failure can be reduced to a standalone regression fixture. Keep extended runs opt-in.

- Sync progress: archive - [History](HISTORY.md#correctness---establish-native-reference-compiler-system-tests)
