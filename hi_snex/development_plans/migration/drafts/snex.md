# snex - SNEX and scriptnode coordination

North Star: Make visual scriptnode and handwritten SNEX equally reliable ways to build, debug and deploy DSP.

Enable HISE developers to build, debug and deploy high-performance DSP processors using either visual
scriptnode networks or handwritten SNEX, with consistent behavior across both workflows.

`snex` is a peer of the implementation projects, not their parent. It owns priority, cross-cutting decisions,
integration reviews and release gates. Implementation backlogs stay with their owners.

## What are we trying to ship?

A developer can author a supported processor visually in scriptnode or directly in SNEX, then run it as
one standalone SNOB with the same public interface and DSP behavior. Preserve ordinary SNEX and native C++
DLL export as independent paths. The graph DSL is optional authoring syntax, not the deployment format.

```text
Graph DSL -> authored model -> NetworkWriter --+
Network XML ----------------------------------+-> ValueTree -> wrapped SNEX --+
Handwritten SNEX -------------------------------------------------------------+-> compiler -> SNOB
```

A v9 SNOB contains prepared source for local compilation. Standalone means no original source files, XML,
project DLL or live DspNetwork at load time. Declared assets still come from the host. Loading individual
nodes for debugging is not whole-network execution. Portable MIR transport is retired; native MIR is not.

## Where to work next

**First: `snex-network-to-snob`, D0.** Capture one reference and a handwritten standalone render. Use only
as much D hardening as the proof needs. Then E generates the same network and repeats the proof. The first
integration decision here is R, after generated execution and reload, not after compilation alone.

Delegate directly to the owners below. A proxy has no separate approval. Priority is not a global queue.

### 1. Network compilation and rollout

- `snex-network-to-snob` owns D0/D/E and the F evaluation. D0.1 demonstrates inherited handwritten chains,
  not deployed audio parity. D phases 1-3 cover language, callbacks and persistent bindings. E phases 4-5
  cover eligibility, generation and CLI verification. Before the shared generator, prove handwritten reload
  for the selected supported fixtures. Compare XML, DSL and handwritten forms against one reference. D0
  does not wait for E, broad library coverage, clones, MIR sharing, editor polish, J or C5.
- `snex` owns R and the decision on F. Once E can be measured, compare direct templates against a DSL
  target on readability, diagnostics, parity and maintenance. Retaining templates is valid. F does not gate R.
- `snex-javadoc` owns J-A parser and projection, J-C generated prose, builtin migration and parity pilots,
  then J-B live help. Park J until R. No parallel HiseScript rewrite. The three scriptnode pilots are not C5.
- `snex-scriptnode-metadata` owns A and C1-C4 history and C5 bulk consolidation. C5 needs the J sequence,
  C1 proof including docs-off, B6 and C4.5. Pilot expansion can run alongside D. Hold Width help for DSP
  review. The C++ exporter is a reference, not a migration or release gate.

### 2. SNOB production

- `snex-mir-instance-pointers` owns production A directly: ordinary JIT and SNOB instance isolation before
  live program caching. Measure cold/warm costs. Sequential scenario reset is not simultaneous isolation.
- `snex-snob-project-integration` owns production B loading, specialization and safe replacement, C trust
  and distribution, D frontend embedding. Existing factory/slot checks can proceed independently. Program
  reuse needs A; opt-in runtime configuration needs safe replacement. Delivery needs the relevant loading
  and authorization contracts. Do not gate this entire stream on XML generation or vice versa.

### 3. Graph authoring

- `snex-graph-dsl` owns M0/M1 and B language history, outstanding B6 scaling checks, deferred C4.5 clone
  authoring and offline X. Preserve clone capacity vs active count and broadcast checks. Offline canonical
  XML conversion is optional and does not block compilation. Clone scratch is not an acceptance fixture.
- `snex-interactive-graph` owns H0-H5, live X0-X2 and general interpreter D2-D4 evidence. Reconcile live
  host checks, then hand off the interactive results needed by C4.5. Record the specific evidence at that
  handoff; do not make all editor polish a prerequisite. Production editor hardening waits for R. H owns the
  editor experience, J-B the structured help binding, and metadata the underlying factory facts.

### 4. External editor

- `snex-external-editor` combines LSP L1-L5 and standalone DAP D1-D3. Next is live Zed verification and
  explicit maintainer G1 acceptance of LSP before starting DAP. Keep external grammar publication, revision
  pinning and reinstall as a handover, not local extension work. Graph debugger checks cannot satisfy G1.

### 5. Legacy nodes and interop

- `snex-workbench-retirement` supersedes the proposed live cutover. Retire dedicated code editing and
  debugging UX. Preserve legacy source loading, compilation, execution and export. No mandatory conversion
  to SNOB or SnexSession. Keep shared tools and the standalone playground; check consumers before removal.
- `snex-hisescript-interop` owns existing callable bindings, buffer lifetime and consumer safety checks.
  The binding subset exists. General reference transfer and named schemas are not implied. No dependency
  on a legacy session rewrite.

### Across streams

`snex-api-catalogue` owns registration coverage, validation, OpenAPI and publishing. The preview exists;
strict mode and optional coverage are separate. Coordinate snapshots with J-C. Do not block G1 on publishing.

## R - prototype review and experimental guard retirement

This is a local integration review, not a delegated checkbox. Keep each cleanup change with its subsystem.

1. **Entry.** Require generated standalone execution and reload evidence from E. Review authoring, debugging
   and deployment workflows with the maintainer. Baseline before cleanup. Decide which per-instance paths
   still earn their cost; do not assume whole-network JIT preserves individual debugging.
2. **Inspect both guarded and unguarded paths.** Include DSL and normalization, metadata, source/XML edits,
   imports, session ownership, debugger, graph UI, MCL/LSP, code generation, loading, tests, shared code,
   target settings and obsolete fallbacks. Start at `hi_dsp_library/dsl/dsl_Compiler.cpp`,
   `hi_scripting/scripting/scriptnode/api/DspNetwork.cpp` and `hi_snex/snex_snob/SnobRuntime.cpp`.
   Check F5 teardown and queued callbacks, realtime safety, debugger isolation, undo, diagnostic recovery,
   duplicated semantics, ABI and DSP parity.
3. **Agree dispositions before removal.** For each finding record severity, location, evidence, observable
   behavior, owner, risk, keep/simplify/replace/delete decision and verification. Distinguish useful behavior
   from the workaround that introduced it. Do not defer existing correctness or safety defects until R.
4. **Exit.** Compare small owner-verified batches against baselines. Classify both sides of every
   `HISE_DSL_EXPERIMENTAL` branch, including test workarounds. Require no unexplained paths. Retain real
   guards (`HISE_INCLUDE_GRAPH_PREPROCESSOR`, `USE_BACKEND`, GUI), not a renamed or always-on switch.
   Remove the definition, overrides and obsolete matrix after the last use; preserve tests of retained paths.
   Require ordinary SNEX, graph round trips, editor/debug, LSP, D/E and non-DSL comparisons, plus maintainer
   backend, frontend, DLL and disabled-feature checks. Document residual risks. Any remaining switch dependency
   needs a specific blocker and explicit agreement before hardening. Update handovers to match the result.

## Evidence to carry into reviews

- M0 token sharing and M1 expansion are implemented. The original CDB template assertion baseline is unknown.
  A, B through B6.6 and C1-C4 have implementation evidence. The 15 recipe fixtures test structure, not sound.
  Catalogue v3 supersedes v2. Interpreted/exported scaling and live grammar checks remain distinct.
- H0/H1 implemented; H2/H4 experimental. Live reports for X and H3/debugger work do not itemize every host
  scenario. H5.3 completion was reviewed, not all H5 parity. LSP protocol passes and earlier maintainer
  diagnostics/completion checks do not establish G1.
- For each supported equivalence claim record fixture, build, channels, voices, block schedule, input,
  automation, events and assets. Compare interface, defaults, samples, timing, modulation, state and reset
  with stated tolerances. Distinguish handwritten vs generated, implementation vs observed result, and
  maintainer verification vs acceptance. Unsupported networks must fail explicitly. A v8 exchange or a
  Windows native runner smoke test is not a v9 cross-platform result.

## Document relationships to register after initialization

These are project-level intentions, not existing graph entries or execution gates. Use repository-relative
paths. Record each relationship once when the owner exists. Keep local sequencing in the owning project.

- `maintains` [guidelines/snex/README.md](../../../../guidelines/snex/README.md): keep the domain index and
  authoritative destinations current. Technical details belong with their maintainers.
- `references` [guidelines/snex/runtime.md](../../../../guidelines/snex/runtime.md) for execution boundaries.
- `references` [guidelines/snex/snob-format.md](../../../../guidelines/snex/snob-format.md) for release compatibility.
- `references` [guidelines/snex/graph-pipeline.md](../../../../guidelines/snex/graph-pipeline.md) for R and handovers.

Provenance, not dependencies: [original roadmap](../../migration_payload/SNEX_META_PLAN.md),
[accepted landscape](../ARCHITECTURE.md), [inventory](../INVENTORY.md) and [claim checks](../CLAIM_RESEARCH.md).
The original unchecked A and portable transport prerequisite are historical, not instructions to restart them.
