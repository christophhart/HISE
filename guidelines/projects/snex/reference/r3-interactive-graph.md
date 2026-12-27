# R3 - Interactive graph loading, session ownership and source synchronization

Agreed design for review R, not implementation or acceptance evidence. Refines the
[R1 execution model](r1-ux.md) and [R2 graph ownership rules](r2-graph-pipeline.md).

## Recompilation and recall

SNEX F5 recompiles the owning Script FX through the existing HiseScript compilation path. Reuse its
voice suspension and compilation scheduling, refresh script bindings and rerun `onInit`, including any
network post-processing. Do not introduce a separate SNEX rebuild scheduler.

[JavascriptProcessor::compileInternal](../../../../hi_scripting/scripting/ScriptProcessor.cpp) currently
calls `clearAllNetworks()` unconditionally under `HISE_DSL_EXPERIMENTAL`. This is a suspected cause of
the H4 legacy recall defect, not a confirmed diagnosis. Replace blanket teardown on compilation with
per-network invalidation. Use the same source precedence on reload and F5:

| Matching files | Initial load | Recompilation |
|---|---|---|
| XML, with or without SNEX | Load XML | Keep the network. XML owns the graph. |
| SNEX only | Load authored source | Destroy and rebuild from current source in the selected mode. |
| Neither | Legacy behavior | Legacy behavior |

When both files exist, show: "XML overrides the graph definition. Discard XML to resume DSL editing."
Do not block compilation. Unsaved detached edits with no XML override are lost on rebuild. A selected
SNEX compile failure stops processing; it must not trigger a fallback to a different source.

## Runtime callable lifetime

The owning `JavascriptProcessor`, not the network, notifies retained SNOB instances that depend on
script callables. This includes third-party nodes inside XML-only graphs. Use `!metadata.callbacks.empty()`
to select instances for refresh, not to skip initial setup. Keep standalone host compatibility checks.

[BackendHostFactory](../../../../hi_scripting/scripting/scriptnode/node_library/BackendHostFactory.cpp)
currently rejects these dependencies for standalone project nodes. It does not yet provide this fan-out.
[finaliseRuntimeCallables()](../../../../hi_snex/snex_snob/SnobCallableObject.cpp) reloads the SNOB and
rebuilds its function map. Accept that cost for affected instances initially. Refresh the callable list
against the new engine and verify that no old callable or cached DSP function pointer remains usable.
Do not require a separate lightweight rebinding API.

## Sessions and teardown

Retain the two reference-counted registries in
[JavascriptProcessor](../../../../hi_scripting/scripting/ScriptProcessor.h):

- `snexSessions`: reuse the authored source session across graph rebuilds. Preserve editor continuity.
- `graphDebugSessions`: placement sessions use independent source snapshots and weak node references.
  Unregister them on removal and detach obsolete sessions even if an editor still holds a strong reference.
  Use graph path, node ID and instance ID to reconnect editors to matching replacements.

Preserve per-placement debug selections across F5 for surviving instances, not across project reloads.
Unlike the current graph-wide interpreter switch, live placements default to optimized execution.
Navigation alone must not enable debugging. R4 covers the editor and debugger controls.

## Visual edits, undo and detachment

Keep [GraphSourceSynchroniser](../../../../hi_scripting/scripting/scriptnode/api/DspNetwork.cpp) on the
message thread with its 300 ms debounce. Flush pending visual edits before F5 consumes the source.
Invalidate delayed callbacks on replacement so an old graph cannot patch the new document.

- Keep [SourceMap::apply](../../../../hi_dsp_library/dsl/dsl_SourceMap.cpp) merging the latest visual
  delta with non-conflicting manual edits. Group each applied patch as one editor undo transaction.
- Keep undo histories independent. Graph undo synchronizes the resulting visual change. Editor undo
  changes only text until F5.
- Unsupported authoring edits or failed synchronization detach the live tree. Preserve the document on
  conflict, report detachment visibly and suspend further automatic patches while detached.
- **Discard** removes the saved XML override if present and rebuilds from the current authored document,
  not the last compiled snapshot. Successful source patches and pending manual edits remain intact.
- **Freeze** with unsaved detached edits requires confirmation: **Save & Freeze** or **Cancel**.
  Save XML successfully before freezing. Cancellation or save failure leaves the live graph running.
  If freezing then fails, retain the live graph and the explicitly saved XML. Unfreezing respects XML ownership.

## Verification handoff

- `snex-interactive-graph`: verify legacy Script FX recall, both-file precedence, failed SNEX reload,
  `onInit` post-processing, editor reconnection, deleted placements and queued callbacks during teardown.
  Exercise F5 inside the debounce window, both undo histories, conflicts, discard and detached freeze.
- `snex-snob-project-integration`: exercise retained XML nodes with and without script callables across
  repeated engine replacement and failures. Check callback validity and DSP preparation after reload.
  Coordinate runtime target disconnect and replacement checks with `snex-runtime-targets#M8`.
