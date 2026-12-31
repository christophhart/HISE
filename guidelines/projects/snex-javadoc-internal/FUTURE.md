# Outstanding work - snex-javadoc-internal

`snex-javadoc-internal` owns implementation and validation. Reuse the shared `snex-api-catalogue` metadata and document the visibility contract in its specification. Keep the completed `snex-javadoc` project closed. C7 can classify additional wrappers independently; workstream order is not a hard dependency.

## M1 - Add structural API visibility and the Javadoc `@internal` annotation

- Add public-by-default visibility to shared API metadata. Use `wrap::init` as the pilot. Keep visibility independent of compilation and graph authoring support.
- Update the SNEX Javadoc annotation reference, including documentation-disabled behavior and consumer semantics.

### Open questions
- Determine whether `@internal` applies to individual methods, constructors, overloads and constants as well as types.
- Determine whether members inherit the visibility of their enclosing type.
- Determine how APIs registered programmatically without Javadoc source annotations supply visibility.
- Decide whether a binary public/internal flag is sufficient or additional visibility levels are needed.
- Other wrapper classifications remain subject to individual API review.

### Acceptance

- Test annotated and unannotated records with documentation enabled and disabled. Verify explicit `wrap::init` usage still resolves and compiles without changing overload resolution, type identity or generated code.

- Sync progress: Architecture investigation complete. Built-in Javadoc binding supports overload matching by signature, and the diagnostics parser attaches Javadoc to user-authored declarations. No code changes reported; implementation and verification remain outstanding.

## M2 - Filter autocomplete, public documentation and OpenAPI exports

- Use M1 visibility for public discovery and export. Preserve hover on explicit references and full structural lookup.

### Open questions

- Resolve how public signatures referencing internal types appear in documentation and OpenAPI exports.
- Decide whether developer tooling should offer an explicit option to include internal APIs in autocomplete and generated documentation.

### Acceptance

- Add regression tests showing `wrap::init` is absent from public suggestions, reference documentation and OpenAPI but remains inspectable on explicit use. Verify public controls such as `wrap::mod` remain discoverable and exported, and check for dangling references.
