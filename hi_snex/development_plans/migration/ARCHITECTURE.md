# SNEX project landscape - accepted ownership and routing

The maintainer accepted these boundaries and reviewed the packages. This does not authorize product work.
The 12 projects are flat peers. `snex-migration` is temporary and outside the 12. Source keys refer to the
[inventory](INVENTORY.md); Q1-Q9 refer to [claim research](CLAIM_RESEARCH.md). Those records preserve
section locations, evidence and uncertainties. An implementation or a historical pass is not acceptance.

## Start here: the snex roadmap

**First priority: `snex-network-to-snob`, D0.** Capture one reference render and prove the handwritten
standalone equivalent. The existing inherited-chain validation is not that proof. Do not wait for editor
polish, full metadata, reusable MIR programs or production distribution.

| Workstream | Where to pick up | What is waiting |
| --- | --- | --- |
| 1. Network compilation | `snex-network-to-snob`: D0 with the minimum D fixes | Generated E proof before R; R before J; J and graph prerequisites before C5 |
| 2. SNOB production | `snex-mir-instance-pointers`: baseline and instance isolation | Cache after isolation; safe replacement before runtime configuration |
| 3. Graph authoring | `snex-interactive-graph`: reconcile H checks; `snex-graph-dsl`: B6 parity | Reassess UX after D0; production hardening after R; clones deferred |
| 4. External editor | `snex-external-editor`: live Zed checks and G1 | No standalone debugger development before explicit LSP acceptance |
| 5. Legacy and interop | `snex-workbench-retirement`: compatibility baseline; `snex-hisescript-interop`: binding audit | Neither waits for a new session cutover or SNOB conversion |
| Across streams | `snex-api-catalogue`: preview and coverage gaps | Coordinate prose migration with J-C; optional libraries do not block G1 |

`snex` owns integration choices, priority, review and release decisions. It delegates deliverables directly
rather than mirroring implementation checklists. Use the table to switch context; rows are not serial phases.
The project holding the implementation owns its tests and supplies evidence to the integration review.

## Source and ID map

The key plus original ID identifies a source item. New labels below distinguish collisions, not new approvals
or final graph IDs. Keep this mapping with each package. Use J as the scale: one coherent deliverable with
reviewable phases, not one project per phase, test, file or editor client.

| Agreed owner | Source and retained IDs | Boundary |
| --- | --- | --- |
| `snex` | SNEX_META_PLAN.md (M), R and end-to-end acceptance | Cross-project direction, prototype disposition and integration gates |
| `snex-network-to-snob` | SCRIPTNODE_NETWORK_TO_SNOB_PLAN.md (N), M:D0/D/E/F | Whole-network execution, conversion, parity and generator comparison |
| `snex-snob-project-integration` | SNOB_PROJECT_NODE_INTEGRATION_PLAN.md (S9), production B-D | Host loading, distribution policy and frontend delivery |
| `snex-mir-instance-pointers` | MIR_INSTANCE_POINTER_PLAN.md (I) 0-6, S9:production A | Shared code, independent mutable state and eligible live caching |
| `snex-graph-dsl` | GRAPH_DSL_PLAN.md (B), M:M0/M1/B, C4.5, offline X | Language, semantics, structural conversion and clone authoring |
| `snex-interactive-graph` | INTERACTIVE_GRAPH_PLAN.md (H), H0-H5, live X0-X2, interpreter D2-D4 | Live host loop, graph debugging and embedded editor behavior |
| `snex-scriptnode-metadata` | SCRIPTNODE_METADATA_PLAN.md (C), M:A, C1-C4/C5 | Structural facts, typed extraction and reviewed bulk migration |
| `snex-javadoc` | JAVADOC_PLAN.md (J), decisions 1-13, J-A/J-C/J-B | Shared prose pipeline, migration pilots and live help binding |
| `snex-api-catalogue` | api-catalogue-plan.md (A), phases 1-8 | Registration coverage, OpenAPI projection, validation and publishing |
| `snex-external-editor` | editor-protocols-handoff.md (LSP), L1-L5/G1, DAP D1-D3 | One external tool lifecycle with a hard gate between protocols |
| `snex-workbench-retirement` | WORKBENCH_REFACTOR.md (W), superseding decision below | Remove legacy authoring UX, preserve source-based operation |
| `snex-hisescript-interop` | HiseScriptSnex.md, SNEX_CALLABLE_SIGNATURE_INVENTORY.md (FFI), W callable notes | Binding contracts and consumer compatibility, not a new FFI by default |

Do not confuse inventory key A (API document) with M:A (metadata) or S9:A (MIR). Qualify D/E converter,
S9:D frontend, H:D2-D4 interpreter and LSP:D1-D3 adapter separately. H:X means live edits, B:X offline
conversion. C4.5 retains its historical ID under DSL. J-C is not roadmap C5. LSP:G1 is not analyzer G1.

## 1. Network compilation and the integration gates

### Execution and conversion

- **D0.1 and D0:** retain handwritten inheritance and parameter evidence (Q2). Use gain/tanh/gain with
  independent Drive and Volume if supported. Capture a reference, then compare a handwritten wrapped SNOB
  after removing original files, XML, DLL and live network. D phases 1-3 supply necessary inheritance,
  callback and persistent binding fixes during this proof. Track remaining hardening separately. D0 does
  not require all of D, and D does not wait for D0. Preserve the split discrepancy as a correctness gap.
- **E, phases 4-5:** generate from the validated ValueTree through ValueTreeBuilder and repeat the same
  comparison. Record reference, handwritten and generated results separately: interface, mono/stereo audio,
  tolerances, defaults, automation timing, events, state and reset. Reject unsupported inputs explicitly.
  Preserve independent C++ DLL export. DSL and XML may feed the same tree; DSL is not a mandatory target.
- **F:** after direct generation is measurable, compare the DSL target against raw templates. The converter
  owns the evaluation; `snex` records the integration choice. Retaining templates is valid. F does not gate R.
  Keep N's offline interpreter probes and independent library parity work separate from the minimum proof.
  The converter owns probe scenarios; H owns shared debugger behavior. Do not import speculative optimizations.

### R, documentation and catalogue rollout

- **R belongs to `snex`.** Enter after generated execution and standalone reload. Review actual workflows
  with the maintainer, including unguarded paths, realtime behavior, rollback, debugger isolation and ABI.
  Decide what to keep, simplify or remove. Subsystem owners implement agreed cleanup and preserve tests.
  Exit with before/after evidence for ordinary SNEX, graph, editor, deployment and feature-disabled paths,
  including maintainer backend/frontend/DLL checks. Retire `HISE_DSL_EXPERIMENTAL` by disposition, not by
  enabling it everywhere. Explicitly agree any residual blocker before hardening. Correctness is not deferred.
- **J stays parked until R.** J-A owns parsing, diagnostics and JSON/tree round trips. J-C owns resource
  generation, binding, fluent overrides, builtin prose migration and parity pilots. J-B owns live SNEX and
  graph help through existing reports. Preserve docs-off behavior, stable operation IDs and H5's first direct
  matched-target inheritance rule. No HiseScript changes. H owns the editor experience, not a second binder.
- **C5 waits for J-B and graph prerequisites, including C4.5.** Keep M:A and C1-C4 as implemented pilot
  history, not a replacement B roadmap (Q1). Preserve C1 reverb docs-off proof and Width review hold, C2
  xfader choices, C3 distinct Gate endpoints and C4 reversible oversampling. Retain v3 validation, not v2.
  Old phases 1/1a supply ordered signatures, independent guards and bindings; 2/3 supply index mapping,
  callback/no-op detection and extraction checks; 4/5 supply one-time family migration, consumer coverage
  and zero unexplained differences. Resolve pilot exceptions before bulk reviewed prose import. C owns
  structural records and C5 coverage; J-C pilots are not bulk C5. No C++ exporter rewrite requirement.

## 2. SNOB production

- **Production A delegates to I once.** Keep phases 0-6 together: measure baseline, introduce instance-relative
  storage and hidden argument, isolate construction/teardown, exclude active host callables, verify simultaneous
  instances before cache reuse. Preserve per-artifact validation and ordinary JIT behavior. Sequential scenario
  reset is not concurrency evidence (Q7). No persistent cache commitment.
- **Production B:** absorb S9 phases 7-8 outstanding factory, slot binding, switching and persistence checks.
  Use actual processing specs and safe replacement with rollback; runtime configuration follows replacement.
  A is the preferred first investment, not a blanket blocker for B's baseline host checks. Reuse depends on A.
- **Production C and D:** define distribution, compatibility and trust policy; retain the open v9 authoring
  policy question (Q7). Frontend delivery needs the applicable loading and authorization contracts. Keep
  headless, desktop, real-host and cross-platform checks explicit. Do not assume v8 results prove v9 parity.
  S9 phases 1-6 and portable transport retirement are evidence, not a new dependency on N or a MIR removal (Q3).

## 3. Graph authoring

- **B:** keep M0/M1, B2-B5 and B6.1-B6.6 as implementation history with explicit parity gaps. Own grammar,
  linking, scaling semantics and diagnostics. C supplies native facts, not duplicated tables in clients.
  Preserve the 15 structural recipe fixtures without claiming DSP equivalence. After the interactive pass,
  revisit deferred C4.5 capacity vs count, replication, broadcast and boundary checks before C5. Agree the
  required H evidence at review rather than silently requiring every polish item. Scratch is not a fixture.
- **H:** distinguish H0/H1 interfaces and identity from experimental H2/H4 loading and F5, H3-H3.2 placement
  debugging and X0-X2 source edits. Preserve reported live checks and unconfirmed individual cases (Q4).
  Keep general interpreter D2-D4 evidence here as shared implementation history, not new DAP work. H5 owns
  embedded parity and shared GraphCompletion behavior. Reassess after D0; production hardening follows R.
- **Separate X paths:** H patches authored locations with transient maps. Optional B:X aims at canonical
  offline XML convergence, never rewriting live files. It does not block the converter or catalogue.

## 4. External editor

One project replaces the proposed LSP/DAP split. L1-L5 implementation and protocol evidence are retained,
not repeated. G1 needs maintainer acceptance after live repair, completion insertion/ranking, hover, navigation
and missing-server highlighting checks (Q6). Preserve external grammar publication, pin and reinstall as a
handover, not a local extension project. Only after G1 start DAP D1 adapter, D2 execution and inspection,
D3 editor acceptance. Host debugger features and graph-only references do not imply standalone DAP support.

## 5. Legacy nodes and HiseScript interoperability

- **Supersedes W's live cutover.** Legacy `snex_node`, oscillator, timer and related nodes remain read-only
  for code authoring. Remove their dedicated code-editing and debugging UX. Existing projects still load
  and compile SNEX source and must execute and export compatibly. No artifact requirement, SNOB conversion
  or wholesale SnexSession migration. Establish representative compatibility cases before removal and repeat
  them afterwards. Preserve required compilation paths, standalone playground, test runner, shared editors,
  graph sessions and direct `core.expr`. Remove infrastructure only after its consumers are accounted for.
  Keep W's root lifetime, isolation and parser rationale as reference; Q4 shows why deleting all WorkbenchData
  immediately would break live consumers. Q9 is an unconfirmed regression, not a retirement prerequisite.
- **Interop:** reconcile actual creation, scalar and borrowed block contracts with the consumer audit (Q8).
  Check arity, payload, synchronous safety, frontend parity and lifetime across recompilation. This work does
  not wait for W's superseded cutover. Layout fixtures do not authorize named schemas, general object transfer
  or cross-language stepping. Keep those design notes recoverable outside the active roadmap.

## Cross-cutting API ownership

`snex-api-catalogue` retains phases 1-2 and builtin batches as history. Reconcile optional 3.4-3.8 coverage,
then distinguish working collection/export in 4-6 from strict validation and remaining schema work (Q5).
Phase 7 retains viewer review and publishing handover. Phase 8 routes to external-editor G1, not a second
acceptance gate. Supply export snapshots and parity checks to J-C; J owns comment extraction, C owns node
facts, API owns OpenAPI. Optional coverage and publishing do not block LSP. Coordinate new prose with J-C
rather than maintaining two authoring systems.

## Relationship and coverage checks for initialization

- **Prerequisites:** record only actual gates above. In particular use the handwritten result as the input
  to E's comparison and the generated result as R's input. Never gate D0 on E. G1 -> DAP and J-A -> J-C ->
  J-B are local sequences. Cross-project gates are proposals until actual milestone IDs exist.
- **Delegation:** `snex` routes directly to the implementing owner in the map. Route production A straight
  to MIR, not through an integration proxy. A delegated item has no second approval. R is a real review.
- **Optional integration:** F, offline X, probes and publication can use stable outputs without blocking their
  producers. **Context only:** shared contracts, prior test reports, historical filenames and external tools.
- **No extra projects by default:** retain E7 exporter/runner and AN analyzer contracts and verification
  history as references. Preserve their unresolved checks and provider boundary without reviving completed
  sequences. Keep CLI and playground instructions in place. Index shared facts and the recommended v9 format
  contract under the separate shared-knowledge milestone. Protect all inventory skip locations, including
  `SNOB plugin.md` and `scratchpad.snex`; no project assignments for speculative material.
- **Review status:** The landscape and all 12 packages are accepted. Project initialization and graph
  registration remain outstanding. Confirm the specific interactive evidence for C4.5 at handover.
