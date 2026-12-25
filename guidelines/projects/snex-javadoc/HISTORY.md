# History - snex-javadoc

### Source-reported history

The different metadata models surfaced the need for a reusable Javadoc-style parser that can provide the same autocomplete facilities for client-written code and builtins. The agreed J design was parked before implementation.

Source: `hi_snex/development_plans/migration/drafts/snex-javadoc.md`. Context: [J decisions](../../../hi_snex/development_plans/migration_payload/JAVADOC_PLAN.md), [roadmap](../../../hi_snex/development_plans/migration/drafts/snex.md), [ownership](../../../hi_snex/development_plans/migration/ARCHITECTURE.md), [inventory J](../../../hi_snex/development_plans/migration/INVENTORY.md) and [Q5 preview evidence](../../../hi_snex/development_plans/migration/CLAIM_RESEARCH.md).

## J-C.3 - SNEX builtin comparison pilot

Preview evidence reported 33 entries, 249 operations and 56 fields, not a fixed acceptance gate. `hi_snex/snex_docs/Helpers.cpp:311-356` builds 33 base records; `hi_snex/hi_snex.cpp:128-138` adds reverb with both docs flags and either metadata or graph preprocessing.

Under `tools/snex_compiler/`, `Source/Main.cpp:86-89` guards dispatch; `Source/snex_ApiExport.cpp:8-24` takes command and output path only, not `--strict`. Existing `test_lsp.py:741-846` coverage is preview parity, not full optional-library, viewer or strict validation. See [Q5 preview evidence](../../../hi_snex/development_plans/migration/CLAIM_RESEARCH.md).

## J-C.4 - Scriptnode rich-help comparison pilot

`hi_dsp_library/dsp_nodes/FXNodes.cpp:93-96` assigns damping in `reverb::setWidth`, motivating the hold on Width prose.

## J-C.5 - Reviewed SNEX prose rollout and compatibility gate

`tools/snex_compiler/test_stripped.py:31-68` checks command rejection and selected strings, not full stripping.
