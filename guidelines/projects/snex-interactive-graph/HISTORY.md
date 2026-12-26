# History - snex-interactive-graph

### Source-reported history

Source: `hi_snex/development_plans/migration/drafts/snex-interactive-graph.md`. The controlling resume note supersedes the old next-X2 instruction. The original reports are summarized as implementation and live evidence, not blanket completion or acceptance. Sources: [H](../../../hi_snex/development_plans/migration_payload/INTERACTIVE_GRAPH_PLAN.md), [B](../../../hi_snex/development_plans/migration_payload/GRAPH_DSL_PLAN.md), [architecture](../../../hi_snex/development_plans/migration/ARCHITECTURE.md), [inventory](../../../hi_snex/development_plans/migration/INVENTORY.md), [Q4](../../../hi_snex/development_plans/migration/CLAIM_RESEARCH.md).

## H0 - Self-contained interfaces

H0 is reported implemented. Debug coverage: 959 playground, 39 CLI, 46 LSP, 3 stripped-build tests and 32 graph round trips. CLI checked source-free SNOB automation and wrapped/unwrapped C++ headers.

## H1 - Graph identity and declaration resolution

H1 is reported implemented. Debug coverage: 960 playground, 40 CLI, 47 LSP, 3 stripped checks and 34 XML round trips.

## H2 - Interpreted graph loading

H2/H4 are reported experimental for builtin graphs, not a full host cutover. CLI expansion at `hi_snex/snex_cli/snex_CommandLineRunner.cpp:696-756` and local import validation at `hi_dsp_library/dsl/dsl_Compiler.cpp:125-166` are distinct from host playback.

## H4 - F5 recompilation and host lifecycle boundary

- accepted: The maintainer signed off F5 recompilation and host lifecycle after confirming that the Debug teardown leaks are gone and the `.snex` popup lists files for the correct processor. Non-DSL Script FX recall remains deferred to `snex#R`.

## X0 - Synchronize transient literal edits with the authored document

The original report records live verification of X0-X2 without itemized scenario acceptance.

## X1 - Patch effective literals, formulas and safe serial permutations

X1 is covered by the original X0-X2 live verification report, not individual scenario sign-off.

## X2 - Resolve effective edit sites along graph expansions

X2 is covered by the original X0-X2 live verification report, without evidence that every insertion and undo case was accepted.

## H3 - Network-local wrapped imports and routed compilation

The original report records live verification of H3-H3.2. 88 macOS Debug playground integration cases passed, including mono compilation and SNOB reload.

## H3.1 - Independent interpreted debug sessions per placement

H3.1 is covered by the H3-H3.2 live report. Playground callback refresh does not establish an itemized live UI result.

## H3.2 - Placement-aware network debugging and workspace navigation

H3.2 is covered by the original H3-H3.2 live verification report, not individual scenario acceptance.

## D2 - General interpreter breakpoint handling

The original report records live verification of general interpreter H:D2-D4 without itemized scenario acceptance.

## D3 - General interpreter stepping and instruction movement

D3 is covered by the original general interpreter H:D2-D4 live report.

## D4 - General interpreter live receiver inspection

D4 is covered by the original general interpreter H:D2-D4 live report.

## H5.3 - Shared graph completion for LSP and embedded editing

The original report records live review of H5.3, not acceptance of each completion case.
