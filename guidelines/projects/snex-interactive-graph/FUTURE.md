# Outstanding work - snex-interactive-graph

### Initialization review

- The source groups H:D2-D4 without explicitly assigning individual debugger behaviors to each ID. Confirm the provisional allocation of breakpoint handling, instruction movement and receiver inspection against [H](../../../hi_snex/development_plans/migration_payload/INTERACTIVE_GRAPH_PLAN.md).
- H5.0/H5.2 share a diagnostics requirement without distinct exit checks or implementation reports. Clarify their boundaries and whether their work should remain separate.
- Ordinary parity, hover, navigation and references remain open. The source does not assign them to individual local H5 milestones or establish a distinct local H5.4 deliverable apart from the external structured-binding scope.
- Experimental H2/H4 and the grouped live reports do not establish individual host scenario acceptance. H5.3 has live review evidence rather than explicit sign-off.

### Outstanding notes

- For live reconciliation record fixture, host, routing, debug mode, steps and observed result.
- Reassess UX after `snex-network-to-snob` D0. Production hardening follows the `snex` R review; review `HISE_DSL_EXPERIMENTAL` with R. See [architecture](../../../hi_snex/development_plans/migration/ARCHITECTURE.md) and [H](../../../hi_snex/development_plans/migration_payload/INTERACTIVE_GRAPH_PLAN.md).
- Before `snex-graph-dsl` C4.5, agree which interactive results justify clone authoring and hand over those specific checks and gaps without requiring all H5 polish. Offline B:X and serialized provenance belong to `snex-graph-dsl`. See [B](../../../hi_snex/development_plans/migration_payload/GRAPH_DSL_PLAN.md).
- Tree-sitter publication and pin updates require separate authorization and belong with `snex-external-editor`.
- H5.3/H5.4 structured binding belongs to `snex-javadoc` J-B after J-A/J-C. Bind public parameter descriptions to user graph members. Explicit `@param` wins; otherwise recurse through the first direct `<=>` target only, never transforms or ordinary cables. Reuse the report and UriError for non-blocking warnings. No HiseScript changes or new analysis lifecycle.
- Maintain the live sections of [guidelines/snex/graph-pipeline.md](../../snex/graph-pipeline.md). Reference [guidelines/snex/graph-dsl.md](../../snex/graph-dsl.md) for authored syntax, [guidelines/snex/runtime.md](../../snex/runtime.md) for session lifetime and [guidelines/snex/snob-format.md](../../snex/snob-format.md) for local imports.

## H0 - Self-contained interfaces

- Verify the HISE editor and live DSP behavior separately from the reported Debug coverage. The generated runner was not built.
- Check semantic units, text entry and menus for seconds, samples, raw gain/pitch multipliers, cents, BPM, MIDI and normalized MIDI, and norm. MIDI and normalized MIDI must have the same note names but different domains.
- Inspect main `parameterIds`, `parameterUnits` and all-scope `parameterEnums`. Check creation, validation, automation, standalone reload, export, examples and tests without sibling parameter XML.

### Acceptance

- Accept root-level `#parameters` using the filename stem or an explicit node name, before or after a SNEX_NODE. Exercise `#parameters <SimpleGain>` with `const range Level { -100 .. -6 .. 0 $db };` and `export { Gain[Level, DefaultValue:0]; };` followed by `#endparameters`.
- Accept local value/range constants, `using` aliases and one exported list. Reject current Value, wiring, imports, graph expressions, unscaled inputs, invalid defaults and duplicate IDs or names.
- For an omitted default, warn `Missing default value for parameter Gain` and snap the normalized midpoint. Index parameters by declaration order.
- Missing setters fail; a setter without parameters warns. Parameterless nodes need no block.

## H1 - Graph identity and declaration resolution

- Reconcile live acceptance with the existing parser, editor and Debug evidence. Local Tree-sitter grammar, generated parser and Zed captures do not establish live acceptance.

### Acceptance

- `#graph <Name>` overrides the originating stem. Require exactly one export. `export Voice;` or `export @instance;` promotes an interface; `export { Graph: ...; };` creates an outer one. Canonical output uses structured form.
- Resolve `import Name;` to a same-source wrapped SNEX_NODE within the graph, including later declarations. Resolve unused imports and warn `unused import Name` at the declaration. Track distinct instantiated types.
- Exclude `project.` syntax, graph-to-graph execution and cross-file imports. Skip extra discovery for ordinary SNEX without blocks or transformers.

## H2 - Interpreted graph loading

- Reconcile experimental builtin graph loading with host playback scenarios under `USE_BACKEND`, `HISE_INCLUDE_GRAPH_PREPROCESSOR` and `HISE_DSL_EXPERIMENTAL`.
- Trace `hi_scripting/scripting/scriptnode/api/DspNetwork.cpp:1909-2018,2124-2164` and `hi_scripting/scripting/ScriptProcessor.cpp:924-943,979-982` for host loading and shared-pool graph sessions. Distinguish legacy `hi_scripting/scripting/scriptnode/snex_nodes/SnexSource.h:688-724` attaching WorkbenchData.
- Check external source registration, session reuse, property and wrapper argument linking, warnings, imports and broken-source diagnostics.

### Acceptance

- `Engine.createDspNetwork(id)` prefers `DspNetworks/Networks/id.snex` over XML and requires a matching ID. Failure must not fall back to XML or last-known-good playback.
- Register the external source even when broken. Reuse one `SnexSessionEditor` session. Link properties and wrapper arguments consistently with analysis. Use `Diagnostics::prepare` and forward errors to the session, leaving UriError sourceType unset until logging.
- Check `Locked:true` hides children and anonymous `{ += 0.2 }` folds as `+0.2` unless explicitly overridden.

## H4 - F5 recompilation and host lifecycle boundary

- Obtain maintainer evidence for suspension, queued callbacks, teardown and ownership across repeated F5 cycles.
- Verify failure, repair, persistence, panel reconnection and unaffected non-DSL paths. A builtin graph opening once is insufficient.

### Acceptance

- F5 saves even invalid text and recompiles only the owning Script FX. Unload the previous network during processor compilation, never in the key handler. Reconnect the panel and keep per-type compilation opaque.
- Demonstrate silence on failure, successful repair and persistence across repeated F5, with safe suspension, callback handling, teardown and ownership.

## X0 - Synchronize transient literal edits with the authored document

- Reconcile reported live verification with the individual synchronization, conflict and reset scenarios. Trace transient literal bindings in `hi_dsp_library/dsl/dsl_NetworkWriter.cpp` and regeneration in `dsl_SourceMap.cpp`.

### Acceptance

- Retain transient document ranges and expansion frames from compilation. Observe message-thread edits only after initialization. Regenerate against the compiled snapshot after 300 ms idle.
- Three-way merge previous generated text, new generated text and current document with LineDiff. Apply minimal TextDiff edits in one undo transaction without saving or compiling.
- On line conflicts report via DBG and change neither text nor baseline. F5 discards pending edits and resets the baseline. Skip macros, automation and indexed choices.

## X1 - Patch effective literals, formulas and safe serial permutations

- Reconcile the live report with individual edit, restoration, permutation and highlighting checks.

### Acceptance

- Extend or add brackets on unique invocations. Removing the last added field restores original spelling. Bind direct audio/cable formulas to unquoted Code inside braces, not substituted or commented expressions.
- Move serial terms only for a permutation of original sibling ValueTree identities. Keep synthetic offline prefixes fixed, compose inside out and retain separators.
- Exclude definition moves, cross-parent moves, node insertions, deletions and ambiguous spans.
- Highlight added, modified and removed lines since save, with errors taking priority.

## X2 - Resolve effective edit sites along graph expansions

- Reconcile the live report with site selection, isolation and undo for the supplied Drive cases. The former instruction to do X2 next is superseded.

### Acceptance

- Retain and classify sites along the expansion before merging or applying defaults. Existing literals follow unambiguous effective definitions, including property classes. Missing fields prefer the most specific unshared site configuring that group, then a unique invocation.
- Separate DSP from presentation. Generated names, defaults and IDs do not configure a group. Never modify other instances. Use a safe local override or skip. Group edits per site. Moves always follow invocations.
- For `using Drive = core.gain[Gain:6];`, verify Smoothing insertion and undo: `Drive -> math.mul` inserts beside Gain in the declaration; `Drive[@input] -> math.mul` does the same because ID alone does not count; `Drive[Folded:true] -> math.mul` does the same, but a new colour goes beside Folded; `Drive[Gain:12] -> math.mul` inserts beside the local Gain; `Drive -> Drive` changes only the edited invocation.

## H3 - Network-local wrapped imports and routed compilation

- Confirm the backend factory test and audible output separately from playground integration coverage.
- Reconcile live routing, local shadowing, conflict and reload scenarios. Use F5 after routing changes.

### Acceptance

- Read the processor's routed channel count before building. For Script FX count connected source channels, not matrix capacity.
- Mask graph blocks without moving declarations. Compile the whole remaining source once per instantiated wrapped type with its instance ID, parameter interface and helper classes.
- `ProjectNodeFactory` receives immutable in-memory SNOB definitions, never shared instance state. Shadow disk entries only locally. Reject DLL ID conflicts and retain local entries across DLL reload. Do not register in the project, disk cache or export.

## H3.1 - Independent interpreted debug sessions per placement

- Check both Trimmer placements in Imports for independent breakpoints, modulation and repeated interpreter/MIR switches.
- Reconcile live session registration, replacement, cleanup and backend toggling with the reported verification.

### Acceptance

- The parent debug toggle survives F5. Off uses H3; on starts one interpreted wrapped `SnexSession` per placement. Register with JavascriptProcessor at `initialise()` when the ID is known.
- Read-only children retain graph bodies inside offset-preserving `#if 0`; children cannot save. Use SessionType for editor behavior. Each child owns its backend toggle.
- Match replacements by graph path, type and node ID, not display text. Remove old sessions, follow replacements or return to the parent when disabled. Child breakpoints do not persist.
- `GraphDebugNode` synchronously rebinds opaque parameters and dynamic targets within the existing `killVoicesAndCall`.

## H3.2 - Placement-aware network debugging and workspace navigation

- Reconcile reported live verification with per-placement pause highlighting, resume, thread boundaries, workspace navigation and debug-mode ownership.

### Acceptance

- Reuse the parent toggle F5. The compiled network owns debug mode, not the panel. Listen per placement; highlight only paused nodes and clear on resume.
- Keep parameter ValueTree edits, undo and source sync on the message thread. Queue only DSP via `HiPriorityCallbackExecution`. Preserve global UI breakpoint safeguards.
- Project node workspace buttons open the imported struct in the origin or its virtual child. Disk SNOBs require a matching watched SNEX session; the artifact has no editable source path.

## D2 - General interpreter breakpoint handling

- Reconcile reported live verification with resolved breakpoint publication, non-waiting map swaps and binding at executable positions in `hi_snex/snex_interpreter/snex_Engine.cpp:314-393,491-529,569-661`.
- Verify conditional/blink behavior separately.

## D3 - General interpreter stepping and instruction movement

- Verify shortcuts, drag and Pause next test separately. Trace worker actions in `tools/snex_playground/Source/PlaygroundTaskRunner.cpp:123-153,198-258`, step wiring in `hi_snex/snex_components/snex_SnexSessionEditor.cpp:316-333` and pointer moves in `hi_tools/mcl_editor/code_editor/Gutter.cpp:1254-1269`.
- Reconcile instruction movement with the active function and frame restrictions.

## D4 - General interpreter live receiver inspection

- Reconcile the live report with paused-statement and actual debug-call inspection through live receiver layout, including preservation of lexical bindings.

## H5.0 - Embedded editor live diagnostics

- Reuse live diagnostics while retaining F5 as the DSP boundary. Reconcile the embedded editor behavior with the outstanding host scenarios.

## H5.1 - Graph highlighting, ligatures and folding

- Check contextual GraphToken, metadata and class colours, operator ligatures and nested folding in the embedded editor.

### Acceptance

- Operator ligatures are SNEX-only. Nest folding for complete graph and parameter blocks. Skip hidden rows even at EOF.

## H5.2 - Embedded editor diagnostic integration

- Reuse live diagnostics without moving DSP recompilation away from F5.

## H5.3 - Shared graph completion for LSP and embedded editing

- Reconcile the reported live review with incomplete-input handling and individual completion cases in `hi_snex/snex_components/snex_GraphCompletion.cpp`.
- Check `define` references, aliases, scoped formals, property classes, constants, const-kind help, scheme colours and plain declaration comments.

### Acceptance

- Share cursor parsing and candidates between LSP and the embedded editor. Retain the current diagnostic report, linked facts and original offsets for incomplete input. LanguageManager sets edit bounds.
- Exclusive results replace all other tokens including cached and document tokens. Preserve graph choice order. Reuse receiver offsets only for edits within the word.
- Place declared instances as `@name`.
