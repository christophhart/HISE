# Standing requirements - snex-library-parity

## Established requirements

### Architectural boundaries
- Library first, consumers second. Neither the DSL nor the exporter should compensate for missing SNEX library functionality.
- The SNEX library owns node behaviour, reusable types, template specializations and native bindings. The metadata catalogue describes configurations, capabilities and constraints. `ValueTreeBuilder` owns type construction, composition, initialization and network connections. The Graph DSL provides alternative authoring syntax over the same reusable types.
- Consumers may generate composition and configuration code but must not synthesize substitute node behaviour. The existing nine synthetic control implementations must ultimately be removed, not merely supplemented with reusable alternatives.
- Handwritten SNEX, generated SNEX and DSL-authored networks must use the same reusable library primitives and exhibit equivalent native behaviour. Prototype limitations must not become permanent catalogue constraints.

### Parity and evidence
- The native scriptnode inventory is the coverage authority, not the existing SNEX registration subset.
- Every applicable native scriptnode, wrapper and container requires native configuration and template argument support, equivalent observable behaviour, reusable composition, accurate qualified catalogue metadata and executable regression coverage.
- A voice template argument alone does not establish polyphonic support. Unknown modulation scaling must not be interpreted as normalized.
- Verified means native-reference behavioural parity demonstrated. Missing means no suitable reusable SNEX implementation exists. Defective means an implementation exists but fails parity requirements. Inapplicable means an explicitly justified architectural exclusion.
- Genuine architectural exclusions require maintainer agreement. Missing implementations are not exclusions.
- Native C++ establishes reference behaviour; handwritten SNEX using reusable types establishes library parity against that reference. Generated SNEX using those same types establishes downstream consumer correctness, not independent library parity.
- Catalogue presence, registration, API availability and compilation alone are insufficient evidence. Full library parity is a prerequisite for consumer development.

## Proposed requirements (not approved)

### Project and integration boundary
- Consolidate `D.parity.1` and `D.parity.2` with the existing `D.library-parity` scope in the dedicated `snex-library-parity` project rather than maintaining overlapping initiatives.
- Retain `snex-exporter-refinements` as the working branch to reuse the existing catalogue, wrapper and compiler infrastructure.
- Establish an intermediate merge checkpoint after independently verified library parity and before continuing exporter refinements. Make parity a shared cross-branch prerequisite rather than an internal exporter milestone.

### Architecture under consideration
- Investigate shared registration declarations across the SNEX library, native function map and catalogue following the wrapper descriptor pattern.
- Investigate a common native template signature representation aligned with `ConfigurationSignature` and `TargetBinding`.
- Investigate generic construction of complex native template types without consumer-specific implementations and reusable container compositions where direct registration is unnecessary.
- Establish permanent automated coverage enforcement; investigate automated inventory reconciliation and native-reference regression generation.

### Knowledge transfer
- Use `guidelines/projects/snex-library-parity/reference/` as the proposed permanent documentation destination for the inventory baseline, registration architecture, native template mappings, behavioural verification criteria, coverage results and justified exclusions.


## Refinements - Contract updates

- P0: Exclude analyse.specs as debug-only instrumentation and routing.global_send and routing.global_receive because global audio routing is unsafe across DLL and SNEX boundaries. Retain factory and catalogue coverage.

- P0: Exclude core.snex_osc, core.snex_node, core.snex_shaper, core.faust and math.neural from SNEX parity. The new system supersedes the three deprecated SNEX hosts, but their existing C++ export support must remain functional.

- P1: Support if constexpr with mandatory compile-time branch selection independent of optimization settings. Discard inactive branches before dependent template resolution rather than relying on optional ConstantFolding.

- P1: Accept the optional C++ dependent template disambiguator after a dot while retaining existing SNEX member-call syntax, allowing shared C++ and SNEX source.
