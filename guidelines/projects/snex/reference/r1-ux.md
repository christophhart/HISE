# R1 - SNEX authoring, debugging and deployment UX

Agreed design for review R, not a description of shipped behavior or sign-off on R.
The [M5 proof](../../snex-network-to-snob/reference/m5-review.md) covers supported standalone fixtures.
Final review still needs `snex-runtime-targets#M8`, including replacement and teardown.

## One workspace, two authoring workflows

Graph DSL is part of SNEX, not a separate editor mode. The left column always shows authored code,
never generated code. The right column depends on whether there is a live graph.

| Authored source | Left | Right when live | Right when frozen |
|---|---|---|---|
| Visual network XML | No SNEX editor | `DspNetworkGraph` | `FrozenController` |
| `.snex` with `#graph`, optionally with custom DSP | SNEX editor | `DspNetworkGraph` | `FrozenController` |
| `.snex` without `#graph` | SNEX editor | `FrozenController` in both modes | No graph toggle |

`FrozenController` is a working name. Show root parameters, external data slots and modulation connections
like a Hardcoded module, not a reconstruction of the graph. Review reuse of the Hardcoded player and UI.
Keep the owning Script FX and its scripting context. Automatic conversion to a Hardcoded module is out of
scope because of processor lifetime risks.

Both graph views need the same right-hand freeze/unfreeze control, including for XML-only networks.
For graph source, the editor's debug button controls the same live/frozen choice. For plain SNEX it
switches execution backend only. A broken selected graph must report errors, not fall back to XML.
Ordinary XML recall without a selected graph must keep working.

## Execution and debugging

| Context | Normal execution | Debug action |
|---|---|---|
| Whole graph | Frozen SNOB, locally compiled to MIR | Unfreeze to edit and inspect the live graph |
| Custom SNEX placement in a live graph | SNOB/MIR per instance | Open its editor and switch only that placement to the interpreter |
| Handwritten processor without a graph | SNOB/MIR | Interpret the authored code in `SnexSession` |

- Live graph editing does not force all custom nodes into the interpreter. Turning off debugging for one
  placement returns it to optimized execution. Initially list all custom placements in the dropdown and
  mark interpreted ones. Selecting an entry only navigates. Revisit clutter after use.
- Debug authored code, not generated template code. Unfreeze for graph debugging. Keep maintainer inspection
  and differential tests separate from the user-facing debugger.
- Use the SNOB execution path for optimized DSP in development and deployment. This replaces direct session
  JIT for these cases, not MIR itself. Audit non-DSP consumers, HiseScript interop, CLI and tests before
  removing any shared backend. Preserve ordinary SNEX and native DLL workflows.

## What changes take effect when?

| Action | Input and result |
|---|---|
| Freeze | Generate directly from the live `ValueTree`, including applied visual edits, and last successfully compiled custom code. |
| Unfreeze | Restore the editable graph without applying pending source edits. |
| Toggle a custom placement's debugger | Use its last compiled source, not pending edits. |
| Toggle plain SNEX debugging | Compile the latest editor source. No graph expansion. |
| F5 | Apply current source in the selected mode. A frozen graph stays frozen and regenerates its SNOB. |

Freeze/unfreeze neither saves pending text nor clears the editor diff. Preserve public parameter values,
automation, modulation connections and external data assignments in both directions. Internal DSP state
may reset. A failed mode change keeps the working graph or player and toggle state. A failed F5 stops
processing and reports errors, consistent with HiseScript. Do not silently run stale code after F5.

Persist graph mode per processor through `exportAsValueTree()` and `restoreFromValueTree()`, not in the
network file. Default to live for new networks and projects without a preference. Preserve per-instance
debug selections across F5 by surviving node ID, but not across project reloads.

## Artifacts and discovery

- `DspNetworks/Networks/` holds project-owned `.snex`, `.xml` and generated `.snob` files. XML is authored
  for visual networks or derived from `#graph`. Expanded SNEX passes directly to SNOB generation in memory.
  `.snexpanded` is an optional development dump for external inspection, never an editor or deployment input.
- Discover project SNOBs here instead of `DspNetworks/SnobFiles/`. This revises the discovery model in the
  [integration spec](../../snex-snob-project-integration/SPEC.md). Keep publishing separate from runtime
  caching. A SNOB contains prepared source, not a ready-to-run native instance.
- `ExposeSnobToProject` defaults to false. Private SNOBs serve the owner. Public ones are discoverable in
  Hardcoded selectors and as `project.*` nodes. This flag does not hide DLL entries or change DLL compilation.
  Source files alone never add a SNOB entry.
- For a public project SNOB, use the matching DLL implementation of the same network if `AllowCompilation`
  is true and the DLL node exists. Otherwise use the SNOB. Show one entry. Existing DLL-only discovery stays intact.
- `DspNetworks/ThirdParty/` accepts prebuilt `.snob` files alongside existing headers. Discover them automatically
  under `project.*`, not as Script FX roots. Reject project/third-party ID collisions explicitly; these are
  not alternate implementations of the same network.
- Third-party nodes may require script callables such as `Engine.getUptime()`. A placement inside Script FX
  resolves them against its owner. Hardcoded loading must fail clearly if required callables are missing.
  Vendors document host requirements. Runtime targets alone do not imply a scripting context.

## Publication and plugin export

**Export as SNOB...** belongs beside **Compile to DSL** in the network popup. Save a distributable artifact
without changing freeze state or project visibility. Source-free distribution means no original authoring
files are required, not source secrecy. [SNOB v9](../../../snex/snob-format.md) uses compression, not encryption.

**Network Export Mode** is a project setting. Overrides affect export only, never persisted processor state.

| Setting | Graph deployment |
|---|---|
| As Saved (default) | Honor each processor's saved mode. |
| Force Frozen | Generate SNOBs for all graphs. Fail on unsupported networks. |
| Force Live | Export all graphs for live graph execution. |

Plain SNEX without a graph is unaffected. No warning mode. Native C++/DLL export remains independent.
Always rebuild required project SNOBs from authoritative source for plugin export, even if a cached file exists.
Validate and package required third-party SNOBs as supplied. Fail on build or dependency errors, never silently
substitute stale artifacts or another mode.

## Reusable project nodes

The host owns discovery, visibility, validation and provider selection. Supply `ProjectLibraryBuilder` with
an opaque node factory, not folders or a SNOB-only collection. Register `project::*` types for handwritten
and generated SNEX. Use `OpaqueNode` with independent DSP state per placement for DLL and SNOB providers.
Keep HISE processor and filesystem knowledge out of the builder.

Reference dependencies rather than embedding child SNOBs. Declare required project node IDs in SNOB metadata.
Resolve transitively, diagnose missing IDs and cycles before compilation, and collect required dependencies
for plugin export. No per-node versioning or interface hashes. This is a target contract, not a claim that
v9 already records these dependencies. A processor with project dependencies needs the corresponding providers.

## Remaining review questions

- When should a public SNOB refresh during live editing? Automatic publication on every F5 was not settled.
- Verify factory metadata, callback binding, instance lifetime and dependency format compatibility with
  `snex-snob-project-integration`. Keep distribution trust and compatibility with that project's C milestone.
- Verify the live graph and frozen player against the same interface and DSP baselines before retiring paths.
