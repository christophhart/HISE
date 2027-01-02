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

- accepted: Reconcile the native inventory and define parity evidence

- Implementation checkpoint: [Red baseline, live factory results and approved exclusions](reference/P0.md). Playground checker and matrix probes pass. The full suite intentionally fails. All six missing factory records added, including `container.clone` (P7). Eight reviewed exclusions encoded and checked. Maintainer confirmed the live HISE `Scriptnode builtin factory coverage` rerun passed.

- Interview decision: Only constructs and configurations supported by native scriptnode are in scope across all milestones. Include the reusable types needed to express them. C++ template flexibility alone does not add supported configurations. For example, cover the six fixed-block factories (8, 16, 32, 64, 128, 256), not `wrap::fix_block<96, T>`.
- Interview decision: Require the full execution matrix for every behavioural case across P1 through P7. Define each fixture once and run it automatically against native C++, the SNEX interpreter, MIR and source-free SNOB reload. Compare each SNEX result directly with native C++. A skipped or failing path prevents Verified status; no representative backend sampling.
- Interview decision: Strict inventory enforcement. Every new applicable native node or supported variant must ship with a reusable SNEX implementation and passing full-matrix evidence in the same change. The inventory check fails even if the gap is explicitly recorded as Missing or Defective. Only maintainer-approved architectural exclusions are exempt.
- Interview decision: Allow small floating-point differences such as one ULP of platform rounding noise, even for shared native implementations. Compare audio sample by sample, modulation and floating-point parameters with justified absolute and relative tolerances. Compare discrete values, counts, order and routing exactly. Unexpected non-finite results fail.
- Interview decision: Exhaust all supported finite structural combinations (e.g. all 9 xfader modes x 7 output counts = 63 specializations). Use representative boundary cases for continuous parameters and targeted combinations for wiring, lifecycle and state interactions. Run every selected behavioural case through the full matrix.
- Interview decision: Use the metadata catalogue as a shared checklist, not a second hand-maintained inventory. Follow `verifyAllEndpointsTested()` in `hi_backend/backend/ai_tools/tests/ServerUnitTests.cpp`. Reconcile native scriptnode factories and applicable catalogue entries in both directions. Independently check actual SNEX registrations, required native function bindings and completed playground cases against their respective obligations. A composed container need not have a dedicated native binding. Registration never proves behaviour.
- Interview decision: Keep non-compilable nodes in factory and catalogue checks. Use compilation metadata, not a separate skip list, to exempt only reviewed, maintainer-approved architectural exclusions from SNEX binding and behavioural checks. Unknown capability or missing implementation is not an exemption. Keep SNEX eligibility distinct from native C++ compilation support. Preserve C++ export for the three deprecated SNEX hosts. Do not infer compilability from `USE_BACKEND`.
- Compare identities and applicable configurations, not counts alone. Report missing and unexpected identities with the responsible site. Report coverage gaps as unit-test failures, never as `jassert` during normal registration.
- Start with the [audit](../snex-scriptnode-metadata/reference/C4.1-audit.md), [catalogue](../snex-scriptnode-metadata/reference/C4.1-catalogue.csv) and [binding history](../snex-scriptnode-metadata/reference/C5.3.md). Identify the authoritative native sources and reconcile differences, aliases and overlapping counts. Do not treat 197 catalogue records or existing registrations as the denominator.
- Decide how to record configuration domains, evidence, untested cases and approvals. Define exact comparisons for discrete observations, justified numeric tolerances and deterministic fixtures for state, modulation, routing and resources.

### Acceptance

- P0 establishes a reproducible red baseline: the checker tests pass and the strict parity suite fails on real gaps. No audit-only mode or exemptions for existing gaps. In P1 through P7, write failing behavioural tests before fixes and turn the suite green incrementally without weakening the checks.
- A reproducible inventory assigns each native type and configuration family to a milestone. Distinguish Missing, Defective, Verified and Inapplicable per SPEC. Track pending evidence separately; an untested registration is not a verdict.
- Demonstrate that the inventory check rejects an untracked native entry, an equal-count identity mismatch, a new entry explicitly marked Missing and a missing test. Specify how to cover finite choices, continuous ranges, invalid arguments and combinations without silently sampling away a native feature.


## P0.1 - Classify SNEX implementation strategies

### Implementation reflection

#### Discoveries

- 22 native scalar math imports target StandardLibrary. Exact type-name matches omit physical compositions; the separate structural check remains necessary.

<!-- end implementation reflection -->

- accepted: Classify SNEX implementation strategies

- Record the intended implementation of each applicable factory, wrapper and container in the shared catalogue. StandardLibrary means ordinary SNEX source; Native means direct C++ registration; NativeWithParameters means native code calling SNEX parameter destinations via a parameter::snex-style adapter; Custom means dedicated SNEX implementation or compiler support. Review ambiguous groups and justify every Custom classification.
- Keep strategy independent of exclusions, availability, execution evidence and consumer code generation. Do not implement nodes in this milestone.

### Review decisions

- Use StandardLibrary for the static channel/send map in routing.matrix, local cables, scalar math (including math.map and math.expr) and ordinary control logic. Keep math.table, math.pack, audio send/receive and host tempo/transport services native. Preserve native imports until replacement behaviour is proven.
- Use Math.randomDouble() for control.random and random MIDI, timer and clone modes. Compare triggers, delivery count, range and mode-specific bounds rather than unrelated random sequences. No new RNG type is required.
- NativeWithParameters covers control.cable_pack, cable_table, sliderbank, routing.global_cable and envelope.simple_ar, ahdsr and flex_ahdsr. Generalize the existing NativeRuntimeCable::Parameter mechanism, not the exporter.
- Custom follows the underlying mechanism: 22 wrappers specialize child storage and forwarding, 27 ordinary container records use specialized composition builders, and the four clone records need indexed child addressing and active-count propagation. Keep clone-specific support separate from the scalar parameter adapter.
- [P0.1 inventory and reproduction](reference/P0.1.md)

### Acceptance

- Round-trip strategy through catalogue JSON. Report the full inventory by strategy and reconcile against existing registrations. Require zero unassigned applicable records, no strategies on excluded records and unchanged P0 exclusions and parity failures.


## P1 - Prove reusable bindings with all nine xfader modes

### Implementation reflection

#### Discoveries

- The parser already has constexpr and template tokens and mandatory constant-expression evaluation. Ordinary constant folding can eliminate branches but may occur too late to prevent invalid dependent specialization resolution. The point at which the parser resolves dependent calls remains unconfirmed.

<!-- end implementation reflection -->


## P3 - Complete the remaining controls and routing nodes

### Implementation reflection

#### Discoveries

- control.tempo_sync advertises a multiplier range of 1-16 but its setter clamps to 1-32. Initial internal state also differs from the declared unsynced default. DllBoundaryTempoSyncer can be supplied through the voice context for headless native comparisons.
- control.sliderbank receives host-initiated indexed deliveries outside processing callbacks and resizes its slider pack to the static output count. Buffer access alone cannot reproduce these semantics. The global cable precedent still hardcodes callback discovery and binding across execution backends; indexed outputs, interpreter reentrancy and retained listener lifetime remain unverified.

<!-- end implementation reflection -->


## P6 - Verify native wrapper specializations

### Implementation reflection

#### Discoveries

- wrap::oversample retains a child preparation callback for native configuration changes. MIDI and fixed-block wrappers instead expose native BlockCursor operations so SNEX invokes the child directly, avoiding a native-to-SNEX callback where control flow can be inverted.

<!-- end implementation reflection -->


## P7 - Verify containers and reusable compositions

### Implementation reflection

#### Discoveries

- MemoryReference supports constant byte offsets, while Subscript supplies runtime indexing. Clone child addressing needs the stride of the entire cloned chain plus the selected child's constant offset. Fixed storage capacity and runtime active count are distinct; a SNEX-owned implementation remains unproven.

<!-- end implementation reflection -->


## P4 - Verify and repair existing DSP bindings

### Implementation reflection

#### Discoveries

- Native math.mul already uses hmath::vmuls for blocks and scalar multiplication for frames. Existing SNEX vector operations cover several math nodes, but vabs and vclip exposure and vsqrt semantics need checking.

<!-- end implementation reflection -->


## P1.1 - Support compile-time selection and dependent member calls

### Implementation reflection

#### Discoveries

- Member calls can resolve dependent operations during parsing. Selecting the branch there avoids invalid specializations at O0. Fixed span size and parameter list count share a constant integer inliner.

#### Friction

- The new method documentation triggered a missing-description assertion until the embedded SNEX resource was regenerated with the existing Debug Hizywizard and checked.

<!-- end implementation reflection -->

- archive: Implemented optimization-independent if constexpr, optional dependent .template calls and compile-time parameter list and span sizes using TDD with eight new SNEX fixtures. At O0 only index 6 emitted the guarded assignment; indices 7 and 8 emitted Noop. The inverted guard produced a compile-time bounds error. All 482 file tests and 43 graph foundation tests passed. All six positive fixtures passed on interpreter and MIR with and without optimizations. Maintainer acceptance remains pending.

- accepted: Support compile-time selection and dependent member calls

### Interview decisions

- Use TDD with handwritten SNEX files in `tools/snex_playground/test_files/template/`. Support optional `.template` without breaking existing member calls. Select `if constexpr` branches before dependent resolution, independently of optimization. Include the maintainer's fixed-span bounds case.

### Acceptance

- Exercise nested selection, dynamic-condition rejection, dependent list calls and compile-time `parameter::list::getNumParameters()` including empty slots. Check `span<int, 7>` indices 6, 7 and 8: only 6 emits the guarded assignment at O0. Selecting the invalid write must still diagnose it.
- Run positive fixtures on interpreter and MIR with and without optimizations. Retain the file suite and graph foundation regressions. This compiler checkpoint does not verify a node.
