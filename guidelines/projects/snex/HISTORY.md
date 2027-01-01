# History - snex

### MIR instance isolation and live reuse - Windows x64 follow-up

- Reviewed `snex-mir-instance-pointers` through `a384e5e39`. Eligible SNOB instances share code, not roots,
  native lifetimes or runtime bindings. Automatic reuse lasts only while a matching program is live.
  Providers, project dependencies, host declarations and compiler capture bypass automatic lookup.
- [Windows M6 verification](../snex-mir-instance-pointers/M6-verification.md): 1285 playground cases,
  four exact Windows M0 replays, three forwarding checks and 29 focused CLI passes (one Python-version skip).
  InstanceEcho validated hits were 13.58x faster than independent repeated loads. Explicit siblings were
  683.74x faster but skip artifact processing. Neither result measures plugin startup or historical M0
  cold-load parity. The separate compilation baseline did not run without Git revision metadata.

### Source-reported history

- Source: `hi_snex/development_plans/migration/drafts/snex.md`. Provenance, not dependencies: [original roadmap](../../../hi_snex/development_plans/migration_payload/SNEX_META_PLAN.md), [accepted landscape](../../../hi_snex/development_plans/migration/ARCHITECTURE.md), [inventory](../../../hi_snex/development_plans/migration/INVENTORY.md) and [claim checks](../../../hi_snex/development_plans/migration/CLAIM_RESEARCH.md). The original unchecked A and portable transport prerequisite are historical, not restart instructions.
- `snex-network-to-snob` D0.1 demonstrates inherited handwritten chains, not deployed audio parity.
- `snex-graph-dsl` M0 token sharing and M1 expansion are implemented. The original CDB template assertion baseline is unknown. B through B6.6 has implementation evidence. Interpreted/exported scaling and live grammar checks remain distinct.
- `snex-scriptnode-metadata` A and C1-C4 have implementation evidence. The 15 recipe fixtures test structure, not sound. Catalogue v3 supersedes v2.
- `snex-interactive-graph` H0/H1 are implemented; H2/H4 are experimental. Live X and H3/debugger reports do not itemize every host scenario. H5.3 completion was reviewed, not all H5 parity.
- `snex-external-editor` LSP protocol passes and earlier maintainer diagnostics/completion checks do not establish G1.
- `snex-workbench-retirement` supersedes the proposed live cutover. `snex-hisescript-interop` has an existing binding subset. The `snex-api-catalogue` preview exists.

Subsequent owner records supersede the earlier status above:

- [H4 accepted](../snex-interactive-graph/HISTORY.md): the maintainer confirmed the Debug teardown leaks were gone and the SNEX selector listed the correct processor's files. Non-DSL Script FX recall was deferred to R. This does not verify the later F5 revision or final live recall behavior.
- [G1 accepted](../snex-external-editor/HISTORY.md): live standalone Zed LSP sign-off opened DAP work. No new platform, revision or case-by-case evidence was recorded. Grammar publication and standalone debugger verification are separate.
- [API catalogue 3.4-3.7 accepted](../snex-api-catalogue/HISTORY.md): optional data policies, parameters, containers, wrappers, FFT and sample analysis. This does not cover shared native records, strict export or publishing.
- Implemented: the macOS compiler and playground scripts share [build-job resolution](../../../tools/snex_build_jobs.py). A positive `HISE_BUILD_JOBS` takes precedence over Xcode's `IDEBuildOperationMaxNumberOfConcurrentCompileTasks`; without a valid limit, Xcode schedules automatically. Windows is unchanged. No separate acceptance is recorded.


## R - Prototype review and experimental guard retirement

- archive: First cleanup batch removed 30 of 120 experimental conditional groups, promoted DSL source mapping and write-back support, and preserved GUI and headless guards. Static comparison against the enabled baseline passed; builds and runtime tests remain outstanding.

- archive: Second cleanup batch removed networkOnly and the prototype reverse-compilation round trip. compile() now returns the network tree and source mappings directly, preserving explicit DSL conversion and executable-generation diagnostics. Fixed two CLI regressions. Debug CLI build, eight focused tests, structural round trips and graph diagnostics passed. Graph lifecycle and legacy Script FX recall checks remain outstanding.

- archive: Unified XML and SNEX network discovery with duplicate suppression. Loading a graph preserves unrelated networks, and failed SNEX compilation no longer falls back to embedded snapshots. Static checks passed; live verification remains deferred.

- archive: Removed pendingGraphId and automatic selection recovery. Dropdown-selected networks no longer require Engine.createDspNetwork(). The final lifecycle change was not live-tested.

- archive: The queued editor F5 callback now captures only the resolved graph File instead of retaining the session and source string. Removed the obsolete direct session compilation fallback.

- implemented: Cleanup completed with genuine build guards preserved and two LSP documentation regressions resolved. Playground: 1009 passed; LSP: 51 passed; focused CLI: 27 passed, 1 skipped; graph round trips passed. The skip was independent zstd inspection requiring Python 3.14. These checks preceded the final F5 change.

- archive: Restored the original compileScript() signature and removed the file-specific compilation argument. Builds and UX tests remain outstanding for this change.

- accepted: Maintainer accepted R with the final F5 rule: rebuild all SNEX-backed networks with existing source files on F5 from either editor; preserve networks otherwise. Automated regression evidence predates the final F5 revision. Host builds unverified; UX testing deferred until real use.

- [R1 - Agreed UX and deployment model](reference/r1-ux.md) is the target for subsequent review passes, not implementation evidence.
- [R2 - DSL compilation, XML ownership and reverse conversion](reference/r2-graph-pipeline.md) records the compiler boundary, detached graph rules and XML audit for R3.
- [R3 - Interactive graph lifecycle](reference/r3-interactive-graph.md) covers recall, callable refresh, session ownership, source synchronization and undo.
- [R4 - Debugger, graph UI and language services](reference/r4-editor-debugger.md) covers debug controls, breakpoint isolation, shared diagnostics and standalone DAP.

- [R5-R7 - Execution, runtime targets and guard retirement](reference/r5-r7-review.md) records the agreed decisions, M5 and M8 evidence limits, cleanup owners and checks. Both prerequisites are complete. The switch is removed; see the checkpoint for automated results and outstanding build coverage. UX verification is deferred until real use.

**Historical review checklist (not outstanding work).** The acceptance record above supersedes the original criteria below. HISE backend, frontend, project DLL and disabled-feature builds remain unverified. Live UX checks are deferred until real use.

- Inspect guarded and unguarded DSL and normalization, metadata, source/XML edits, imports, session ownership, debugger, graph UI, MCL/LSP, code generation, loading, tests, shared code, target settings and obsolete fallbacks. Start at `hi_dsp_library/dsl/dsl_Compiler.cpp`, `hi_scripting/scripting/scriptnode/api/DspNetwork.cpp` and `hi_snex/snex_snob/SnobRuntime.cpp`.
- Review `dsl::Emitter` and any XML fields used only to reconstruct DSL source. Keep inspection and migration separate from deployment and live write-back. Preserve runtime properties and live source mappings.
- Check F5 teardown and queued callbacks, realtime safety, debugger isolation, undo, diagnostic recovery, duplicated semantics, ABI and DSP parity.
- H4 recall: F5 from either editor rebuilds all loaded SNEX-backed networks with existing source files before onInit. Other compilation preserves networks. Live retesting is deferred.
- Agree dispositions before removal. Record severity, location, evidence, observable behavior, owner, risk, keep/simplify/replace/delete decision and verification for each finding. Separate useful behavior from its original workaround. Keep cleanup changes with their subsystem owners.
- Coordinate small owner-verified cleanup batches and compare them against baselines. Update handovers to reflect the result.

### Acceptance

Historical criteria, not a request to reopen R:

- Classify both sides of every `HISE_DSL_EXPERIMENTAL` branch, including test workarounds, with no unexplained paths. Retain genuine `HISE_INCLUDE_GRAPH_PREPROCESSOR`, `USE_BACKEND` and GUI guards, not a renamed or always-on experimental switch.
- After the last use, remove the definition, overrides and obsolete matrix; preserve tests of retained paths.
- Require ordinary SNEX, graph round trips, editor/debug, LSP, D/E and non-DSL comparisons, plus maintainer backend, frontend, DLL and disabled-feature checks.
- Document residual risks. Any remaining switch dependency requires a specific blocker and explicit agreement before hardening.

- Sync progress: R7 reviewed 120 experimental conditional groups across 36 files, including seven explicit alternative branches. Removed blanket teardown from both script compilation and graph selection.


## Correctness - Establish native-reference compiler system tests

### Implementation reflection

#### Discoveries

- The specialization defect produced 3737 instead of 3753 across every tested backend. The incorrect constants were already present in the AST, showing why backend agreement alone cannot establish correctness.
- The three defects escaped 1285 passing playground cases because they involved interacting features: coexisting specializations, repeated optimized expansion and namespaced construction. Higher-level DSP and library scenarios exposed combinations that isolated feature tests missed.
- Native SNEX span initialization can differ from std::array initialization: a single supplied value fills the span rather than zero-initializing its remaining elements. Standard library substitutes can therefore introduce false reference expectations.
- A deliberately wrong independent expectation failed even with native and MIR agreement. Loading two SNOB runtimes before interleaving stateful calls checks isolation after compiler destruction.
- Alias-loop input 0 returned 97 rather than 217 only in MIR O0 and reloaded SNOB O0. A call-site spill reinitialized the accumulator every iteration. Taking the local address directly retained identity. The reduced regression returned 2 instead of 5 before the fix. O0 now has an explicit smoke case.
- All SNEX configurations returned the wrong stereo taps because dependent local constructor selection preceded specialization. Resolving the local type first restored the runtime cursor. Native comparison caught a shared front-end error.
- BinaryOpOptimisation rewrote state = state * 2 + x as state += x. Only a direct variable operand on plain assignment now qualifies. The focused case returned 4 instead of 7 before the fix.
- Sample-by-sample tanh comparisons cannot detect incorrect block splitting. A core::peak fixture reporting the last slice's peak distinguishes frame, event and fixed-block boundaries.
- Generated compositions exposed three defects missed by handwritten fixtures: repeated frame and event wrappers resolved callbacks incorrectly, and nested fix_block wrappers reused the outer cursor, silently skipping audio after the first chunk. Permanent regressions cover all three.
- Reduced repeated-wrapper regressions also exposed retained compiler types after execution. The runner now checks compiler type release for each configuration alongside output correctness.

#### Dogfooding friction

- The snex_compiler CLI aborted with a Visual Studio assertion on a valid repeated range loop at O3. Running the isolated playground fixture under CDB exposed a repeated MIR register declaration and narrowed the failure to Inlining combined with LoopOptimisation; inlining alone passed.
- The CLI interpreter returned incorrect namespace values while ordinary namespaced variables passed in the playground. Focused playground constructor fixtures instead reported invalid native root storage, providing a more precise diagnostic than the CLI results.

#### Follow-ups

- The source freshness check catches missing and newer headers, not backdated source or copied binaries. The fixed standard covering set targets Inlining and LoopOptimisation only.

#### Dead ends

- Per-node native adapters passed the initial wrapper tests but excluded handwritten children and whole chains. The original exporter fixtures missed this because the JIT eligibility gate excluded special containers despite existing generation logic.

<!-- end implementation reflection -->

- archive: Fixed template specialization lookup, repeated unrolled MIR reference declarations and qualified interpreter root storage. All six regression fixtures passed 48/48 playground, CLI and reloaded SNOB checks. Three shared-storage and three MIR forwarding tests passed. Full playground suite not run. System test infrastructure remains separate.

- accepted: Accepted the 25-source baseline across eight families: 7 smoke, 144 standard and 204 exhaustive cases passed. Three newly discovered compiler defects fixed with permanent regressions. Post-merge system verification continues under the standing snex_fft integration policy in PLAN.md.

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


## Libraries.verify - Verify integrated library correctness

### Implementation reflection

#### Discoveries

- Changing only a private library implementation left project --outdated empty and rendered 0.125 instead of 0.375. Comparing the existing SNOB source hash to the linked input fixes inspection and dependency reuse without a format change.
- A dependent span subscript resolved after vector parsing and lost value-copy semantics. The generated index limit kept its callee ID while its scope moved to the caller. Local raw reductions exercise both without disabling C++ compatibility checks.
- Four Windows definition tests exposed mismatched drive escaping between client document URIs and library navigation. Matching the client's drive separator restored all 73 LSP tests.

#### Friction

- The handoff removed the L7 delegation but the automatic merge retained C4.1's reference to retired L7. Retargeted it to Libraries.verify and kept the pending interview with Libraries.examples.

<!-- end implementation reflection -->


- accepted: Maintainer accepted integrated library verification. Verified snex_fft 06a2a311a was merged into snex-exporter-refinements at ce62e0f8c. The exporter checkout passed 1324 default and 1076 exhaustive Debug cases. Examples and live HISE checks remain separate.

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

## Validation - Share strict JSON validation and schema conversion

### Implementation reflection

#### Discoveries

- Native setReturnType() uses returnType, unlike SNEX's $returnType. The base OpenAPI projection treated native returns as request arguments. Explicit native return metadata now distinguishes responses without reserving an argument name.

#### Friction

- The playground default runner only selects its own suites. Added an explicit validated_json selector that requires both registered hi_tools fixtures so missing registration cannot silently pass.

<!-- end implementation reflection -->

- accepted: Maintainer signed off on the verified shared validation baseline.

Independent hi_tools baseline. Preserve legacy SNEX validation and OpenAPI output. Test opt-in strict
JSON values, indexed diagnostics, constraints, detached schema import/export and recursive OpenAPI
fields. Keep transport, scripting and plugin code out. Record extraction files and verification evidence.
