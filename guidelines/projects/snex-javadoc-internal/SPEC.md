# Standing requirements - snex-javadoc-internal

## Proposed requirements (not approved)

### Visibility semantics

Use Javadoc syntax to declare internal API visibility:

```cpp
/** @class wrap::init
 *  @internal
 *
 *  Attaches an initialiser to a wrapped node.
 */
```

The annotation controls discoverability, not accessibility. Explicit references remain legal. APIs without an explicit visibility annotation remain public by default.

| Consumer | Public | `@internal` |
|---|---|---|
| Compiler and type resolution | Available | Available |
| Code generation | Available | Available |
| Structural metadata | Available | Available |
| Autocomplete | Visible | Hidden |
| Public API documentation | Visible | Hidden |
| Public OpenAPI export | Included | Excluded |
| Hover on explicit references | Available | Available |

Visibility must not affect compilation, overload resolution, type identity or code generation. Retain hover so developers can inspect generated code and existing implementations without advertising internal APIs during normal authoring.

### Structural metadata

Store visibility alongside shared API documentation metadata. Javadoc supplies the authoring syntax. When HISE_INCLUDE_SNEX_API_DOCS=0, SNEX documentation registration and visibility caches are disabled; no independent visibility resource is required.

Keep three independent properties distinct:

- Language availability: whether a target can resolve and compile a type.
- Authoring support: whether a type has an explicit representation in an authoring language such as the graph DSL.
- Public visibility: whether discovery and documentation interfaces advertise a type.

For example, `wrap::init` can be a valid SNEX type without a graph DSL representation or public autocomplete entry. The annotation should be general-purpose rather than wrapper-specific.

### Candidate classifications

Subject to individual API review, candidates for internal visibility are:

- `wrap::init`: programmatic initialization policies.
- `wrap::node`: node interface and metadata adapter.
- `wrap::illegal_poly`: unsupported specialization infrastructure.
- `wrap::no_data`: implementation-level external data suppression.
- `wrap::fix_blockx`: underlying block processing implementation.

`wrap::mod`, `wrap::data` and `wrap::event` have legitimate handwritten SNEX use cases and should remain public unless a separate review establishes otherwise.


## Refinements - Contract updates

- M1: Support @internal with identical semantics for built-in C++-registered APIs and user-authored SNEX declarations.

- M1: Use binary Public/Internal visibility, public by default, with an optional visibility property for programmatic registration. Support types, methods, constructors, individual overloads and constants. Members of public types may be internal; members of internal types inherit internal visibility unconditionally, with no @public override.

- M1: Store API visibility alongside documentation metadata and compile it out when HISE_INCLUDE_SNEX_API_DOCS=0. This supersedes the requirement to retain visibility independently of documentation. No separate visibility table is required.

- M1: Keep scope-aware language access separate from explicit or inherited @internal visibility. Private and protected access must not imply @internal. Preserve local autocomplete for accessible non-public members. Public documentation and exports require public access and non-internal visibility.
