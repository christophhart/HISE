# snex-interactive-graph - Live graph editing and debugging

North Star: Let developers tune and debug graphs visually while keeping the DSL source authoritative.

With the introduction of the scriptnode DSL language we have a new text-based source of truth for DSP networks.
The existing visual-programming based UX can still be useful for finetuning algorithms and this project aims
to improve the editing and debugging experience when using these two authoring styles together.

Own H0-H5, live H:X0-X2 and general interpreter H:D2-D4. The authored document owns topology and abstractions.
Use NetworkWriter and an interpreted DspNetwork to hear edits without generating whole-network SNEX. Prefer
an unmapped visual change over a wrong source edit. Never replace the file with a canonical XML reconstruction.

## Where to resume

Reconcile the live report with the outstanding host scenarios below. H0/H1 are implemented; H2/H4 are
experimental for builtin graphs. The original reports live verification of X0-X2, H3-H3.2 and D2-D4 and
live review of H5.3. Preserve that evidence without marking every individual scenario accepted. The old
"next X2" instruction is superseded. Record fixture, host, routing, debug mode, steps and observed result.

- Reassess UX after `snex-network-to-snob` D0. Neither live graph playback nor individual interpreters prove
  standalone network execution. Do not block D0 or generated E on editor work. Production hardening follows
  the `snex` R review. Surface safety or correctness issues immediately, including unguarded paths.
- Before `snex-graph-dsl` C4.5, agree which interactive results justify clone authoring and hand over those
  specific checks and gaps. Do not require all H5 polish. Offline B:X and serialized provenance belong there.

## H0 - Self-contained interfaces

Root-level `#parameters` uses the filename stem or an explicit node name, before or after a SNEX_NODE. For example:

```cpp
#parameters <SimpleGain>
const range Level { -100 .. -6 .. 0 $db };
export { Gain[Level, DefaultValue:0]; };
#endparameters
```

- Allow local value/range constants and `using` aliases, one exported list. Reuse DSL range, ID and unit
  semantics. No current Value, wiring, imports, graph expressions or unscaled inputs.
  Reject invalid defaults; warn `Missing default value for parameter Gain`
  and snap the normalized midpoint when omitted. Index by declaration order. Reject duplicate IDs or names.
- Reserve NumParameters. Register unscoped Parameters via `NamespaceHandler`, not source injection. Only C++
  emits a nested Parameters struct with `static constexpr int` indices including NumParameters. Require
  `setParameter0` etc. unwrapped, `template <int P> void setParameter(double)` wrapped. Missing setters fail;
  a setter without parameters warns. Parameterless nodes need no block.
- SNOB v9 requires ordered units and enums. Recompile older artifacts from source. Keep converter ordinals
  and inversion bit in the POD byte. Append new converters. Persist semantic units independently of display;
  never guess from names or ranges.
  Check seconds, samples, raw gain/pitch multipliers, cents, BPM, MIDI and normalized MIDI (same note names,
  different domains), norm, text entry and menus. Inspect main `parameterIds`, `parameterUnits` and all-scope
  `parameterEnums`. Restore enum names before parsing. No sibling parameter XML in CLI/SNOB tooling;
  legacy `core.snex_node` is separate. Keep creation, validation, automation, standalone reload, export,
  examples and tests self-contained.
- H0 Debug: 959 playground, 39 CLI, 46 LSP, 3 stripped-build tests and 32 graph round trips. CLI checked
  source-free SNOB automation and wrapped/unwrapped C++ headers. Generated runner not built; HISE editor
  and live DSP checks remain separate.

## H1 - Graph identity and declaration resolution

- `#graph <Name>` overrides the originating stem. Exactly one export. `export Voice;` or `export @instance;`
  promotes an interface; `export { Graph: ...; };` creates an outer one. Canonical output uses structured form.
- `import Name;` resolves a same-source wrapped SNEX_NODE within that graph, even if declared later. Resolve
  unused imports too and warn `unused import Name` at declaration. Track distinct instantiated types.
  No `project.` syntax, graph-to-graph execution or cross-file imports.
- Preprocess active blocks with offset maps. `Diagnostics::Report::resolveBlocks` associates declarations,
  interfaces and imports. Reuse that tree in CodeTransformers. Register enums during global/class parsing.
  Share `NamespaceHandler` registration with explicit SNEX enums. Only complete literal static returns and
  literal slot counts are known here. Do not evaluate arbitrary bodies. `Preprocessor` does not inspect
  SNEX_NODE, validate setters, compile graphs or generate enums. Skip extra discovery for ordinary SNEX
  without blocks or transformers.
- H1 Debug: 960 playground, 40 CLI, 47 LSP, 3 stripped checks and 34 XML round trips. Local Tree-sitter
  grammar, generated parser and Zed captures do not prove live acceptance. Publication and pin updates
  require separate authorization; route to `snex-external-editor`.

## H2/H4 - Interpreted loading and the F5 boundary

Host integration requires `USE_BACKEND`, `HISE_INCLUDE_GRAPH_PREPROCESSOR` and `HISE_DSL_EXPERIMENTAL`.
Under `hi_scripting/scripting/`, trace `scriptnode/api/DspNetwork.cpp:1909-2018,2124-2164` for host loading
and `ScriptProcessor.cpp:924-943,979-982` for graph sessions in the shared pool. This is separate from
legacy `scriptnode/snex_nodes/SnexSource.h:688-724` attaching WorkbenchData. Do not infer a full cutover.
`Engine.createDspNetwork(id)` prefers `DspNetworks/Networks/id.snex` over XML. Require a matching ID. On
failure, no XML fallback or last-known-good playback. `Compiler::Input::networkOnly` returns `Output::network`
after NetworkWriter, skipping canonical reconstruction and code generation. Instantiate directly from the tree.

- Distinguish CLI expansion (`hi_snex/snex_cli/snex_CommandLineRunner.cpp:696-756`) from local import
  validation (`hi_dsp_library/dsl/dsl_Compiler.cpp:125-166`) and host playback. `analyse()` stops before
  serialization. Keep live networks and controllers out of the DSL compiler. Do authoring off the audio thread.
- Register the external source even when broken. Reuse one `SnexSessionEditor` session. Link properties and
  wrapper arguments consistently with analysis. Use `Diagnostics::prepare` for preprocessing, warnings and
  imports. Forward errors to the session; leave UriError sourceType unset until logging.
- F5 saves even invalid text and recompiles only the owning Script FX. Unload the previous network during
  processor compilation, never in the key handler. Reconnect the panel. Keep per-type compilation opaque.
  Check `Locked:true` hides children and anonymous `{ += 0.2 }` folds as `+0.2` unless explicitly overridden.
- H4 exit needs maintainer evidence for suspension, queued callbacks, teardown and ownership across repeated
  F5, silence on failure, repair, persistence and unaffected non-DSL paths. Review `HISE_DSL_EXPERIMENTAL`
  with R, not as a permanent lifecycle policy. Do not infer success from a builtin graph opening once.

## X0-X2 - Patch authored locations, not the serialized network

Trace `hi_dsp_library/dsl/dsl_NetworkWriter.cpp` for transient literal bindings and `dsl_SourceMap.cpp`
for regeneration. No extra XML provenance. Unmapped edits stay visual; arbitrary topology edits and full
XML conversion are out of scope.

**X0.** Retain transient document ranges and expansion frames from compilation. Observe message-thread edits
only after initialization. After 300 ms idle, regenerate against the compiled snapshot. Three-way merge the
previous generated text, new generated text and current document with LineDiff. Apply minimal TextDiff edits
in one undo transaction, without saving or compiling. On line conflicts report via DBG and change neither
text nor baseline. F5 discards pending edits and resets the baseline. Skip macros, automation and indexed choices.

**X1.** Edit effective literals. Extend or add brackets on unique invocations; removing the last added field
restores original spelling. Bind direct audio/cable formulas to unquoted Code inside braces, not substituted
or commented expressions. Move serial terms only for a permutation of original sibling ValueTree identities.
Keep synthetic offline prefixes fixed, compose inside out and retain separators. No definition moves,
cross-parent moves, node insertions, deletions or ambiguous spans. Highlight added, modified and removed
lines since save; errors take priority.

**X2.** Retain sites along the expansion, not just the outer invocation. Classify them before merging
or applying defaults. Existing literals follow unambiguous effective definitions, including property classes;
missing fields prefer the most specific unshared site configuring that group, then a unique invocation.
Separate DSP from presentation. Generated names, defaults and IDs do not configure a group. Never modify
other instances. Use a safe local override or skip. Group edits per site. Moves always follow invocations.
For `using Drive = core.gain[Gain:6];`, verify these insertions and undo:

| Fragment | Insert Smoothing |
| --- | --- |
| `Drive -> math.mul` | Beside Gain in the declaration |
| `Drive[@input] -> math.mul` | Same; ID alone does not count |
| `Drive[Folded:true] -> math.mul` | Same; a new colour goes beside Folded |
| `Drive[Gain:12] -> math.mul` | Beside the local Gain |
| `Drive -> Drive` | Only on the edited invocation |

## H3-H3.2 - Network-local imports and placement debugging

- H3: read the processor's routed channel count before building. For Script FX count connected source
  channels, not matrix capacity. F5 after routing changes. Mask graph blocks without moving declarations.
  Compile the whole remaining source once per instantiated wrapped type with its instance ID, parameter
  interface and helper classes.
  Give `ProjectNodeFactory` immutable in-memory SNOB definitions, never shared instance state. Shadow disk
  entries only locally. Reject DLL ID conflicts and retain local entries across DLL reload. No registration
  in the project, disk cache or export. 88 macOS Debug playground integration cases passed including mono
  compilation and SNOB reload. Confirm the backend factory test and audible output separately.
- H3.1: parent debug toggle survives F5. Off uses H3, on starts one interpreted wrapped `SnexSession` per
  placement. Register with JavascriptProcessor at `initialise()` when ID is known. Read-only children keep
  graph bodies inside offset-preserving `#if 0`; no child saves. Use SessionType for editor behavior.
  Match replacement by graph path, type and node ID, not display text. Each child owns its backend toggle.
  Remove old sessions, follow replacements or return to parent when disabled. Child breakpoints do not persist.
- Check both Trimmer placements in Imports: independent breakpoints, modulation and repeated interpreter/MIR
  switches. `GraphDebugNode` synchronously rebinds opaque parameters and dynamic targets within the existing
  `killVoicesAndCall`. Playground callback refresh is not an itemized live UI result.
- H3.2: reuse parent toggle F5. The compiled network owns debug mode, not the panel. Listen per placement;
  highlight only paused nodes and clear on resume. Keep parameter ValueTree
  edits, undo and source sync on the message thread. Queue only DSP via `HiPriorityCallbackExecution`.
  Preserve global UI breakpoint safeguards. Project node workspace buttons open the imported struct in
  the origin or its virtual child. Disk SNOBs require a matching watched SNEX session; the artifact has
  no editable source path.

## H:D2-D4 and H5 - Shared debugger and embedded editor

- `hi_snex/snex_interpreter/snex_Engine.cpp:314-393,491-529,569-661`: publish resolved breakpoint snapshots.
  Function entry and resume try to swap maps without waiting; publisher retires storage. No audio-thread
  resolution. Bind all concrete functions at an executable position. Instruction moves require a matching
  active function and frame. Inspect paused statements or actual debug calls
  through live receiver layout, never copying instance bytes to class scope or shadowing lexical bindings.
- `tools/snex_playground/Source/PlaygroundTaskRunner.cpp:123-153,198-258` forwards worker actions;
  `hi_snex/snex_components/snex_SnexSessionEditor.cpp:316-333` wires steps and
  `hi_tools/mcl_editor/code_editor/Gutter.cpp:1254-1269` routes pointer moves. Verify shortcuts, drag,
  conditional/blink and Pause next test separately. Preserve native interruption limits and host restrictions
  (`hi_scripting/scripting/ScriptProcessor.cpp:2828-2859`). Not DAP, legacy node migration or converter probes.
- H5.0/H5.2 reuse live diagnostics; F5 remains the DSP boundary. H5.1 checks contextual GraphToken,
  metadata and class colours, SNEX-only operator ligatures and nested folding of complete graph and
  parameter blocks. Skip hidden rows even at EOF.
- H5.3: `hi_snex/snex_components/snex_GraphCompletion.cpp` owns cursor parsing and candidates for both
  LSP and embedded editor. Retain the current diagnostic report, linked facts and original offsets for incomplete
  input. LanguageManager sets edit bounds. Exclusive results replace all other tokens including cached and
  document tokens; preserve graph choice order. Reuse receiver offsets only for edits within the word.
  Check `define` references (place declared instances as `@name`), aliases, scoped formals, property classes,
  constants, const-kind help, scheme colours and plain declaration comments.
- Keep ordinary parity, hover, navigation and references open. H5.3/H5.4 structured binding belongs to
  `snex-javadoc` J-B after J-A/J-C. Bind public parameter descriptions to user graph members. Explicit
  `@param` wins, else recurse through the first direct `<=>` target only, never transforms or ordinary cables.
  Reuse report and UriError for non-blocking warnings. No HiseScript changes or new analysis lifecycle.

## Future document relationships

- `maintains` [guidelines/snex/graph-pipeline.md](../../../../guidelines/snex/graph-pipeline.md): live sections.
- `references` [guidelines/snex/graph-dsl.md](../../../../guidelines/snex/graph-dsl.md) for authored syntax.
- `references` [guidelines/snex/runtime.md](../../../../guidelines/snex/runtime.md) for session lifetime.
- `references` [guidelines/snex/snob-format.md](../../../../guidelines/snex/snob-format.md) for local imports.

Sources: [H](../../migration_payload/INTERACTIVE_GRAPH_PLAN.md), [B](../../migration_payload/GRAPH_DSL_PLAN.md),
[architecture](../ARCHITECTURE.md), [inventory](../INVENTORY.md), [Q4](../CLAIM_RESEARCH.md).
