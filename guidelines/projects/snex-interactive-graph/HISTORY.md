# History - snex-interactive-graph

### Source-reported history

Source: `hi_snex/development_plans/migration/drafts/snex-interactive-graph.md`. The controlling resume note supersedes the old next-X2 instruction. The original reports are summarized as implementation and live evidence, not blanket completion or acceptance. Sources: [H](../../../hi_snex/development_plans/migration_payload/INTERACTIVE_GRAPH_PLAN.md), [B](../../../hi_snex/development_plans/migration_payload/GRAPH_DSL_PLAN.md), [architecture](../../../hi_snex/development_plans/migration/ARCHITECTURE.md), [inventory](../../../hi_snex/development_plans/migration/INVENTORY.md), [Q4](../../../hi_snex/development_plans/migration/CLAIM_RESEARCH.md).

## H0 - Self-contained interfaces

H0 is reported implemented. Debug coverage: 959 playground, 39 CLI, 46 LSP, 3 stripped-build tests and 32 graph round trips. CLI checked source-free SNOB automation and wrapped/unwrapped C++ headers.

- accepted: Maintainer confirmed live #parameters units, formatting, value entry and automation in HISE.

- Verify the HISE editor and live DSP behavior separately from the reported Debug coverage. The generated runner was not built.
- Check semantic units, text entry and menus for seconds, samples, raw gain/pitch multipliers, cents, BPM, MIDI and normalized MIDI, and norm. MIDI and normalized MIDI must have the same note names but different domains.
- Inspect main `parameterIds`, `parameterUnits` and all-scope `parameterEnums`. Check creation, validation, automation, standalone reload, export, examples and tests without sibling parameter XML.

### Acceptance

- Accept root-level `#parameters` using the filename stem or an explicit node name, before or after a SNEX_NODE. Exercise `#parameters <SimpleGain>` with `const range Level { -100 .. -6 .. 0 $db };` and `export { Gain[Level, DefaultValue:0]; };` followed by `#endparameters`.
- Accept local value/range constants, `using` aliases and one exported list. Reject current Value, wiring, imports, graph expressions, unscaled inputs, invalid defaults and duplicate IDs or names.
- For an omitted default, warn `Missing default value for parameter Gain` and snap the normalized midpoint. Index parameters by declaration order.
- Missing setters fail; a setter without parameters warns. Parameterless nodes need no block.

## H1 - Graph identity and declaration resolution

H1 is reported implemented. Debug coverage: 960 playground, 40 CLI, 47 LSP, 3 stripped checks and 34 XML round trips.

- accepted: Maintainer signed off graph identity and declaration resolution on the recorded automated coverage.

- Reconcile live acceptance with the existing parser, editor and Debug evidence. Local Tree-sitter grammar, generated parser and Zed captures do not establish live acceptance.

### Acceptance

- `#graph <Name>` overrides the originating stem. Require exactly one export. `export Voice;` or `export @instance;` promotes an interface; `export { Graph: ...; };` creates an outer one. Canonical output uses structured form.
- Resolve `import Name;` to a same-source wrapped SNEX_NODE within the graph, including later declarations. Resolve unused imports and warn `unused import Name` at the declaration. Track distinct instantiated types.
- Exclude `project.` syntax, graph-to-graph execution and cross-file imports. Skip extra discovery for ordinary SNEX without blocks or transformers.

## H2 - Interpreted graph loading

H2/H4 are reported experimental for builtin graphs, not a full host cutover. CLI expansion at `hi_snex/snex_cli/snex_CommandLineRunner.cpp:696-756` and local import validation at `hi_dsp_library/dsl/dsl_Compiler.cpp:125-166` are distinct from host playback.

- accepted: Maintainer confirmed builtin graph loading, audible playback and recovery from compilation errors without stale playback.

- Reconcile builtin graph loading with host playback scenarios under `USE_BACKEND` and `HISE_INCLUDE_GRAPH_PREPROCESSOR`.
- Trace `hi_scripting/scripting/scriptnode/api/DspNetwork.cpp:1909-2018,2124-2164` and `hi_scripting/scripting/ScriptProcessor.cpp:924-943,979-982` for host loading and shared-pool graph sessions. Distinguish legacy `hi_scripting/scripting/scriptnode/snex_nodes/SnexSource.h:688-724` attaching WorkbenchData.
- Check external source registration, session reuse, property and wrapper argument linking, warnings, imports and broken-source diagnostics.

### Acceptance

- XML takes precedence. Without XML, `DspNetworks/Networks/id.snex` requires a matching graph ID. A failed graph compile must not fall back to stale playback. Dropdown selection needs no script call.
- Register the external source even when broken. Reuse one `SnexSessionEditor` session. Link properties and wrapper arguments consistently with analysis. Use `Diagnostics::prepare` and forward errors to the session, leaving UriError sourceType unset until logging.
- Check `Locked:true` hides children and anonymous `{ += 0.2 }` folds as `+0.2` unless explicitly overridden.

## H4 - F5 recompilation and host lifecycle boundary

- accepted: The maintainer signed off F5 recompilation and host lifecycle after confirming that the Debug teardown leaks are gone and the `.snex` popup lists files for the correct processor. Non-DSL Script FX recall remains deferred to `snex#R`.

## X0 - Synchronize transient literal edits with the authored document

The original report records live verification of X0-X2 without itemized scenario acceptance.

- accepted: Maintainer signed off transient literal synchronization based on prior X0-X2 live verification.

- Reconcile reported live verification with the individual synchronization, conflict and reset scenarios. Trace transient literal bindings in `hi_dsp_library/dsl/dsl_NetworkWriter.cpp` and regeneration in `dsl_SourceMap.cpp`.

### Acceptance

- Retain transient document ranges and expansion frames from compilation. Observe message-thread edits only after initialization. Regenerate against the compiled snapshot after 300 ms idle.
- Three-way merge previous generated text, new generated text and current document with LineDiff. Apply minimal TextDiff edits in one undo transaction without saving or compiling.
- On line conflicts report via DBG and change neither text nor baseline. F5 discards pending edits and resets the baseline. Skip macros, automation and indexed choices.

## X1 - Patch effective literals, formulas and safe serial permutations

X1 is covered by the original X0-X2 live verification report, not individual scenario sign-off.

- accepted: Maintainer signed off literal, formula and serial edits based on prior X0-X2 live verification.

- Reconcile the live report with individual edit, restoration, permutation and highlighting checks.

### Acceptance

- Extend or add brackets on unique invocations. Removing the last added field restores original spelling. Bind direct audio/cable formulas to unquoted Code inside braces, not substituted or commented expressions.
- Move serial terms only for a permutation of original sibling ValueTree identities. Keep synthetic offline prefixes fixed, compose inside out and retain separators.
- Exclude definition moves, cross-parent moves, node insertions, deletions and ambiguous spans.
- Highlight added, modified and removed lines since save, with errors taking priority.

## X2 - Resolve effective edit sites along graph expansions

X2 is covered by the original X0-X2 live verification report, without evidence that every insertion and undo case was accepted.

- accepted: Maintainer signed off effective edit site resolution based on prior X0-X2 live verification.

- Reconcile the live report with site selection, isolation and undo for the supplied Drive cases. The former instruction to do X2 next is superseded.

### Acceptance

- Retain and classify sites along the expansion before merging or applying defaults. Existing literals follow unambiguous effective definitions, including property classes. Missing fields prefer the most specific unshared site configuring that group, then a unique invocation.
- Separate DSP from presentation. Generated names, defaults and IDs do not configure a group. Never modify other instances. Use a safe local override or skip. Group edits per site. Moves always follow invocations.
- For `using Drive = core.gain[Gain:6];`, verify Smoothing insertion and undo: `Drive -> math.mul` inserts beside Gain in the declaration; `Drive[@input] -> math.mul` does the same because ID alone does not count; `Drive[Folded:true] -> math.mul` does the same, but a new colour goes beside Folded; `Drive[Gain:12] -> math.mul` inserts beside the local Gain; `Drive -> Drive` changes only the edited invocation.

## H3 - Network-local wrapped imports and routed compilation

The original report records live verification of H3-H3.2. 88 macOS Debug playground integration cases passed, including mono compilation and SNOB reload.

- accepted: Maintainer confirmed imported SNEX playback, expected channel routing and compilation error recovery.

- Confirm the backend factory test and audible output separately from playground integration coverage.
- Reconcile live routing, local shadowing, conflict and reload scenarios. Use F5 after routing changes.

### Acceptance

- Read the processor's routed channel count before building. For Script FX count connected source channels, not matrix capacity.
- Mask graph blocks without moving declarations. Compile the whole remaining source once per instantiated wrapped type with its instance ID, parameter interface and helper classes.
- `ProjectNodeFactory` receives immutable in-memory SNOB definitions, never shared instance state. Shadow disk entries only locally. Reject DLL ID conflicts and retain local entries across DLL reload. Do not register in the project, disk cache or export.

## H3.1 - Independent interpreted debug sessions per placement

H3.1 is covered by the H3-H3.2 live report. Playground callback refresh does not establish an itemized live UI result.

- accepted: Maintainer signed off independent debug sessions per placement based on prior H3-H3.2 live verification.

- Check both Trimmer placements in Imports for independent breakpoints, modulation and repeated interpreter/MIR switches.
- Reconcile live session registration, replacement, cleanup and backend toggling with the reported verification.

### Acceptance

- The parent debug toggle survives F5. Off uses H3; on starts one interpreted wrapped `SnexSession` per placement. Register with JavascriptProcessor at `initialise()` when the ID is known.
- Read-only children retain graph bodies inside offset-preserving `#if 0`; children cannot save. Use SessionType for editor behavior. Each child owns its backend toggle.
- Match replacements by graph path, type and node ID, not display text. Remove old sessions, follow replacements or return to the parent when disabled. Child breakpoints do not persist.
- `GraphDebugNode` synchronously rebinds opaque parameters and dynamic targets within the existing `killVoicesAndCall`.

## H3.2 - Placement-aware network debugging and workspace navigation

H3.2 is covered by the original H3-H3.2 live verification report, not individual scenario acceptance.

- accepted: Maintainer signed off placement-aware debugging and navigation based on prior H3-H3.2 live verification.

- Reconcile reported live verification with per-placement pause highlighting, resume, thread boundaries, workspace navigation and debug-mode ownership.

### Acceptance

- Reuse the parent toggle F5. The compiled network owns debug mode, not the panel. Listen per placement; highlight only paused nodes and clear on resume.
- Keep parameter ValueTree edits, undo and source sync on the message thread. Queue only DSP via `HiPriorityCallbackExecution`. Preserve global UI breakpoint safeguards.
- Project node workspace buttons open the imported struct in the origin or its virtual child. Disk SNOBs require a matching watched SNEX session; the artifact has no editable source path.

## D2 - General interpreter breakpoint handling

The original report records live verification of general interpreter H:D2-D4 without itemized scenario acceptance.

- accepted: Maintainer signed off breakpoint handling based on prior D2-D4 live verification.

- Reconcile reported live verification with resolved breakpoint publication, non-waiting map swaps and binding at executable positions in `hi_snex/snex_interpreter/snex_Engine.cpp:314-393,491-529,569-661`.
- Verify conditional/blink behavior separately.

## D3 - General interpreter stepping and instruction movement

D3 is covered by the original general interpreter H:D2-D4 live report.

- accepted: Maintainer signed off stepping and instruction movement based on prior D2-D4 live verification.

- Verify shortcuts, drag and Pause next test separately. Trace worker actions in `tools/snex_playground/Source/PlaygroundTaskRunner.cpp:123-153,198-258`, step wiring in `hi_snex/snex_components/snex_SnexSessionEditor.cpp:316-333` and pointer moves in `hi_tools/mcl_editor/code_editor/Gutter.cpp:1254-1269`.
- Reconcile instruction movement with the active function and frame restrictions.

## D4 - General interpreter live receiver inspection

D4 is covered by the original general interpreter H:D2-D4 live report.

- accepted: Maintainer signed off live receiver inspection based on prior D2-D4 live verification. Keep the project active for emerging issues.

- Reconcile the live report with paused-statement and actual debug-call inspection through live receiver layout, including preservation of lexical bindings.

## H5.3 - Shared graph completion for LSP and embedded editing

The original report records live review of H5.3, not acceptance of each completion case.


- accepted: Maintainer confirmed contextual completion, incomplete expressions and candidate insertion in the embedded editor.

- Reconcile the reported live review with incomplete-input handling and individual completion cases in `hi_snex/snex_components/snex_GraphCompletion.cpp`.
- Check `define` references, aliases, scoped formals, property classes, constants, const-kind help, scheme colours and plain declaration comments.

### Acceptance

- Share cursor parsing and candidates between LSP and the embedded editor. Retain the current diagnostic report, linked facts and original offsets for incomplete input. LanguageManager sets edit bounds.
- Exclusive results replace all other tokens including cached and document tokens. Preserve graph choice order. Reuse receiver offsets only for edits within the word.
- Place declared instances as `@name`.

## H5.0 - Embedded editor live diagnostics

- accepted: Maintainer confirmed embedded live diagnostics are implemented and signed off. F5 remains the DSP compilation boundary.

- Reuse live diagnostics while retaining F5 as the DSP boundary. Reconcile the embedded editor behavior with the outstanding host scenarios.


## H5.1 - Graph highlighting, ligatures and folding

- accepted: Maintainer confirmed graph highlighting, ligatures and folding are implemented and signed off.

- Check contextual GraphToken, metadata and class colours, operator ligatures and nested folding in the embedded editor.

### Acceptance

- Operator ligatures are SNEX-only. Nest folding for complete graph and parameter blocks. Skip hidden rows even at EOF.


## H5.2 - Embedded editor diagnostic integration

- accepted: Maintainer confirmed embedded editor diagnostic integration is implemented and signed off.

- Reuse live diagnostics without moving DSP recompilation away from F5.
