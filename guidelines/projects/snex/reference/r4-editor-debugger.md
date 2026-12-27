# R4 - Debugger, graph UI and language services

Agreed design for review R, not implementation or acceptance evidence. Builds on the
[R1 execution model](r1-ux.md) and [R3 session lifecycle](r3-interactive-graph.md).

## One Debug button, different scopes

| Editor | Debug on | Debug off |
|---|---|---|
| Authored source with `#graph` | Live `DspNetwork` | Frozen whole-network SNOB |
| Custom node instance | Interpreter for this placement | Optimized SNOB for this placement |
| Handwritten SNEX without `#graph` | Interpreter | Optimized SNOB |

Graph Debug and toolbar Freeze reflect the same processor state with opposite polarity. Keep the
right-hand toolbar available for XML networks without a source editor. Graph Debug is not F5: it
must not apply pending source edits or switch every placement to the interpreter. New placements
start optimized. Pure SNEX has no graph freeze control.

[SnexSessionEditor](../../../../hi_snex/snex_components/snex_SnexSessionEditor.cpp) already disables
breakpoints in graph source and makes instance snapshots read-only. Keep both. Replace the prototype's
graph-wide interpreter toggle and compile action with the shared freeze/unfreeze action.

## Navigation and breakpoints

- Double-click still folds a node. Its Debug button opens the instance editor and toggles interpretation
  for that placement. The button state indicates whether that instance is interpreted.
- List all live custom placements in the dropdown. Selecting one opens its compiled snapshot without
  changing execution. **Go to Source** opens the corresponding editable declaration.
- Breakpoints on custom nodes belong to individual interpreted instances, never the declarative graph
  or every placement of a shared declaration. Pure SNEX retains ordinary interpreter breakpoints.
- On successful freeze, close instance editors and return to the authored graph source when available.
  Preserve debug selections and breakpoints as session data, not by retaining obsolete DSP instances.
- Across F5 and freeze/unfreeze, restore selections for matching placements. Restore breakpoints only
  when the source location also resolves. Never transfer them to a different placement by line number
  alone. Do not persist instance debugging state across project reloads.

## Shared language services

HISE calls the same headless services as the external LSP directly, without running a language server
inside HISE. Share syntax and semantic diagnostics, completion, hover help, definition lookup and graph
queries. HISE owns live DSP inspection, graph navigation, source synchronization and parameter interaction.

Consolidate the overlapping [interactive graph](../../snex-interactive-graph/FUTURE.md) H5.0 and H5.2
requirements: **typing triggers analysis; F5 applies source edits to execution**. Debounce background
analysis and show diagnostics in the editor without interrupting DSP or rebuilding the network. F5
remains authoritative. Project discovery for CLI and LSP belongs to the separate
[project context proposal](../../../proposals/snex-compiler-hise-project-context.md), not the compiler core.

The [external editor](../../snex-external-editor/FUTURE.md) DAP targets standalone `snex_compiler`
execution with test signals and simulated events. HISE handles live processor instances and real script
callables. Attaching an external debugger to running HISE is outside the initial scope.

## Verification handoff

- `snex-interactive-graph`: place the same node twice. Navigate without switching backends, debug one
  placement and verify breakpoint isolation. Check source navigation, F5, deleted placements and a
  freeze cycle. Confirm the graph toolbar and editor agree after cancellation or failure.
- `snex-interactive-graph` and `snex-external-editor`: compare language results on the same incomplete
  and valid source. Check that stale analysis cannot replace newer diagnostics or affect running DSP.
  Verify standalone DAP independently of live HISE debugging.
