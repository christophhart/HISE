# R5-R7 - Execution, runtime targets and guard retirement

Agreed review decisions, not implementation or sign-off. See [R1](r1-ux.md), [R2](r2-graph-pipeline.md),
[R3](r3-interactive-graph.md) and [R4](r4-editor-debugger.md). R covers cleanup and regression checks,
not delivery of every design target below.

## R5 - Generation and deployment

- Retain direct MIR in `SnexSession` for existing tests, CLI workflows and non-DSP consumers. Keep the
  independent comparison with the interpreter and reloaded SNOB in the [M5 proof](../../snex-network-to-snob/reference/m5-review.md).
  That proof covers generated XML, not direct graph source deployment.
- Optimized production DSP uses SNOB through `OpaqueNode`. Reuse the same construction code for private
  frozen roots, live optimized custom placements and Hardcoded consumers. Only private frozen roots need
  direct construction. Keep `ProjectNodeFactory` with its per-network local overlay for live imports;
  local IDs shadow disk SNOBs only there and conflict with DLL IDs. Public provider selection follows R1.
- For a frozen graph, preserve the last compiled local definitions and replace the graph block with SNEX
  generated from the live tree, referencing local types directly. Only external project nodes need factory
  references by ID. This is not yet wired up. Use catalogue metadata when available instead of the temporary
  `ValueTreeBuilder` whitelist (metadata C4.1 and network-to-SNOB M4.1); retain unsupported-feature diagnostics.
- F5 applies to the authoring processor only and fails fast. **Update project SNOB** explicitly rebuilds
  an exposed node, validates before replacing the disk artifact and notifies dependents on success. A failed
  update reports the error and leaves existing consumers working, like a failed DLL rebuild. Export rebuilds
  required project artifacts from authoritative source and fails rather than packaging stale output.

## R6 - Runtime targets

Retain the [M8 contract and evidence](../../snex-runtime-targets/HISTORY.md#m8-verification-record).
Handwritten and generated consumers were exercised through interpreter, MIR and reloaded SNOB. Live HISE
covered cable delivery, instance isolation, disconnect/reload and modulation. Preserve explicit forwarding,
host-owned per-instance bindings, disconnect-before-replace and scoped preparation errors. Never serialize
live bindings. Hardcoded reselection is not general processor replacement (integration B.replacement).
The first pitch probe, extra-slot readback discrepancy and first control interval limit the evidence;
standalone timelines do not establish polyphonic or host-chain equivalence. No architecture change.

## R7 - Guard inventory and owner checks

Pre-cleanup: 120 conditional groups in 36 files, including the definition guard and seven explicit else
branches. Unless noted, keep the enabled behavior and remove the omission, not the surrounding graph,
backend, GUI, headless, interpreter, SNOB or preprocessor conditions. Locations below are pre-cleanup.

### Graph DSL and tests - snex-graph-dsl (32 groups, plus the shared definition)

- Medium: `hi_dsp_library/dsl/` - keep source spans in GraphAST, Parser and Evaluator, invocation and cable
  propagation in Normalizer, presentation filtering in NetworkHelpers and transient NetworkWriter bindings.
  Keep Compiler source map data headless; only include SourceMap document methods and `dsl.cpp` implementation
  with GUI tools. Check mapped edits, conflicts, undo, macros, serial reorder and unchanged XML. Rebuild all
  consumers together because the public output layout must agree.
- High: `dsl_Compiler.cpp:177-209` and header - retire `networkOnly`, debug reverse round trip and synthetic
  failure together with SourceAnalysis and live callers. Return the tree and map, never treat DSL as executable
  code. Preserve explicit conversion and compare IDs, public parameters and structure, not just recompilability.
- Medium: `hi_snex/unit_test/snex_GraphFoundationTests.cpp:18,582,743` - keep editor, switching and write-back
  suites under real availability guards. Drop seven `networkOnly` assignments with that API, not raw-string
  preprocessing fixtures. Verify normal SNEX, graph diagnostics and conversion in both directions.

### Graph lifecycle - snex-interactive-graph (23 groups)

- High: `ScriptProcessor.cpp:1232` and `DspNetwork.cpp:2173` both clear all networks. Replace both blanket
  operations with R3 selective invalidation. Check ownership before cached reuse. The legacy recall symptom
  is known; causality is not proven. Test XML-only, neither, both, SNEX-only failure and unrelated siblings
  on F5 and reload. Keep real holder teardown, graph deactivation and failed-onInit cleanup.
- High: `DspNetwork.cpp:39-270,486,980,1044,1062,1876,1886,2029-2320` and header - retain deferred editing,
  routed imports, local factory checks, preparation and stale-work protection. Replace log-only sync failure,
  graph-wide debug selection and destructive mode switching per R3/R4. Check pending edits before F5, failed
  switches, target detach, parameter rebinding, external data and retained callable refresh.
- High: `ScriptProcessor.cpp:923-1014,1090,1370,2925`, header and `NodeBase.cpp:1081` plus header - keep
  separate session registries, cleanup, suspended switching and queued parameter delivery. Verify stale jobs
  after retirement, two independent placements and no DSP callback on the message thread during debugging.

### Editor, shared services and generation (64 groups)

- High, interactive graph: `ScriptNodeFloatingTiles.cpp:211` - neither SNEX-only nor XML-only enumeration is
  correct. Merge by stem with XML precedence; keep listener lifecycle in the header. Check ordinary recall.
  `ScriptingPanelTypes.cpp:135,188` - keep `.h` and `.snex` and owning processor F5, not `.h` alone or direct
  session compilation for Script FX. Propagate actual failures. Keep snapshot navigation in PopupEditors and
  ScriptingPanelTypes; verify placement lookup across rebuilds without relying on dropdown position.
- High, interactive graph: `DspNetworkComponents`, `NodeComponent`, `PropertyEditor` and corresponding headers -
  keep paused overlays, source navigation and explicit conversion. Replace root interpreter controls and
  global subscriptions with R4 placement actions. `snex_SnexSessionEditor` and `snex_Session.h` - keep snapshot
  protection, classification, virtual URIs, saved diff and diagnostics. Keep ordinary breakpoint support outside
  backend, remove unused-saved fallback. Replace save/recompile on toggle and adjacent breakpoint clearing.
  Verify editor state, source identity and breakpoint isolation across freeze/F5.
- Medium, interactive graph and external editor: `hi_snex.cpp`, `snex_DebugTools` and `snex_jit_PreProcessor`
  headers/implementations - retain tokeniser, ranges, folding, ligatures and completion; C++ fallback when graph
  support is unavailable. Share analysis per R4. Check LSP, stale diagnostics, headless and graph-disabled builds.
- Medium, network-to-SNOB: `snex_jit_SnexCppConverter.cpp:108` and header - retain shared static member instead
  of file-local duplicate under graph/SNOB support. Verify local imports and D/E render/reload comparisons.

### Final gate - snex

High: remove `hi_dsp_library.h:165-167` last. No tracked build overrides found in the initial inventory.
Recheck settings, obsolete matrix and remaining references. Compare against enabled baselines in small batches;
require maintainer backend, frontend, DLL and disabled-feature checks. Record residual risks before acceptance.
