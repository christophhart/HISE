# Outstanding work - snex-javadoc

### Outstanding notes

- External resume gate: await completion of `snex` review R and recheck editor assumptions; D/E compilation alone is insufficient. See [roadmap](../../../hi_snex/development_plans/migration/drafts/snex.md).
- J-B is required for `snex-scriptnode-metadata` C5 but does not replace C1 proof or C4.5. C5 remains the external bulk website migration, distinct from J-C.5. See [ownership](../../../hi_snex/development_plans/migration/ARCHITECTURE.md) and [inventory J](../../../hi_snex/development_plans/migration/INVENTORY.md).
- The original interactive handoff is missing. Reconcile H5 directly with the `snex-interactive-graph` editor owner; embedded editor behavior stays with H5. See [ownership](../../../hi_snex/development_plans/migration/ARCHITECTURE.md).
- Coordinate future maintenance of [guidelines/style/snex-api-documentation.md](../../style/snex-api-documentation.md) with `snex-api-catalogue` for authoring changes after migration.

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
