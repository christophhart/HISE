# SNEX Library Parity

Establish complete, independently verified SNEX library parity with native C++ scriptnode before further DSL and exporter development, preventing consumers from concealing missing library functionality with bespoke implementations.

## Motivation

The metadata and exporter investigation exposed a fundamental distinction between catalogue coverage, SNEX registration, executable behaviour and exporter support.

Successful compilation of a generated network does not establish that its constituent nodes exist as reusable SNEX library types. Previous acceptance criteria allowed consumer-specific implementations to obscure gaps in the underlying library.

The architectural objective is **library first, consumers second**.

Handwritten SNEX, generated SNEX and DSL-authored networks should all use the same reusable library primitives and exhibit equivalent native behaviour.

## Observed coverage

The catalogue audit established the following baseline:

| Category | Observed coverage |
|---|---:|
| Catalogue records | 197 |
| Native SNEX leaf registrations | 70 of 148 |
| Registered SNEX control node types | 0 of 48 |
| Generated control implementations | 9 |
| Custom global cable implementations | 1 |
| Registered SNEX wrappers | 8 of 22 |
| Directly registered containers | 2 of 27 |
| Additional containers with registered composition ingredients | 11 |
| Leaf factories admitted by ValueTreeBuilder | 17 of 148 |

These figures describe implementation and registration coverage, not verified behavioural parity.

Additional findings:

- All 70 native registration pairs match catalogue channel masks.
- Fifty registered leaf nodes accept a voice argument, but ten use mono implementations.
- Twenty modulation sources have unknown output scaling.
- The exporter rejects 63 registered native leaf nodes.
- Forty of those rejected nodes appear suitable for ordinary generic generation without additional declared capabilities.

## The xfader example

`control::xfader` illustrates the architectural problem.

Native C++ supports nine fader modes. The current exporter generates a custom `CableStage_*` structure using `control::xfader_logic`, which hardcodes `scriptnode::faders::linear`.

There is no corresponding registered `control::xfader` SNEX template.

Consequently, a successful DSL cable execution test establishes that the generated implementation works for its tested configuration. It does not establish reusable xfader availability or native feature parity.

All nine currently executable controls rely on generated implementations rather than standalone SNEX control node types.

These prototype limitations must not become permanent catalogue constraints.

## Architectural principle

**Neither the DSL nor the exporter should compensate for missing SNEX library functionality.**

| Component | Responsibility |
|---|---|
| SNEX library | Node behaviour, reusable types, template specializations and native bindings. |
| Metadata catalogue | Accurate descriptions of configurations, capabilities and constraints. |
| ValueTreeBuilder | Type construction, composition, initialization and network connections. |
| Graph DSL | Alternative authoring syntax over the same reusable library types. |

Consumers may generate composition and configuration code. They must not synthesize substitute node behaviour.

The existing nine synthetic control implementations must ultimately be removed, not merely supplemented with reusable alternatives.

## Required parity guarantees

Every applicable native scriptnode, wrapper and container must:

- Be expressible in ordinary handwritten SNEX.
- Support its native configuration options and template arguments.
- Exhibit equivalent observable behaviour to native C++.
- Be composable using reusable library primitives.
- Have accurate, qualified catalogue metadata.
- Have executable regression coverage.

Parity includes applicable semantics for:

- Parameters and parameter ranges.
- Modulation outputs and scaling.
- Voice handling and actual polyphonic behaviour.
- Channel configurations.
- External data and resource access.
- Routing and control connections.
- Wrapper specialization.
- Container composition.

A voice template argument alone does not establish polyphonic support. Unknown modulation scaling must not be interpreted as normalized.

Genuine architectural exclusions require explicit justification and maintainer agreement. Missing implementations are not exclusions.

## Verification model

The native scriptnode inventory is the coverage authority, not the subset already registered in SNEX.

Every inventory entry must have an explicit outcome:

- **Verified:** Native-reference behavioural parity demonstrated.
- **Missing:** No suitable reusable SNEX implementation exists.
- **Defective:** An implementation exists but fails parity requirements.
- **Inapplicable:** An explicitly justified architectural exclusion.

The intended verification chain is:

1. Native C++ establishes reference behaviour.
2. Handwritten SNEX demonstrates equivalent behaviour using reusable library types.
3. Generated SNEX demonstrates equivalent behaviour using those same types.

The first two establish library parity. The third establishes downstream consumer correctness.

API presence, successful registration and compilation alone are insufficient evidence.

Coverage enforcement should be permanent and automated so that newly introduced native nodes cannot silently escape parity verification.

## Project ownership

The proposed dedicated `snex-library-parity` project owns complete reusable library implementation and independent native-reference verification.

Its scope encompasses architecture, control nodes, remaining DSP nodes, wrappers, containers and specialized native configurations.

The proposal consolidates the recently introduced `D.parity.1` and `D.parity.2` work with the existing `D.library-parity` scope rather than maintaining overlapping initiatives.

Project ownership remains distinct from workstream execution:

| Project | Responsibility |
|---|---|
| `snex-library-parity` | Implement and verify reusable library parity. |
| `snex-scriptnode-metadata` | Describe the verified library through qualified metadata. |
| `snex-network-to-snob` | Generate executable networks using library types. |
| `snex-graph-dsl` | Author networks using the same library types. |

## Proposed integration boundary

Retain `snex-exporter-refinements` as the working branch. It already contains the relevant catalogue, wrapper and compiler infrastructure, avoiding unnecessary reconciliation across overlapping branches.

Establish an intermediate merge checkpoint after independently verified library parity and before continuing exporter refinements.

This would allow `snex_fft` to resume DSL development without waiting for the entire exporter workstream to finish.

Library parity would therefore become a shared prerequisite across branches rather than an internal exporter milestone.

`snex-scriptnode-metadata` C4.1 remains paused. Its proposed prerequisite is completion of the dedicated parity project's independent verification. `snex-network-to-snob` M4.1 remains downstream.

## Architectural possibilities

The following approaches warrant investigation but are not yet established decisions:

- Shared registration declarations between the SNEX library, native function map and catalogue, following the wrapper descriptor pattern.
- A common representation of native template signatures aligned with `ConfigurationSignature` and `TargetBinding`.
- Generic construction of complex native template types without consumer-specific implementations.
- Reusable container compositions where direct native registration is unnecessary.
- Automated inventory reconciliation and native-reference regression generation.

## Open questions

- What is the authoritative representation of the complete native scriptnode inventory?
- Can shared declarations eliminate registration drift across the library, native function map and catalogue?
- Can the existing configuration machinery represent every required native template signature?
- Which containers require dedicated SNEX types rather than equivalent reusable compositions?
- What observable equivalence criteria apply to stateful DSP, modulation, routing and external resources?
- How should legitimate architectural exclusions be represented and enforced?
- What evidence is sufficient to establish independent library-wide parity?

## Knowledge transfer

The proposed documentation destination is:

`guidelines/projects/snex-library-parity/reference/`

The permanent reference material should capture the inventory baseline, registration architecture, native template mappings, behavioural verification criteria, coverage results and justified exclusions.

Existing evidence:

- [C4.1 architecture and coverage audit](guidelines/projects/snex-scriptnode-metadata/reference/C4.1-audit.md)
- [Complete 197-record catalogue inventory](guidelines/projects/snex-scriptnode-metadata/reference/C4.1-catalogue.csv)
- [Historical native coverage and missing bindings](guidelines/projects/snex-scriptnode-metadata/reference/C5.3.md)
- [Earlier exporter research](guidelines/projects/snex-network-to-snob/reference/m4-1-research.md)

Relevant implementation references:

| File | Relevance |
|---|---|
| `hi_snex/snex_library/snex_jit_NodeLibrary.cpp` | Native registrations and control helpers. |
| `hi_dsp_library/node_api/helpers/NativeNodeFunctionMap.cpp` | Corresponding native registrations. |
| `hi_dsp_library/node_docs/Helpers.{h,cpp}` | Catalogue and target configuration machinery. |
| `hi_dsp_library/node_api/nodes/WrapperDescriptors.h` | Shared descriptor precedent. |
| `hi_dsp_library/node_docs/ContainerComposition.cpp` | Reversible container mappings. |
| `hi_snex/snex_cpp_builder/snex_jit_ValueTreeBuilder.cpp` | Existing consumer-specific generation and eligibility restrictions. |

The audit baseline is `snex-exporter-refinements` at `ce62e0f8c`, including DSL library integration revision `06a2a311a`.

## Governing principle

Full library parity is a prerequisite for consumer development, not an eventual consequence of it.

The cost of delaying visible exporter progress is preferable to repeatedly discovering and repairing missing library abstractions through downstream consumers.
