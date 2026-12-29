# Outstanding work - snex-interactive-graph

### Initialization review

- The source groups H:D2-D4 without explicitly assigning individual debugger behaviors to each ID. Confirm the provisional allocation of breakpoint handling, instruction movement and receiver inspection against [H](../../../hi_snex/development_plans/migration_payload/INTERACTIVE_GRAPH_PLAN.md).
- H5.0/H5.2 share a diagnostics requirement without distinct exit checks or implementation reports. Clarify their boundaries and whether their work should remain separate.
- Ordinary parity, hover, navigation and references remain open. The source does not assign them to individual local H5 milestones or establish a distinct local H5.4 deliverable apart from the external structured-binding scope.
- Experimental H2/H4 and the grouped live reports do not establish individual host scenario acceptance. H5.3 has live review evidence rather than explicit sign-off.

### Outstanding notes

- For live reconciliation record fixture, host, routing, debug mode, steps and observed result.
- The `snex` R cleanup retired the experimental switch. Defer UX reassessment until real use. See [architecture](../../../hi_snex/development_plans/migration/ARCHITECTURE.md) and [H](../../../hi_snex/development_plans/migration_payload/INTERACTIVE_GRAPH_PLAN.md).
- Before `snex-graph-dsl` C4.5, agree which interactive results justify clone authoring and hand over those specific checks and gaps without requiring all H5 polish. Keep live mappings transient. Optional one-time XML migration belongs to [B.offline](../snex-graph-dsl/FUTURE.md), not the interactive editor.
- Tree-sitter publication and pin updates require separate authorization and belong with `snex-external-editor`.
- H5.3/H5.4 structured binding belongs to `snex-javadoc` J-B after J-A/J-C. Bind public parameter descriptions to user graph members. Explicit `@param` wins; otherwise recurse through the first direct `<=>` target only, never transforms or ordinary cables. Reuse the report and UriError for non-blocking warnings. No HiseScript changes or new analysis lifecycle.
- Maintain the live sections of [guidelines/snex/graph-pipeline.md](../../snex/graph-pipeline.md). Reference [guidelines/snex/graph-dsl.md](../../snex/graph-dsl.md) for authored syntax, [guidelines/snex/runtime.md](../../snex/runtime.md) for session lifetime and [guidelines/snex/snob-format.md](../../snex/snob-format.md) for local imports.

## H4 - F5 recompilation and host lifecycle boundary

Non-DSL Script FX recall remains tracked under `snex#R`.

### Regression checks

- F5 from either editor recompiles the owning Script FX. Replace all loaded SNEX-backed networks with existing source files before onInit. Preserve networks on non-F5 compilation.
- Demonstrate silence on failure, successful repair and persistence across repeated F5, with safe suspension, callback handling, teardown and ownership.
