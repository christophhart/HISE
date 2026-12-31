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

<!-- end implementation reflection -->
