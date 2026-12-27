# R2 - DSL compilation, XML ownership and reverse conversion

Agreed design for review R, not implementation or acceptance evidence. This refines the
[R1 workspace and F5 rules](r1-ux.md). The [graph pipeline](../../../snex/graph-pipeline.md)
describes the existing prototype.

## Compiler boundary

`snex-graph-dsl` should retire `Compiler::Input::networkOnly` and the prototype round trip in
[processGraph](../../../../hi_dsp_library/dsl/dsl_Compiler.cpp). The default path currently writes a
network, reads it back, emits DSL and reports `SNEX generation not implemented` even on success.
Keep three distinct operations:

| Operation | Result |
|---|---|
| `analyse()` | Semantic model and diagnostics for editor tooling, without serialization. |
| `compile()` | Instantiated network `ValueTree` and transient source mappings. |
| `convert()` | Readable DSL for explicit inspection or migration. |

`ValueTreeBuilder` generates executable network SNEX directly from the tree. Neither compilation nor
live source editing depends on reverse conversion. Audit `snex_jit_SourceAnalysis.cpp`, live loading
and tests when removing the flag: callers expecting executable code must not mistake a tree for code.

## Graph ownership and detachment

Compile `#graph` into memory. Do not write a sibling XML file as a compilation side effect.
On reload, the presence of a matching network XML file determines graph ownership, not timestamps
or a `Detached` property. This replaces the prototype's SNEX-first lookup as the design target.

| Files | Graph authority |
|---|---|
| XML only | Visually authored network, including legacy projects. |
| SNEX only, with `#graph` | Authored DSL. A compile error is not grounds to switch sources. |
| XML alongside graph SNEX | XML wins. Show the detached conflict explicitly. |

Plain SNEX without a graph follows R1. A visual edit that cannot be written back safely detaches the
live tree immediately. That tree remains authoritative in memory. Only explicit **Save XML** persists
it across reloads. Unsaved edits do not replace the last saved state.

R3 refinement: use the same precedence on reload and recompilation. Detachment never blocks F5.
Keep XML-owned networks on recompilation. Explicit discard removes the saved override.
When both files exist, warn: "XML overrides the graph definition. Discard XML to resume DSL editing."
With SNEX alone, rebuild from source, discarding unsaved detached edits. With neither file, retain
legacy behavior. SNEX F5 recompiles the owning script processor, including `onInit`. The processor
notifies retained SNOB instances requiring runtime callables to refresh them, not the network.

Optional **Review Changes** experiment: emit Flat DSL from both the compiled authored graph and the
detached tree, then show a read-only diff. Do not overwrite authored text or promise automatic merging.
If either side cannot be converted, manual reconciliation and discard must still work.

## Normalization and reverse conversion

Preserve supported behavior and the public interface, not the original spelling of templates,
components, constants or expressions. Use a single conversion pipeline with two targets:

- **Flat:** deterministic structural baseline for inspection, diffs and round-trip tests. Correct edge
  cases here independently of readability improvements.
- **Authored:** optional refactoring of that baseline. Extract shared attributes and chains, and allow
  topology changes only when signal, timing and interface parity are preserved. First candidate: move
  eligible cable nodes into an offline container so they no longer clutter the signal definition.

Preserve existing node IDs, including those referenced externally. Omit an explicit ID only if anonymous
allocation in the final graph reproduces it exactly. Keep readability work with the existing
[graph refactoring proposal](../../../proposals/snex-graph-refactoring.md), not on R's critical path.

## XML audit and verification handoff

No reconstruction-only XML properties were found in the reviewed
[NetworkWriter](../../../../hi_dsp_library/dsl/dsl_NetworkWriter.cpp) and
[NetworkHelpers](../../../../hi_dsp_library/dsl/NetworkHelpers.cpp) paths. Literal bindings, edit sites,
chain mappings and expansion traces stay outside XML. Retain native properties, ranges, display metadata
and automation. The writer emits some explicit defaults that the standard
[DspNetwork](../../../../hi_scripting/scripting/scriptnode/api/DspNetwork.cpp) save path strips.
Reuse that cleanup for detached saves; no DSL-specific metadata removal is indicated.

- `snex-graph-dsl`: compare compiled and reloaded structures, effective IDs and public parameters.
  Retain round-trip tests as tests, not production compile steps. Verify DSP parity for topology changes.
- `snex-interactive-graph` / R3: verify legacy recall, saved versus unsaved detachment, F5 precedence
  with callable refresh, and reload after discard. Check custom node resolution on detached reload and recovery if
  recompilation after discard fails. Ensure normal compilation never creates a stale XML override.
