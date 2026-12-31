# History - snex-javadoc-internal

### Source-reported history

### Motivation and observed implementation context

The proposal in `guidelines\proposals\snex-javadoc-internal.md` distinguishes language availability from public API visibility. Implementation-level types can be necessary for generated code without benefiting handwritten SNEX authoring.

For example, `wrap::init` attaches custom initialization logic to an existing node type:

```cpp
using QuietGain = wrap::init<core::gain<1>, GainInitialiser>;
```

Generated code and composable initialization policies benefit from this mechanism, while handwritten SNEX can generally express the same intent through inheritance. Removing such types would break legitimate use cases; advertising them increases authoring complexity.

The wrapper inventory review reported that `wrap::init` is registered in SNEX and has constructor forwarding logic. No handwritten regression fixture exercising `wrap::init` was identified. Both `wrap::init` and `wrap::node` serve implementation-level purposes without requiring graph DSL authoring support.

No existing `@internal` implementation was identified in the relevant SNEX documentation and metadata code. These observations do not establish that visibility filtering exists.

The external `snex-javadoc` project was reported completed, with all 12 milestones accepted.


## M1 - Add structural API visibility and the Javadoc `@internal` annotation

### Implementation reflection

#### Discoveries

- Disabling SNEX API documentation removes the entire built-in catalogue and makes SET_SNEX_DOCS a no-op, rather than merely stripping descriptions. The proposed separate visibility resource was dropped because documentation-disabled builds were not expected to have discovery consumers.
- Live diagnostics expected a return type before a function name. Added constructor recognition with a distinct constructor category and tested it alongside overloads, nested types and enum constants.

<!-- end implementation reflection -->

- accepted: Maintainer approved M1 after review.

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

### Implementation reflection

#### Discoveries

- The SNEX OpenAPI adapter already emits opaque inline x-snex-type schemas. Filtering a fresh catalogue before export preserved exact symbolic names and avoided dangling references without a new schema path.

<!-- end implementation reflection -->

- accepted: Maintainer confirmed all embedded HISE editor smoke checks passed, including visibility changes after recompilation.

- Use M1 visibility for public discovery and export. Preserve hover on explicit references and full structural lookup.

### Open questions

- Resolve how public signatures referencing internal types appear in documentation and OpenAPI exports.
- Decide whether developer tooling should offer an explicit option to include internal APIs in autocomplete and generated documentation.

### Acceptance

- Add regression tests showing `wrap::init` is absent from public suggestions, reference documentation and OpenAPI but remains inspectable on explicit use. Verify public controls such as `wrap::mod` remain discoverable and exported, and check for dangling references.


## _lifecycle - Project transitions

- 2026-12-31: Active -> Completed
