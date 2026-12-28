# Outstanding work - snex-javadoc

### Outstanding notes

- External resume gate: await completion of `snex` review R and recheck editor assumptions; D/E compilation alone is insufficient. See [roadmap](../../../hi_snex/development_plans/migration/drafts/snex.md).
- J-B is required for `snex-scriptnode-metadata` C5 but does not replace C1 proof or C4.5. C5 remains the external bulk website migration, distinct from J-C.5. See [ownership](../../../hi_snex/development_plans/migration/ARCHITECTURE.md) and [inventory J](../../../hi_snex/development_plans/migration/INVENTORY.md).
- The original interactive handoff is missing. Reconcile H5 directly with the `snex-interactive-graph` editor owner; embedded editor behavior stays with H5. See [ownership](../../../hi_snex/development_plans/migration/ARCHITECTURE.md).
- Coordinate future maintenance of [guidelines/style/snex-api-documentation.md](../../style/snex-api-documentation.md) with `snex-api-catalogue` for authoring changes after migration.

## J-C.5 - Reviewed SNEX prose rollout and compatibility gate

After maintainer review of both J-C.3 and J-C.4, migrate remaining reviewed SNEX prose beside implementation or registration. Preserve `snex_docs_NodeLibrary.cpp`, programmatic exceptions and fallback. Verify legacy readers before removing text.

Coordinate authoring changes to [guidelines/style/snex-api-documentation.md](../../style/snex-api-documentation.md) with `snex-api-catalogue`; do not replace current instructions before migration. Obtain maintainer verification of stripped configurations. This rollout is not C5.

### Acceptance

- Require clean regeneration, no unexplained differences or dropped help, and unchanged DSP, ABI and callables.
- Exercise `HISE_INCLUDE_SCRIPTNODE_METADATA`, `HISE_INCLUDE_SCRIPTNODE_DOCS` and `HISE_INCLUDE_SNEX_API_DOCS` independently.
- Verify no prose in stripped builds and preserve frontend/DLL defaults.

## J-B.1 - Live graph declaration capture

J-C.5 must pass before live binding starts. J-B.2 needs these captured declarations. J-B.3 can proceed independently of graph capture after J-C.5.

Implement the graph declaration-capture portion of decision 7 in `hi_dsp_library/dsl/` (`dsl_Parser.cpp`, `GraphAST.cpp`, `dsl_Model.cpp`). Use parser-supplied identity rather than extraction directives or a text rescan. Refer to [guidelines/snex/graph-pipeline.md](../../snex/graph-pipeline.md) for live binding.

### Acceptance

- Preserve plain descriptions, node Comment, offsets, graph isolation, aliases, template scope and recovery.

## J-B.2 - Live public-parameter help inheritance

Bind explicit parameter help and recursive inheritance through the first direct matched target on the linked public interface. Guard cycles and unresolved links. Keep factory help, exclusive candidates and edit spans.

Use `@` for a `define` placement; a `using` prototype remains reusable. Exercise this declaration:

```cpp
/** A gain stage.
 *  @param Volume: Adjusts the output level in decibels.
 */
define @stage
{
    Graph: core.gain[@gain];
    Parameters: { Volume <=> @gain.Gain; };
};
export @stage;
```

### Acceptance

- Test completion and hover on user-defined receivers. Explicit `@param Volume:` wins; removing it for `Volume <=> @gain.Gain` shows Gain help at `@stage.Vo`.
- Stop inheritance at transformations, ordinary `=>` and raw links. A frequency input must not inherit transformed time help.
- Preserve range/default/unit matching.

## J-B.3 - Live SNEX symbol binding and provider integration

Bind SNEX classes, fields, methods and functions through symbol metadata and existing reports. Reuse `hi_snex/snex_components/snex_GraphCompletion.cpp`, `snex_DebugTools.cpp` and ordinary providers. Integrate with thin MCL and LSP consumers.

### Acceptance

- Preserve graph guards and ordinary SNEX fallback without introducing a new timer or server.

## J-B.4 - Debounced diagnostics and live UI acceptance

Requires both graph help inheritance (J-B.2) and SNEX provider integration (J-B.3).

Publish precise warnings through debounced diagnostics. Compare embedded and LSP results and obtain maintainer live UI review. Record outstanding maintainer checks and deliberate differences at handover.

### Acceptance

- Compare nested and multiple matches, transformations, unresolved symbols, overloads, malformed comments and documented versus undocumented declarations.
- Edits refresh without stale help, unrelated candidates, compilation failures or F5. F5 remains explicit DSP compilation.
- Require live UI review.


## Follow-ups - Unapproved

- J-A.2: SNEX prototype review R is reported complete. Rechecking editor assumptions remains outstanding before parser implementation.
