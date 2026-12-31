# Outstanding work - snex-mir-instance-pointers

### Outstanding notes

- Supply isolation evidence and measured reuse costs to `snex` and `snex-snob-project-integration`. Only reuse depends on this work, not existing factory checks, handwritten network proof or XML generation. See [S9](../../../hi_snex/development_plans/migration_payload/SNOB_PROJECT_NODE_INTEGRATION_PLAN.md) and [ownership](../../../hi_snex/development_plans/migration/ARCHITECTURE.md).
- Use [runtime](../../snex/runtime.md), [SNOB v10](../../snex/snob-format.md) and [callables](../../snex/callables.md) as current references. Update runtime ownership documentation with the implementation. Older migration plans are historical, not the current artifact contract. Source paths below are relative to `hi_snex/` unless qualified.
- C4.1 metadata lookup and DSL library resolution can proceed independently. Coordinate changes to generated callbacks, project imports, host replacement and HiseScript receiver lifetime before integration. Do not redesign the exporter or change the shared catalogue to implement the hidden argument.
- Longer retention or disposable disk storage is deferred until hit/miss timings, warm instantiation cost and memory savings are reported.
