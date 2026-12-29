# Outstanding work - snex-compiler-usability

### Initialization review

- Resolved in M1: validation is context-dependent by default, block and frame channel counts may differ, and SNOB serialization permits zero, one or both audio callbacks.
- Resolved in M1, M2 and M4.9: validate requested modes during preparation and retain exact paired callback bits for existing `FunctionCollection` export consumers.
- Resolved in M3: activate project mode from `project_info.xml` in the effective working directory and use the resource-specific mappings documented in SPEC.md.

### Outstanding notes

- M4.8 published the reusable project contracts in `guidelines/snex/runtime.md`. Catalogue integration belongs to `snex-scriptnode-metadata#C6`; document context and language services belong to `snex-external-editor#L6`.
- M4 implements CLI discovery, publication and dependency resolution. `snex-snob-project-integration` owns separate production backend integration.
- SNEX R4 is the related debugger, editor, graph UI and LSP integration effort.
- Automatic generation of missing callbacks was mentioned as an alternative to validation changes, but introduces additional semantics and may be unnecessary.
