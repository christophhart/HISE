> Original proposal - read-only historical reference.
> The actual implementation is subject to change. Consult PLAN.md and SPEC.md for current requirements.
> Do not update this snapshot during implementation. Compare it with HISTORY.md at completion.
> Original location for resolving relative links: guidelines/proposals/snex-javadoc-internal.md

# SNEX Internal API Visibility

Introduce an `@internal` annotation to keep implementation-level APIs available to the compiler while excluding them from public documentation and autocomplete.

## Motivation

Some SNEX types are necessary for generated code and internal implementation details but offer little value to users writing SNEX manually.

`wrap::init` is a good example. It attaches custom initialization logic to an existing node type:

```cpp
using QuietGain = wrap::init<core::gain<1>, GainInitialiser>;
```

Although this remains useful for generated code and composable initialization policies, handwritten SNEX can generally express the same intent more naturally through inheritance.

Removing such types from the language would break legitimate use cases. Advertising them alongside public APIs unnecessarily increases the complexity of the authoring experience.

The underlying distinction is between **language availability and public API visibility**.

## Proposed annotation

Use Javadoc syntax to declare internal API visibility:

```cpp
/** @class wrap::init
 *  @internal
 *
 *  Attaches an initialiser to a wrapped node.
 */
```

The annotation describes discoverability, not accessibility. Explicit references remain legal.

## Required semantics

| Consumer | Public | `@internal` |
|---|---|---|
| Compiler and type resolution | Available | Available |
| Code generation | Available | Available |
| Structural metadata | Available | Available |
| Autocomplete | Visible | Hidden |
| Public API documentation | Visible | Hidden |
| Public OpenAPI export | Included | Excluded |
| Hover on explicit references | Available | Available |

Retaining hover allows developers to understand generated code and existing implementations without promoting internal APIs during normal authoring.

Visibility must not affect compilation, overload resolution, type identity or code generation.

## Structural metadata

The visibility property should belong to the shared API catalogue rather than exist exclusively in documentation records.

Javadoc provides the authoring syntax, but the resulting visibility information must remain available when documentation is compiled out.

Three independent properties must remain distinct:

- **Language availability:** Whether a type can be resolved and compiled by a target.
- **Authoring support:** Whether a type has an explicit representation in an authoring language such as the graph DSL.
- **Public visibility:** Whether a type is advertised through discovery and documentation interfaces.

For example, `wrap::init` can be a valid SNEX type without having a graph DSL representation or appearing in public autocomplete.

Existing APIs without an explicit visibility annotation should remain public by default.

## Observed implementation context

- `wrap::init` is registered in SNEX and has constructor forwarding logic.
- No handwritten regression fixture exercising `wrap::init` was identified during the wrapper inventory review.
- Both `wrap::init` and `wrap::node` serve implementation-level purposes without requiring graph DSL authoring support.
- No existing `@internal` implementation was identified in the relevant SNEX documentation and metadata code.
- `snex-javadoc` is completed, with all 12 milestones accepted.

These observations motivate the proposal but do not establish that visibility filtering already exists.

## Potential candidates

The following wrappers are candidates for internal visibility, subject to individual API review:

| Wrapper | Rationale |
|---|---|
| `wrap::init` | Programmatic initialization policies |
| `wrap::node` | Node interface and metadata adapter |
| `wrap::illegal_poly` | Unsupported specialization infrastructure |
| `wrap::no_data` | Implementation-level external data suppression |
| `wrap::fix_blockx` | Underlying block processing implementation |

Conversely, `wrap::mod`, `wrap::data` and `wrap::event` have legitimate handwritten SNEX use cases and should remain public unless a separate review establishes otherwise.

The annotation should be general-purpose rather than wrapper-specific.

## Ownership and knowledge transfer

The proposed home is `snex-api-catalogue`, since visibility is a structural API property shared by multiple consumers.

The completed `snex-javadoc` project should not need to be reopened merely because Javadoc supplies the annotation syntax.

`snex-scriptnode-metadata#C7` can classify wrapper visibility as part of its structural metadata inventory without assuming responsibility for implementing general API filtering.

Document the visibility contract in the `snex-api-catalogue` specification and add `@internal` to the SNEX Javadoc annotation reference, including its documentation-disabled behavior and consumer semantics.

## Open questions

- Should `@internal` apply to individual methods, constructors, overloads and constants as well as types?
- Should members inherit the visibility of their enclosing type?
- How should public signatures referencing internal types appear in documentation and OpenAPI exports?
- Should developer tooling provide an explicit option to include internal APIs in autocomplete and generated documentation?
- How should visibility be supplied for APIs registered programmatically without Javadoc source annotations?
- Is a binary public/internal flag sufficient, or are additional visibility levels likely to be needed?

The guiding principle is that internal APIs remain fully functional and inspectable without becoming part of the advertised public authoring surface.
