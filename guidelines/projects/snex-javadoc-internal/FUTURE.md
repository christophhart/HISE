# Outstanding work - snex-javadoc-internal

`snex-javadoc-internal` owns implementation and validation. Reuse the shared `snex-api-catalogue` metadata and document the visibility contract in its specification. Keep the completed `snex-javadoc` project closed. C7 can classify additional wrappers independently; workstream order is not a hard dependency.

## M2 - Filter autocomplete, public documentation and OpenAPI exports

- Use M1 visibility for public discovery and export. Preserve hover on explicit references and full structural lookup.

### Open questions

- Resolve how public signatures referencing internal types appear in documentation and OpenAPI exports.
- Decide whether developer tooling should offer an explicit option to include internal APIs in autocomplete and generated documentation.

### Acceptance

- Add regression tests showing `wrap::init` is absent from public suggestions, reference documentation and OpenAPI but remains inspectable on explicit use. Verify public controls such as `wrap::mod` remain discoverable and exported, and check for dangling references.
