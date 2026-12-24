# H - Interactive graph development

Move this experiment ahead of C4.5. Hear the language in Script FX before designing more syntax.
Use NetworkWriter and the interpreted DspNetwork, not generated SNEX. Keep D/E independent.
The DSL owns topology and abstractions. Use the visual editor to tune by ear. Prefer small source
patches over reconstructing the file from XML. Partial coverage is acceptable; wrong edits are not.

Status: H0/H1 implemented. H2 and the H4 editor loop work experimentally for builtin graphs.
X0-X2, H3 through H3.2 and D2-D4 were live-verified. H5.3 graph completion received live review.
Next: [D0 and the D/E feature sprint](SCRIPTNODE_NETWORK_TO_SNOB_PLAN.md). Reassess the editor UX after
whole-network SNOB execution. [J](JAVADOC_PLAN.md) is parked until production hardening before C5.
C4.5 remains deferred.

## H0 - Self-contained SNEX interfaces (implemented)

Debug verification: 959 playground, 39 CLI, 46 LSP, 3 stripped-build tests and 32 graph round trips.
The CLI suite checks source-free SNOB automation and generated wrapped/unwrapped C++ headers.
The generated runner was not built. HISE editor and live DSP verification remain with the maintainer.

SNOB format 9 requires ordered unit and enum fields. Recompile all older artifacts from source.
The CLI exposes `parameterIds` and `parameterUnits` for the main node and `parameterEnums` for all scopes.
The POD converter byte retains the original ordinals and inversion bit.

1. Append native converters for seconds, samples, gain and pitch multipliers (raw), cents, BPM,
   MIDI and normalised MIDI (same HISE note names, different numeric domains) and norm. Preserve
   previous ordinals, support text entry and scriptnode menus. Persist semantic units independently
   of display converters in SNOB. Never infer units from parameter names or ranges.
2. Root-level `#parameters` (filename stem) or `#parameters <Node>` before or after a SNEX_NODE.
   Block-local const value/range and using aliases, one `export { ... };` parameter list. Reuse DSL
   range, ID and unit semantics. No Value, wiring, imports, graph expressions or unscaled inputs.
   Reject invalid defaults; warn `Missing default value for parameter Gain` and snap the normalised
   midpoint if absent. Declaration order is the index. Reserve NumParameters; reject duplicate
   names and IDs. Register unscoped Parameters via NamespaceHandler, not injected source; emit a nested struct with static constexpr int
   members in C++ (including NumParameters). Unwrapped callbacks keep setParameter0 etc.; wrapped
   nodes require template <int P> void setParameter(double). Missing required callbacks are errors;
   a callback without parameters warns. No block is required for parameterless nodes.
3. Remove sibling parameter XML from CLI and SNOB tooling, not legacy core.snex_node. Migrate
   creation, automation, validation, standalone artifacts, export, examples and tests. Verify Debug
   playground and compiler, stripped build, source-free reload and C++ output. No HISE build.

```cpp
#parameters <SimpleGain>
const range Level { -100 .. -6 .. 0 $db };
export
{
    Gain[Level, DefaultValue:0];
};
#endparameters
```

## H1 - Graph identity, export and import (implemented)

- `#graph <Name>` overrides the originating filename stem. Require exactly one `export` per block.
  Direct `export Voice;` and `export @instance;` promote the existing interface; `export { Graph: ...; };`
  creates an outer interface. Canonical reconstruction emits a structured export.
- `import Name;` binds a wrapped same-source SNEX_NODE within one graph. Resolve all imports and warn
  `unused import Name` at the declaration. Record the distinct instantiated types for H3. Keep the
  `project.` factory path out of DSL source. No graph-to-graph or cross-file imports yet.
- Source pipeline: preprocess active blocks with offset maps; parse SNEX declarations in Diagnostics;
  resolve parameter interfaces and graph imports; run CodeTransformers using the same declaration tree;
  register enum symbols during global/class parsing; compile. Ordinary SNEX without blocks or transformers
  does not need the extra discovery pass during compilation.
- `Preprocessor` does not inspect SNEX_NODE, validate setters, compile graphs or generate enums.
  `Diagnostics::Report::resolveBlocks` owns the association. Only complete literal static returns and
  literal slot counts are known at declaration time. Do not evaluate arbitrary function bodies here.
- `NamespaceHandler` shares enum registration with explicit SNEX enums. The SNOB enum map
  restores each scope's names before parsing on reload. Only the C++ emitter writes a Parameters struct.
- Debug verification: 960 playground, 40 CLI, 47 LSP, 3 stripped-build tests and 34 XML round trips.
  Updated the external Tree-sitter grammar, generated parser and Zed captures locally. Publishing the
  grammar and updating the pinned revision require separate authorization.

## H2 and H4 - Interpreted loading and editor loop (experimental)

- `Engine.createDspNetwork(id)` prefers `DspNetworks/Networks/id.snex` over XML. Require a matching
  graph ID. No XML fallback or last-known-good network on compilation failure.
- `Compiler::Input::networkOnly` returns `Output::network` after NetworkWriter, skipping the canonical
  round trip and executable generation. Instantiate the interpreted DspNetwork directly from this tree.
- Register the external source and reuse one editor session even for broken files. Open `.snex` in
  SnexSessionEditor. F5 saves even invalid text and recompiles only the owning Script FX. Unload the
  previous network during processor compilation, not in the key handler. Reconnect the network panel.
- Validate supported properties and wrapper arguments during linking so analysis sees the same errors.
  Leave UriError sourceType unset until logging. Forward compilation errors to the editor session.
- `Locked:true` hides a container's children. Anonymous arithmetic operators default to folded with
  compact titles such as `+0.2`. Explicit presentation settings win.
- H3 uses Diagnostics::prepare for preprocessing failures, block warnings and import discovery.
  Before production verify audio suspension, ownership, failure silence and non-DSL paths.
  The prototype is not a production lifecycle or persistence policy.

## X0 - Experimental live source edits

With HISE_DSL_EXPERIMENTAL, interpreted graph compilation retains original document ranges and
expansion frames for literal bindings. The network observes message-thread property edits after
initialization. After 300 ms idle, regenerate replacements against the compiled snapshot, then
three-way merge the previous and new generated texts with the current document (LineDiff). Apply
minimal TextDiff edits in one document undo transaction. This does not save to disk or compile.

Existing scalar edits follow their effective definitions. Skip ambiguous shared assignments, macros,
automated values and indexed parameter choices. Line conflicts leave the text and merge baseline
untouched and report via DBG. F5 establishes a new baseline and discards pending edits.

## X1 - Invocation edits and inline expressions (experimental)

- Insert missing scalar parameters and presentation properties on unique node invocations. Extend
  existing brackets or add a new list. Reverting the last added field restores the original spelling.
- Direct audio and cable formulas bind the unquoted Code property to the expression inside braces.
  Skip substituted expressions, comments and ambiguous shared definitions.
- Serial sibling moves require a permutation of the original ValueTree identities. Keep any synthetic
  offline prefix fixed. Move the authored terms, not definitions; compose edits inside out and retain
  the source separators. Ignore cross-parent moves, insertions, deletions and ambiguous chain spans.
- The editor highlights added, modified and removed lines against the last save. Errors take priority.
  Unmapped edits remain visual only. No extra XML provenance, automatic save or recompile on an edit.

## X2 - Choose the insertion site by configuration group (experimental)

Keep definition, insertion and move locations distinct. Retain the authored configuration sites along
expansion, not just the outer invocation. Classify authored fields before applying defaults or merging.

1. Update an existing unambiguous literal at its effective definition, including a property class.
   Never silently change other instances. A shared definition needs a safe local override or no edit.
2. For a missing property, prefer the most specific unshared site already configuring the same group.
   Treat DSP parameters/properties separately from presentation. An ID alone is not configuration.
   Generated names, folded defaults and runtime defaults do not count as authored configuration.
3. An explicit instance override establishes a local configuration for its group. Never add a missing
   property to a shared definition. Use a unique invocation if possible; skip ambiguous targets.
4. Without a configured group, preserve X1's unique invocation fallback. Keep moves at the invocation
   regardless of where the values live. Group insertions per site and preserve reversible undo.

Acceptance examples for `using Drive = core.gain[Gain:6];`:

| Graph fragment | Where to insert Smoothing |
|---|---|
| `Drive -> math.mul` | In the using declaration beside Gain |
| `Drive[@input] -> math.mul` | In the using declaration; ID is not configuration |
| `Drive[Folded:true] -> math.mul` | In the using declaration; new colour goes beside Folded |
| `Drive[Gain:12] -> math.mul` | Beside the local Gain override |
| `Drive -> Drive` | Only on the edited invocation, never in the shared declaration |

## H3 - Network-local imports (experimental)

- Use the owning processor's routed channel count before building the network. For Script FX this is
  the number of connected source channels, not the matrix capacity. Press F5 after routing changes.
- Mask graph blocks without moving SNEX declarations. Compile the whole remaining source once per
  instantiated wrapped type, using its instance ID, parameter interface and helper classes.
- Pass an immutable in-memory SNOB snapshot to the network's ProjectNodeFactory. Share definitions,
  not instance state. Local entries shadow disk SNOBs only in that network. Reject DLL ID conflicts.
  Preserve local entries on DLL reload. No project registration, disk cache or export support.
- macOS Debug: 88 playground integration cases passed, including mono compilation and SNOB reload.
  The backend factory test and live audio verification remain with the maintainer.

## H3.1 - Debuggable graph instances (HISE_DSL_EXPERIMENTAL)

- The original graph session keeps the debug toggle across F5. Off uses H3. On recompiles with a
  separate wrapped SnexSession for each placement, starting in interpreter mode. No shared DSP state.
- Register the virtual sessions with the JavascriptProcessor when initialise() supplies the node ID.
  Read-only documents retain graph bodies inside offset-preserving #if 0 blocks. No child F5 saves.
  SessionType controls editor behavior. F5 matches graph path, type and node ID, not display text.
- Each child has its own breakpoints and interpreter/MIR toggle. GraphDebugNode listens synchronously
  inside the existing killVoicesAndCall and rebinds the opaque parameter list and dynamic targets.
- Rebuilds remove old sessions. An open child editor follows the matching replacement, or returns to
  the parent when debugging is disabled. Breakpoints on recreated children are not persisted.
- Check the Imports fixture with both Trimmer instances, independent breakpoints, modulation and
  repeated backend switches. The playground exercises callback refresh; live UI tests require HISE.

## H3.2 - Debug-aware network graph (HISE_DSL_EXPERIMENTAL)

- Reuse the parent debug toggle's F5 path. Keep debug mode on the compiled network, not the panel.
- Listen to each instance separately. Highlight the paused node in the graph and clear it on resume.
- Message-thread parameter ValueTree edits keep undo and source sync on the UI thread. Queue only
  the DSP callback as HiPriorityCallbackExecution. Leave the global UI breakpoint safeguard intact.
- Project node workspace buttons open the imported struct in the origin or its virtual debug document.
  Standalone disk SNOBs need a matching watched SNEX session; the artifact has no editable source path.

## D2-D4 - Interpreter debugger (general, not graph-specific)

- Publish resolved breakpoint snapshots. Function entry and resume try to swap maps without waiting,
  leaving retired storage for the publisher. No breakpoint resolution on the audio thread.
- Attach one source position to all concrete functions with that executable position. Instruction
  moves still require a matching active function and frame.
- Inspect the paused statement or actual debug call. Resolve fields through the live receiver and
  concrete layout. Do not copy instance bytes into class scope or overwrite nearer lexical bindings.

## H5 - Embedded editor parity

- H5.0/H5.2: Reuse the editor's live diagnostic pass. F5 remains the DSP compilation boundary.
- H5.1: Contextual GraphToken highlighting, metadata and class colours, SNEX-only operator ligatures
  and nested folding for complete graph and parameter blocks. Skip hidden rows even at EOF.
- H5.3: GraphCompletion in hi_snex owns cursor parsing and candidate generation for both the LSP
  and embedded editor. LanguageManager supplies edit boundaries. An exclusive contextual provider
  replaces all other tokens including cached and document tokens. Keep graph choice order intact.
  The editor retains the diagnostic report. Reuse receiver offsets only when edits stay in the word.
- H5.3 now includes `define` references (place declared instances as `@name`), aliases, scoped formals,
  property classes, constants, const-kind help, scheme colours and plain declaration comments.
- H5.3/H5.4: [J-B](JAVADOC_PLAN.md) adds structured SNEX and graph help after J-A and J-C. Bind public
  parameter descriptions to user graph members. An explicit `@param` wins; otherwise inherit recursively
  from the first direct `<=>` target, never across transforms or ordinary cables. Reuse UriError and the
  existing report for non-blocking warnings. No HiseScript changes or new analysis lifecycle.
- Keep ordinary SNEX parity review, remaining hover work, navigation, references and polish on the H5 list.

## Interactive follow-up
- H4: Harden the experimental editor loop above; keep per-type SNOB compilation sessions opaque.
- Full XML conversion, arbitrary topology edits and serialized provenance are separate, lower-priority work.
