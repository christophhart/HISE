# SNEX migration inventory

## Overview

The 11 files in `hi_snex/development_plans/migration_payload/` (P) are the primary inputs, not staging.
Five more originals sit directly in `hi_snex/development_plans/` (L). The sweep below adds tool and guideline
references. Only `L/migration/` (S) contains migration outputs and the brief. Nothing is cleared for removal.

Read by group. Each heading gives a source key, path and rough context cost (k = thousand tokens, estimated
from line counts and text density, not tokenizer measurements). Numbers within entries are source lines at
inventory time. Keys plus section IDs are the coverage ledger: append actual destinations and evidence at
review, retaining the original IDs even after splits. Routes below are candidates, not project assignments.
All results are reported by documents, not rerun or source-verified. Q labels identify claim-research leads.

- Start with M for priority, N for execution progress, S9 for artifact compatibility. Local checkpoints often
  postdate their own checklists. Keep experimental, implemented, tested and maintainer-accepted distinct.
- Keep stable tool instructions in place. A flat internal index should suffice: most domains have one proposed
  contract or an existing home. No evidence yet for `guidelines/snex/` subdirectories.
- A dedicated internal SNOB specification is warranted: S9, H0, the compiler README and the C++ exporter split
  compatibility, parameter metadata, specialization and validation across different generations. Extract the
  verified v9 contract once; link CLI usage and production policy separately. Exact encoding, bounds and loader
  rejection rules need confirmation. Substantial new specification research is not extraction.

## Shared destinations for project packages

Use the [developer index](../../../guidelines/snex/README.md) from `snex`. When staging packages, link the
relevant contracts below with paths relative to each draft. Keep verification and ownership in the projects.

- `snex-graph-dsl`: maintain the [language reference](../../../guidelines/snex/graph-dsl.md) with feature
  changes. Share the [pipeline](../../../guidelines/snex/graph-pipeline.md) with `snex-interactive-graph`
  and `snex-scriptnode-metadata` (B, H, C).
- `snex-network-to-snob` and `snex-snob-project-integration`: [v9 format](../../../guidelines/snex/snob-format.md)
  and [runtime](../../../guidelines/snex/runtime.md) (N, S9, E7). Use the runtime for `snex-mir-instance-pointers`
  and `snex-workbench-retirement` (I, W); distinguish present behavior from proposed changes.
- `snex-hisescript-interop`: [callables](../../../guidelines/snex/callables.md) (FFI). Retain per-consumer
  evidence and design alternatives separately.
- `snex-external-editor`: [compiler guide](../../../tools/snex_compiler/README.md) and pipeline (LSP, H).
  `snex-api-catalogue` and `snex-javadoc`: [authoring guide](../../../guidelines/style/snex-api-documentation.md)
  and compiler guide (A, J). Do not document the proposed J pipeline as current behavior.

## Direction and network execution

### M - P/SNEX_META_PLAN.md (~3k)

- 1-51, 147-end: retain coordination and acceptance. Visual XML and optional DSL converge on ValueTree;
  handwritten SNEX remains independent. Compare interface, samples, events, automation, state and reset after
  standalone reload; declared host assets remain external. Keep ordinary SNEX and C++ DLL export independent.
- 52-119: split implementation detail to the records below; retain handovers, optional F generator decision
  (raw templates are a valid outcome), deferred offline X and C4.5. M0 reports Debug without CDB; the
  template-overload assertion under CDB has no confirmed baseline. Q1: A unchecked vs header and C completed
  foundation; v2 pilot history vs v3; B6.5 completion vs outstanding parity checks.
- 120-146: preserve R after generated D/E execution and reload, before J, bulk C5 and production editor work.
  Review guarded and unguarded paths, agree removals, compare baselines and disabled/target builds with
  maintainer. Retire `HISE_DSL_EXPERIMENTAL` by disposition, not blanket enablement. Not migration cleanup.

### N - P/SCRIPTNODE_NETWORK_TO_SNOB_PLAN.md (~7k)

- 1-39: latest D0.1 evidence. Inherited native chains, ordered construction/reverse unwind, plain/list bindings,
  indexed setters and declaration-based callback discovery. macOS Debug 989 playground, 9 focused CLI, 50 LSP
  reported. Preserve fixture names and limitations (not general exception unwind or parameterized roots).
- 40-71: import sprint rules and D0 acceptance. Q2: empty-chain ABI validation is not gain/tanh/gain audio.
  Record reference, handwritten wrapped reload and E-generated reload separately with identical state, input,
  channels, automation and tolerances. D supplies minimum blockers; E repeats the proof, not a prerequisite
  for starting D. No full coverage, J, C5 or H5 gate. Exceptional shortcuts go to R, not correctness defects.
- 72-168: extract XML eligibility -> `ValueTreeBuilder::Format::JitCompiledInstance` -> inherited wrapped SNEX,
  NV vs channels, wiring and DLL preservation. Archive Windows probe chronology; compare old failures with
  D0.1 before reuse. Keep split discrepancy (0.125 serial vs 0.25 parallel) visible, not evidence of parity.
- 169-197: separate optional interpreter/blink offline probes from export; retain HSC Phase 3 evidence pointer
  (`tools/api generator/scriptnode_enrichment/hsc/phase3/`), not a new local prerequisite.
- 198-314: reconcile D phases 1-3 against D0.1; retain layout, callback, persistent binding, sparse setter,
  modulation and range checks. E phases 4-5 open: deterministic generation, unsupported diagnostics, CLI and
  differential host/DLL checks. 315-329 independent library parity gaps, not blanket export gates.

### S9 - P/SNOB_PROJECT_NODE_INTEGRATION_PLAN.md (~9k)

- 1-20: strongest format checkpoint: v9 only, ABI/language/library 1, units and scoped enums restored before
  parsing, `parameterEnums` validation output. Reports 960 playground/41 CLI. v8 exchange is not v9 proof.
  Initial maintainer loading smoke and focused mixed-slot CLI pass do not close live factory acceptance.
- 21-238: archive v7 sequence, extract backend discovery, immutable `SnobCollection`, exclusive instance
  ownership, `project.<stem>`, DLL-first collision/index policy and export rejection. Keep regeneration and
  phases 7-8 gaps under production B: five slot kinds/type-local indices vs factory, live binding, persistence,
  switching and target checks still due.
- 239-319: retain v8 rationale and measurements as history; check inherited numeric `RUNTIME_` specialization,
  interface invariance, source preparation and Zstd dictionary 2112658273 before documenting v9.
- 320-379: Q3: native MIR retained, portable MIR transport and old catalogue/naming reported retired. Preserve
  outstanding platform/configuration checks, interpreter and builders needed by N. Do not revive retirement
  from M:107 or older heap, FFT and analysis evidence.
- 380-end: import open production A (see I), B (actual specs, safe replacement and rollback), C (distribution,
  trust and compatibility decisions), D (opt-in frontend delivery and host matrix). Keep distinct from M's
  letters. Local 'next' A vs M's D0 is a priority question, not an XML dependency.

### I - P/MIR_INSTANCE_POINTER_PLAN.md (~4k)

Proposed only. Keep phases 0-6 together under S9 production A. 1-56: hidden instance argument, immutable
compiled code vs independent aligned storage and teardown; no public ABI/v9 changes or audio-thread cache.
57-169: baseline, call sites, globals, lifetime and host-callable exclusions. 170-end: require concurrent
isolation, reversed teardown, throughput and memory comparisons before live-program reuse; exact compilation
identity and per-artifact validation even on hits. Not the sequential CLI reset contract in E7.

## Graph, interaction and metadata

### B - P/GRAPH_DSL_PLAN.md (~11k)

- 1-117: extract authored/normalized AST, writer and reverse simplification boundaries, M0 token offsets,
  recovery and M1 expansion/origin mapping. Archive pilot sequence; expansion alone does not generate DSP.
- 118-317: retain grammar, placement, identity, cascade and B3 cable ownership, feedback, fan-out, public
  ranges and external slots. Separate target coverage from demonstrated pilot; later B6 refines matching.
- 318-385: preserve B4 templates, nested interfaces and parameter records. 28-container inventory is a
  snapshot; 15 recipe round trips demonstrate structure only.
- 386-466: extract B6.1-6 constants, contextual operators, right-to-left matching, raw conversion, v3 units,
  suggestion-only Autofixer and semantic navigation. Q1: interpreted/export scaling and external Zed pin/live
  checks remain distinct from implemented tooling.
- 467-end: retain deferred C4.5 clone boundaries (`tools/snex_compiler/graph_tests/clone.snex` is scratch).
  'Next X2' superseded by H. Offline X canonical XML convergence with optional provenance is not live X0-X2.

### H - P/INTERACTIVE_GRAPH_PLAN.md (~4k)

- 1-71: extract H0/H1 `#parameters`, mandatory v9 rebuild, graph identity, export promotion and import rules.
  Reports 960 playground/40 CLI/47 LSP/3 stripped/34 round trips, not publication or generated execution.
- 72-137: keep experimental H2/H4 interpreted loading, source precedence, F5 boundary and X0-X2 transient
  maps, three-way merge, invocation moves and insertion-site table. Preserve suspension, silence, ownership
  and persistence gaps for review; source stays authoritative.
- 138-181: split H3-H3.2 network-local immutable artifacts and placement debugging from general interpreter
  D2-D4 scheduling, snapshots and receiver lookup. Q4: header live verification vs remaining local checks;
  distinguish host, standalone worker and protocol scopes. Per-instance debugging does not prove D0.
- 182-end: H5.3 shared exclusive GraphCompletion reviewed. Keep parity, navigation, hover and H4 hardening
  open; structured help goes with J-B. Reassess UX after execution proof.

### C - P/SCRIPTNODE_METADATA_PLAN.md (~9k)

- 1-56: prefer agreed A/C sequence over old phases. C1 reverb (Width prose held for DSP review), C2 xfader,
  C3 envelope endpoints and C4 reversible oversampling reported complete. Preserve C4.5 prerequisites and
  J before bulk C5; do not duplicate B's roadmap.
- 57-253: extract owned qualified records, independent structure/help guards, deterministic v3 validation,
  ordered signatures, binding layers and XML projection. Q1: old `network` spelling at 191 vs B's `define`.
- 254-349: retain extraction, index mapping, callback/no-op detection and completion checks despite obsolete
  phases 2-3; pilot evidence does not establish full callback coverage.
- 350-end: carry reviewed one-time website migration, consumer matrix and zero unexplained differences to C5.
  Counts are snapshots. Existing C++ exporter is a parity reference, not a required rewrite.

## Documentation and editor protocols

### J - P/JAVADOC_PLAN.md (~7k)

Agreed design, parked, not implemented. Keep decisions 1-13 (18-262) with exit tests (263-end). After R:

- J-A: JSON-first parser, original `UriError` spans and ValidatedJSON/tree projection, including malformed
  input and unchanged targets on failure. No consumer change.
- J-C: deterministic Hizywizard/Zstd prose, identity binding and fluent overrides. Snapshot OpenAPI, pilot
  overloads, heap and C1-C3, preserve Width hold, guards and docs-off parity. Resource vs catalogue versions
  differ. Remaining reviewed SNEX text is not C5 bulk website import.
- J-B: live diagnostics and shared H5/LSP help without DSP recompilation. Decision 7: explicit parameter text
  wins, else first direct matched target, stop at transformations. Keep live maintainer review and stripped
  build gates; no HiseScript changes. Missing handoff noted below.

### A - P/api-catalogue-plan.md (~7k)

- 1-63: current builtin closeout, J-C handover and one registration source for completion and OpenAPI.
  Windows Debug reports 28 protocol/export, 53 diagnostics, 3 stripped checks and validator pass. Preview
  33 entries/249 operations/56 fields, five constants and five aliases; viewer check only original two classes.
- 64-295: retain PolyData and template registration rationale, batches 1-6 and parity cases as evidence.
  Separate optional 3.4-3.8 data, parameter/container, wrapper, FFT/analysis and node coverage plus editor review.
- 296-end: Q5: unchecked collection and phase 6 CLI tasks overlap working preview. Separate strict validation,
  broader schema/viewer review and publishing from implemented export. Phase 8 redirects to L5, not a blocker.

### LSP - P/editor-protocols-handoff.md (~8k)

- 1-124: extract process boundaries, headless guards, shared deterministic diagnostics and source map.
  External HISEScript `lsp_specs/LSP_PROXY.md`, `lsp_specs/LSP_REST.md`, `zed.md` and extension checkouts
  are references only. No plugin stripping inferred from headless support.
- 125-315: preserve L1-L4 framing, lifecycle, versioned snapshots, UTF-16, strict vs recoverable passes and
  completion evidence. Zed diagnostics/completion confirmed; chained receiver inference and insertion/ranking
  parity limited. Merge native documentation batch history with A.
- 316-end: Q6: L5 implemented, Windows Debug 35 protocol/export passes and direct stdio checks, not live
  navigation acceptance. Retain repair, insertion, hover, navigation and missing-server highlighting checks.
  Explicit maintainer G1 acceptance before DAP D1-D3 (adapter, execution/inspection, Zed). Not H's D2-D4.

## Additional originals in L

### E7 - L/CPP_EXPORTER_PLAN.md (~6k)

1-36 reports all seven phases complete, Windows Debug maintainer smoke and 18 sweep renders plus deliberate
mismatch. Separate CLI text/stand-in tests from native execution. 37-294: extract URI identity, embedded
resources, sequential instance reset, dispatch, build rollback and comparison contract (fresh state, default
1e-6 absolute tolerance, nonfinite failure). Link compiler usage. Archive 295-end sequence with tests.
Q7: `testHardcodedCallableReset` separate; v9 reload lacks authoring context/pragma policy. Not N's exporter.

### W - L/WORKBENCH_REFACTOR.md (~12k)

- 1-197: preserve scheduler-independent `SnexSession`, shared document vs instance URI, paused execution
  lifetime, MIR-root borrowing, worker tests and rejected full-compiler autocomplete rationale.
- 198-464: retain interpreter safety limits, recoverable parser cases, transforms, channel capacity and callback
  selection. Shared roots and scanner reported implemented; don't replay their original instructions.
- 465-end: Q4: 'no live SnexSource', shared pool and live cutover pending vs later H and callable evidence.
  Check actual consumers before import. Keep isolation, wake/recompile, channel, external data and target gates;
  preserve old workbench, CI fixtures, separate test APIs and direct `core.expr`. JS pause precedent is not
  live SNEX acceptance.

### FFI - L/SNEX_CALLABLE_SIGNATURE_INVENTORY.md (~3k)

1-108: retain example, strong/conditional candidates and ABI exclusions as audit inventory, not availability.
109-124: extract pooled ownership, synchronous pinning and invalidated borrowed views. 125-end: preserve
consumer-by-consumer realtime, arity, payload, recompilation and frontend gaps (notably MidiPlayer and
Broadcaster). Q8: reconcile scalar limits vs buffer bridge and design-only interop guideline before publishing.

### AN - L/external-data-analyzer-handoff.md (~11k)

1-50: A1-A9 and G1-G4 checked, Windows Release 955 plus 12 storage cases; maintainer G4 DLL probe at counter
13 vs earlier 12. Archive sequence. 51-492: extract host cache, heap writers, borrowed readers, XYZ routing,
transaction failure, FFT lifecycle and realtime rebinding. 493-end: distinguish persistent stream validation
from deferred provider integration; retain tests 1-11 and source map. Historical portable coverage only (Q3).

### Scratch - L/scratchpad.snex (~2k)

1-19 example graph with comment help overlaps J/H; not a verified fixture. Preserve intact with notes below.

## Focused sweep and referenced documents (repository paths)

- `tools/snex_compiler/README.md` (~10k): keep operational authority. 1-126 Debug deployment, expansion,
  fixture and structural checks. Q4: 55-56 import/execution limits vs H1/H3 may describe different contexts.
  127-248 timing, E7 comparisons and native verification; 249-397 self-contained parameters, source v9,
  specialization and scenario isolation. 398-440 Q5 preview lacks strict mode, old prose outside stripping,
  Windows stripped check, v2 mention vs C v3. 441-479 Q6 snapshot limits and external grammar commit/pin/
  reinstall handover; 480-end examples. Carry gaps, not duplicate command documentation.
- `tools/snex_playground/README.md` (~5k): retain 1-169 workflow, parity, MIR inspection and profiling rules.
  170-193 Q4 standalone worker reports no conditional/blink, stepping or pointer moves; native interruption
  limited. Q9: `nested_inline.h` interpreter null vs JIT 4 with inlining may be historical. 194-end SNOB
  handover to compiler, interpreter map, hot-path review and missing-statement escalation; not new milestones.
- `guidelines/style/snex-api-documentation.md` (~4k): retain specialized fluent authoring, templates and
  overloads (7-79), examples, warnings and review (80-end). Syntax checks are not execution. Future-hover
  wording predates L5; J-C would change prose location, not current instructions yet.
- `guidelines/development/HiseScriptSnex.md` (~2k): working design, not API authority. 1-53 callable factory,
  independent sessions and undecided FFI syntax vs W/FFI (Q8); 54-63 layout assertions reportedly pass for
  plain subset only. 64-end obsolete network-JIT cleanup must spare N builders and FFT/DLL uses (Q3).
- `guidelines/development/snex-heap.md` (~4k): retain ownership, resize/view invalidation, binding safety,
  H4-H6 aggregate constraints for AN. 86-end H7 portable placement and Windows Release evidence is historical,
  not minimal-runner proof (Q3).
- `guidelines/development/snex-fft-timestretch.md` (~8k): 1-62 basic implementation complete, 932 macOS
  Release cases reported. Keep 63-115 processor contract; retain 116-end vector/native/SNEX chronology and
  harness as evidence, not scheduled work. Minimal runtime and cross-platform exchange unverified (Q3).
- `tools/snex_compiler/examples/Readme.md` (~2k): keep FFT oracles (5-57), profiling, timeline and parameter
  IDs (58-end). `tools/snex_compiler/examples/Readme_old.md` (~1k): retain paired comparison rationale (5-21)
  before considering archive; prefer current CLI over old wrapper/JS instructions.
- `tools/snex_playground/all/Readme.md` (~2k): keep legacy fixture schema, audio/events and generation as
  reference, not current workflow. `tools/snex_playground/all/IndexDoc.md` (~4k): retain indexing tutorial
  through 209, protect sketches below. `hi_snex/Readme.md` (<0.1k): index only; `LANGUAGE_REFERENCE.md`
  and `API_REFERENCE.md` not found alongside it. Do not infer a requirement to author replacements.

## Protected locations - skip, do not assign

Keep these originals intact or preserve accessible intact copies before retirement, even if other sections
are extracted. These are recovery pointers, not work requests.

- `P/SNOB plugin.md` (~0.6k), entire pitch and brainstorm at 29-end. No implementation evidence;
  `hise.dev/snob.md` is illustrative.
- Scratch 20-60 UX, selectors and tracing; 61-end `BEGIN_SIDECAR 1` through XML and closing marker.
- N 330-end optimizations; S9 outside current milestones (438-end), I final paragraph longer retention.
- C phase 1a future FFT/setter notes and 389-391 DLL extension; B 467-end scratch/provenance alternatives.
- AN 493-502 provider sketches; interop guideline 21-25 cross-language stepping and 33-53 syntax alternatives.
- LSP 336-339 optional extensions; playground `all/IndexDoc.md` 210-end iteration sketches; FFT guideline
  339-end prospective profiling matrix. Keep separate from reported results.

## Incoming reference ledger

Snapshot before this inventory. Source:line -> target keys above. Indexed filename/path searches including
visible untracked inputs, not ignored trees, history, external checkouts, dynamic resolution or general mentions.
Recheck destinations and fragments before and after moves. Existing broken paths are findings, not edits.

### Outside callers

- `tools/snex_compiler/README.md:118` -> B at stale L root; `:438` -> A as missing compiler sibling.
- `tools/pi_hise_dev_extension/README.md:12` -> E7 valid; `:112` bare `SNOB plugin.md` command example.
- `guidelines/projects/pi-hise-dev-extension/HISTORY.md:450,473,531,552` -> L, C and old root plugin fixture
  (531 truncated). Historical examples, not current paths or acceptance.
- No other indexed incoming filename hits identified for W, FFI, AN or Scratch. Do not infer safe deletion.

### Within originals

- M:8,106,108,113 -> N; 54,64,87 -> B; 59,93 -> C; 79 -> H; 83 -> J; 107 -> S9.
- B:3 -> M; 4,426 -> C; 5 -> N; 469,487 -> H. H:10 -> N; 11,193 -> J.
- C:3,194 -> H; 4 -> M; 9 -> J; 40,41,197 -> B. N:3 -> M; 4 -> S9.
- S9:5,388 -> I; 375 -> N. I:5 -> S9. A:12 -> LSP; 23 -> J. LSP:274 -> A.
- J:3 -> N; 4,9 -> M; 10 -> C; 11 -> A; 12 -> H. J:12,322 -> `INTERACTIVE_GRAPH_HANDOFF.md`
  not found; do not assume H replaces it.
- Nesting broke `../../` links: M:62 and B:17,336 -> compiler README graph handoff; M:73 ->
  `tools/snex_compiler/graph_tests/check_templates.py`; B:19,335,366 -> graph_tests, templates and
  ParameterRecords.snex; A:17 -> authoring guide. E7:9 and N:293 cite compiler README; W:29 cites interop;
  AN:7,116 cites playground README and heap guideline.

## Migration staging and its references (not product sources)

- `S/SNEX_MIGRATION.md` (~2k) working brief, not roadmap. 11-13 scope and inventory; 27-31 architecture,
  stale L-root J path, I and M examples; 43 drafts. Keep for process rationale through closeout.
- `guidelines/projects/snex-migration/HISTORY.md:5` -> brief; `FUTURE.md:17-23,48-50,75` in that directory
  -> P, L, inventory, architecture, old J location, I, M and drafts. Managed scope, not additional legacy work.
- `S/INVENTORY.md` is this live ledger. `S/ARCHITECTURE.md` and `S/drafts/` are prospective, not evidence of
  decisions. Reconcile staging separately at closeout after trials, coverage review and explicit disposition.
