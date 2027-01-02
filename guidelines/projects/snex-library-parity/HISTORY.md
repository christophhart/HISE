# History - snex-library-parity

### Source-reported history

Source: `guidelines/proposals/snex-library-parity.md`.

The audit baseline was `snex-exporter-refinements` at `ce62e0f8c`, including DSL library integration revision `06a2a311a`. The metadata and exporter investigation distinguished catalogue coverage, SNEX registration, executable behaviour and exporter support. Previous consumer acceptance criteria allowed bespoke implementations to obscure missing library functionality.

### Observed coverage
- Catalogue records: 197.
- Native SNEX leaf registrations: 70 of 148.
- Registered SNEX control node types: 0 of 48.
- Generated control implementations: 9.
- Custom global cable implementations: 1.
- Registered SNEX wrappers: 8 of 22.
- Directly registered containers: 2 of 27.
- Additional containers with registered composition ingredients: 11.
- Leaf factories admitted by `ValueTreeBuilder`: 17 of 148.

All 70 native registration pairs matched catalogue channel masks. Fifty registered leaf nodes accepted a voice argument, but ten used mono implementations. Twenty modulation sources had unknown output scaling. The exporter rejected 63 registered native leaf nodes; 40 appeared suitable for ordinary generic generation without additional declared capabilities. These figures describe implementation and registration coverage, not verified behavioural parity.

### Consumer-specific implementation evidence
Native C++ supports nine `control::xfader` modes. The exporter generated a custom `CableStage_*` structure using `control::xfader_logic`, hardcoding `scriptnode::faders::linear`. No corresponding registered `control::xfader` SNEX template existed. Successful DSL cable execution therefore demonstrated only the generated implementation's tested configuration. All nine executable controls relied on generated implementations rather than standalone SNEX control node types.

Supporting exporter evidence: [Earlier exporter research](../../proposals/guidelines/projects/snex-network-to-snob/reference/m4-1-research.md).

## independent-parity - Implement and independently verify reusable SNEX library parity

The [C4.1 architecture and coverage audit](../../proposals/guidelines/projects/snex-scriptnode-metadata/reference/C4.1-audit.md) identified substantial gaps between catalogue coverage, registration and executable behaviour. The [Complete 197-record catalogue inventory](../../proposals/guidelines/projects/snex-scriptnode-metadata/reference/C4.1-catalogue.csv) and [Historical native coverage and missing bindings](../../proposals/guidelines/projects/snex-scriptnode-metadata/reference/C5.3.md) provide supporting evidence.

### Implementation references
- `hi_snex/snex_library/snex_jit_NodeLibrary.cpp`: native registrations and control helpers.
- `hi_dsp_library/node_api/helpers/NativeNodeFunctionMap.cpp`: corresponding native registrations.
- `hi_dsp_library/node_docs/Helpers.{h,cpp}`: catalogue and target configuration machinery.
- `hi_dsp_library/node_api/nodes/WrapperDescriptors.h`: shared descriptor precedent.
- `hi_dsp_library/node_docs/ContainerComposition.cpp`: reversible container mappings.
- `hi_snex/snex_cpp_builder/snex_jit_ValueTreeBuilder.cpp`: consumer-specific generation and eligibility restrictions.


## P0 - Reconcile the native inventory and define parity evidence

### Implementation reflection

#### Discoveries

- Of six missing native factory records, only container.clone requires SNEX parity (P7). Reviewed SNEX exclusions must be independent of native C++ compilation support.

<!-- end implementation reflection -->
