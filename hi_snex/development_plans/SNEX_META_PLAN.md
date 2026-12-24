# SNEX and scriptnode roadmap

Status: M0, A, M1, B through B6.6 and C1-C4 implemented. All 15 builtin recipes have structural fixtures.
B6.6: reference members, callstacks, shared semantic model and LSP inspection/navigation. Zed grammar
sources and captures verified locally; pin the new committed grammar revision before reinstalling.
H0/H1 implemented. H2/H4 builtin graph loading and F5, plus X0/X1 live write-back, work experimentally.
X2, H3-H3.2 and D2-D4 live-verified. H5.3 graph completion reviewed; structured help belongs to J.
Next: [D0 - whole-network execution proof](SCRIPTNODE_NETWORK_TO_SNOB_PLAN.md#d0---whole-network-execution-proof).
Prioritize D/E as a feature sprint. R reviews the prototype before production hardening. Park J until
R is complete, before C5. C4.5 remains deferred.
B6.5 editor and runtime/export parity still need maintainer verification.
Executable graph generation remains D/E. Track cross-project handovers here and
implementation tasks in the linked plans. Paths are relative to this document.

## Main goal

Make visual scriptnode networks and handwritten SNEX equally usable source material for standalone SNOB
processors. Share type knowledge, processing semantics and deployment infrastructure. Keep ordinary SNEX
and C++ DLL export usable independently. The graph DSL is an optional authoring convenience, not a required
intermediate language, runtime or artifact format.

```text
M0. Shared token iterator
   |
   v
A. Metadata foundation
   |
   v
B. Graph DSL prototype
   |
   +--> Feedback into metadata model
   +--> X. Editable Graph DSL <-> scriptnode XML (independent follow-up)
   |
   v
C1-C4. Pilot metadata
   |
   v
D0. Whole-network execution proof
   |
   v
D/E. SNEX hardening and first XML to SNOB exporter
   |
   +--> F. Evaluate DSL as generator target
   |
   v
R. Prototype review and experimental guard retirement
   |
   v
Production hardening: J-A -> J-C -> J-B -> C5 (also respect C4.5 prerequisites)
```

## Milestones and handovers

- [x] **M0 - Shared token iterator.** [Graph DSL plan, M0](GRAPH_DSL_PLAN.md#m0---extract-the-shared-token-iterator).
  Extract reusable lexical infrastructure into `hi_tools`, preserve the SNEX adapter and verify a second
  vocabulary with lazy diagnostic locations. Independent of A; required before B's parser work.
  Debug playground passes without CDB. CDB stops on the templated method overload stress case at
  `snex_jit_TemplateParameter.cpp:364`; pre-refactor status of that assertion is unconfirmed.
- [ ] **A - Metadata foundation.** [Metadata plan, phases 1 and 1a plus selected phase 2 rules](SCRIPTNODE_METADATA_PLAN.md).
  Hand over a small, validated, reloadable catalogue with ordered configuration signatures, wrappers and enough
  connection facts for the pilot. No live graph, compiler or bulk migration required.
- [x] **M1 - Parser handoff.** [Debug entry point](../../tools/snex_compiler/README.md#graph-compiler-handoff-development).
  `expand` / `expand-graph` resolves conditionals and invokes `scriptnode::dsl::Compiler`.
- [x] **B - Graph DSL prototype.** [Graph DSL plan](GRAPH_DSL_PLAN.md).
  The minimal prototype parses an authored AST, validates against the catalogue and writes a scriptnode
  ValueTree. This tree is the instantiated network, shared with the visual editor and downstream exporter.
  `using` declares prototypes, `define @id` creates instances, `export` assembles them. Collections are
  contextual properties (`Parameters`, `Connections`, `ExternalData`), not declarations. Keep normalization
  and reverse simplification separate. B3 links scoped instances, `=>` cables, `<=>` matched parameters
  and indexed external slots. Use the feedback and wet/dry networks as Debug round-trip fixtures. Defer
  dynamic specialization and broad regressions. Return missing structural facts to A. Do not generate
  template arguments such as `NV` in the DSL. B4 adds braced declarations and `template` with scoped
  audio and cable arguments. Expansion precedes serialization. The [recipe checks](../../tools/snex_compiler/graph_tests/check_templates.py)
  verify the 15 builtin factory variants and canonical round trips, not DSP parity. Active blocks still
  lack executable SNEX output.
- [x] **B5 - Graph authoring pilot.** C++-derived Zed grammar, distinct instance captures, graph
  cursor context, metadata-driven completion and optional Markdown hover. First reviewed records:
  `control.xfader` and `fx.reverb`. Editor installation requires publishing the grammar revision.
- [ ] **H and incremental X - Interactive authoring.** [Interactive plan](INTERACTIVE_GRAPH_PLAN.md).
  Reassess editor UX after whole-network JIT execution. Per-instance recompilation is a debugging aid,
  not deployment of a compiled network. Keep source authoritative; use transient bindings to patch literals, annotations, expressions and
  serial sibling order. X2 chooses authored configuration sites. Production hardening remains separate.
- [ ] **J - Shared documentation (parked).** [Javadoc plan and acceptance gates](JAVADOC_PLAN.md).
  J-A: JSON-first parser, UriError diagnostics, ValidatedJSON and ValueTree projection. J-C: Hizywizard,
  Zstd resources, automatic binding and builtin migration. J-B: live graph and SNEX documentation for H5.
  Preserve structural registrations and OpenAPI parity. Do not change HiseScript during J.
- [ ] **X - Offline XML conversion (deprioritized).** [Graph DSL plan, X](GRAPH_DSL_PLAN.md#x---bidirectional-network-conversion-follow-up-not-a-parser-prerequisite).
  Extend NetworkReader -> Simplifier -> Emitter to real XML. Preserve hierarchy, identities, wiring,
  comments and presentation. Optional `<DSL>` provenance covers prototypes, classes, selector groups,
  constants, applications, arguments and typed contracts; network values win. Require stable canonical source after the first conversion, not exact
  recovery of the original file. This does not block C-F or require
  working SNEX bindings for XML-only nodes.
- [ ] **C - Metadata consolidation.** [Metadata plan, remaining phases](SCRIPTNODE_METADATA_PLAN.md).
  C1 complete: `fx.reverb` from paired definitions through v2 JSON, graph and native SNEX tooling and API export.
  C2 complete: `control.xfader` properties, choices and outputs. C3 complete: `envelope.ahdsr` named endpoints and capabilities.
  C4 complete: reversible oversampling. Before C5, follow B6 and C4.5 in the graph DSL plan.
  B6.1-B6.4 complete: typed constants, reusable ranges, context-dependent transformations and matching
  chains (range, default and unit). B6.5 complete: catalogue v3, inverse ranges, typed conversions and
  diagnostic-only suggestions in CLI and LSP. B6.6 implemented. H takes priority before C4.5 clones.
  C5: after J and the existing graph prerequisites, consolidate remaining structural records and migrate
  reviewed website help once into source comments. J-C pilots are not the bulk C5 migration.
  Prove C1 before bulk coverage. Catalogue expansion can continue alongside D. The existing C++ exporter
  remains a reference, not a migration target or release gate.
- [ ] **D0 - Whole-network execution proof (next).** Use one small graph and one standalone SNOB.
  Start with a handwritten equivalent, then generate it from the network. Do not gate on H5 polish, J or C5.
- [ ] **D - SNEX language and library hardening.** [Network plan, phases 1-3](SCRIPTNODE_NETWORK_TO_SNOB_PLAN.md).
  Respect the [portable MIR artifact retirement prerequisite](SNOB_PROJECT_NODE_INTEGRATION_PLAN.md).
  Start [offline interpreter probes](SCRIPTNODE_NETWORK_TO_SNOB_PLAN.md#d---offline-interpreter-probes)
  on handwritten containers. Reuse blink breakpoints to inspect intermediate audio without changing the
  DSL, editable network or production code. This is a debugging aid, not an export prerequisite.
  Verify inheritance, effective callbacks and persistent parameter bindings. Execute handwritten equivalents
  of B's fixtures and verify source-free SNOB reload before implementing the shared SNEX generator.
- [ ] **E - Scriptnode XML to SNOB.** [Network plan, phases 4-5](SCRIPTNODE_NETWORK_TO_SNOB_PLAN.md).
  Generate raw wrapped SNEX through `ValueTreeBuilder`. Compare supported XML, DSL and handwritten inputs
  against the same DSP reference. Unsupported graphs must fail explicitly. Preserve C++ DLL export.
- [ ] **F - Evaluate DSL as generator target.** Compare generated readability, diagnostics, semantic parity
  and maintenance cost against E's direct template output. Record an explicit adopt or retain decision.
  Retaining raw templates and keeping the DSL exclusively for authors is a successful outcome.

## R - Prototype review and experimental guard retirement

- [ ] **Entry:** D/E has demonstrated generated whole-network execution and standalone reload. Review the
  actual authoring, debugging and deployment workflows with the maintainer before starting J, bulk C5 or
  production editor hardening. Do not assume the temporary per-instance execution path is still necessary
  or that whole-network JIT replaces all of its debugging capabilities.
- [ ] **Inventory:** review the entire prototype, not only guarded code. Trace DSL parsing, normalization,
  metadata, XML and source edits, imports, sessions, interpreter/MIR debugging, graph UI, shared MCL/LSP
  tooling, code generation, SNOB loading and tests. Include changes in shared infrastructure, build settings,
  obsolete fallback branches and test-only workarounds. Use the milestone plans and fixtures as a checklist.
- [ ] **Review before cleanup:** record findings by severity with path, evidence, user-visible behaviour,
  risks, disposition (keep, simplify, replace or delete) and verification for each subsystem. Check ownership
  across F5, teardown and queued callbacks, realtime safety, debugger isolation, source/undo correctness,
  semantic duplication, diagnostic recovery, target dependencies, ABI and DSP parity. Agree on removals with
  the maintainer before editing. Distinguish useful behaviour from the workaround that first enabled it.
- [ ] **Retire `HISE_DSL_EXPERIMENTAL`:** classify both sides of each conditional. Delete rejected experiments
  and redundant alternatives; integrate retained behaviour behind only the real feature and target guards
  (including `HISE_INCLUDE_GRAPH_PREPROCESSOR`, `USE_BACKEND` and GUI guards where appropriate). Do not
  simply enable every branch or rename the switch. Remove its definition, overrides and obsolete test matrix
  when the last use is resolved. Preserve tests of retained behaviour outside the experimental guard.
- [ ] **Exit:** land small independently verified cleanup batches. Compare against pre-cleanup baselines for
  D/E execution, graph round trips, editor/debug workflows, ordinary SNEX, LSP and non-DSL paths. Include
  maintainer verification of backend, frontend and project DLL builds and feature-disabled configurations.
  Record dispositions, test evidence and residual risks. Require no unexplained prototype paths or remaining
  switch dependencies; if retirement is blocked, document the precise blocker and obtain explicit agreement
  before carrying it into hardening. Update active plans and handoffs to reflect the retained architecture.

## End-to-end acceptance

```text
Graph DSL -> AST -> NetworkWriter --+
Network XML ------------------------+-> ValueTree -> ValueTreeBuilder -> wrapped SNEX --+
Handwritten SNEX -----------------------------------------------------------------------+-> SNEX compiler -> SNOB
```

For equivalent supported graphs, compare the public interface, sample output, automation timing, events,
state and reset behavior. Reload without original sources, XML, a project DLL or a live `DspNetwork`.
Host-provided external assets still use declared slots. Registration and successful translation alone do
not establish DSP parity.
