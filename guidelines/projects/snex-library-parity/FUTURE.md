# Outstanding work - snex-library-parity

### Planning boundaries

- This split covers the library side of `snex-network-to-snob` D.parity.1, D.parity.2 and D.library-parity. Confirm consolidation before changing ownership or dependencies. The existing D.library-parity dependency on M4.1 conflicts with library-first sequencing.
- Confirm the proposed working branch `snex-exporter-refinements`, permanent `reference/` destination and intermediate merge for `snex_fft` separately. No merge is part of verification.
- `snex-scriptnode-metadata` owns qualified descriptions. C4.1 remains paused; the proposed prerequisite is `independent-parity`. M4.1 remains downstream. The exporter owns removal of all nine synthetic implementations, generated three-way comparisons and generic eligibility. The DSL owns authoring with the same types. See [exporter research](../snex-network-to-snob/reference/m4-1-research.md).

### Evidence required for P1 through P7

- Compare ordinary handwritten SNEX using reusable types with native C++ under the same inputs and lifecycle. No exporter, DSL or generated substitute may supply node behaviour or expected results. Registration, API presence and compilation are not evidence of equivalent behaviour.
- Apply P0 criteria to every assigned configuration, including combinations across families. Retain executable regressions and link results to the inventory. Document native template mappings, public usage and qualified facts for metadata consumers. Close each family only with Verified results or explicit maintainer-approved architectural exclusions.

## P0 - Reconcile the native inventory and define parity evidence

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

## P1 - Prove reusable bindings with all nine xfader modes

- Resolve native template order, mode types, SNEX-owned parameter lists, dispatch and state lifetime. Evaluate shared declarations and `ConfigurationSignature` / `TargetBinding` against real signatures before introducing new machinery. Record the chosen binding pattern and its limits.

### Acceptance

- Run handwritten `control::xfader<ParameterList, faders::linear>` and all eight other modes with 2..8 slots. Match ordered native deliveries for endpoints, intermediate and repeated inputs, empty slots and independently ranged fan-out. Reject invalid configurations.
- Verify prepare, reset and independent instances on interpreter, MIR and source-free SNOB reload. Publish a runnable example. Demonstrate that the comparison catches a deliberately wrong delivery, not just compilation failure.

## P2 - Verify library replacements for the nine synthetic controls

- Retain P1 and add reusable `converter`, `pma`, `pma_unscaled`, `minmax`, `minmax2norm`, `normaliser`, `unscaler` and `cable_expr`. Allow authored expressions without requiring consumers to implement state, lifecycle or dispatch.

### Acceptance

- All nine match native values, counts, order, scaling, initialization, prepare/reset and applicable voice and instance isolation on interpreter, MIR and source-free reload.
- Exercise all converter modes before first input and after rate changes, plus PMA and range `multi_parameter` pending delivery and per-voice state. Record the reusable bindings the exporter must adopt; generated migration is not the proof.

## P3 - Complete the remaining controls and routing nodes

- Implement or correct every remaining control and routing entry, including review of the custom global cable against its native contract.

### Acceptance

- Demonstrate native connection, disconnection, fan-out, slot identity, delivery timing and scaling where applicable. Verify shared routing state and isolation across voices and instances according to native behaviour, including reset and teardown.

## P4 - Verify and repair existing DSP bindings

- Cover the already registered DSP configurations, including the audit's ten suspect mono implementations and twenty unresolved modulation scales. Reconcile those findings with P0 rather than assuming defects or normalization.

### Acceptance

- Compare audio and modulation traces across supported channels, parameter defaults and ranges, block boundaries, prepare and reset. Exercise distinct interleaved voices and compare with native sharing or isolation, not just template arity.
- Resolve each suspect binding and output scale with evidence. Repair mismatches and retain regressions for the failing configurations.

## P5 - Supply missing DSP types and specialized configurations

- Implement absent DSP families and missing variants of partially registered types. Cover specialized template arguments, external data and resource access. P4 owns previously bound variants; P0 assigns ambiguous cases explicitly.

### Acceptance

- Every assigned native signature is constructible in handwritten SNEX with its applicable options. Exercise supported parameter, channel and voice combinations and invalid configurations against the native contract.
- Verify observable processing and state before and after resource binding, replacement, reset and release where supported. No consumer-specific resource or DSP implementation is required.

## P6 - Verify native wrapper specializations

- Reconcile existing and missing wrappers, their argument constraints and supported nesting. Reuse shared descriptors where sufficient.

### Acceptance

- Handwritten specializations match native child preparation, callback order, parameter forwarding and observable output. Exercise applicable changes to rate, block size, channels, voices and resource forwarding, including nested wrappers and invalid combinations.

## P7 - Verify containers and reusable compositions

- Decide per container whether existing reusable primitives preserve the native contract or a dedicated type is necessary. Implement missing semantics in the library, not the consumer.

### Acceptance

- Record and execute the handwritten form of every applicable container. Compare native processing order, routing, parameter propagation, child state and applicable channel, voice and resource behaviour, including nested compositions. Ingredient availability alone does not count.

## independent-parity - Enforce and sign off library-wide parity

- Reconcile the current native inventory with all family results. Run the independent suite from a documented starting point and publish the inventory revision, binding architecture, configuration mappings, criteria, evidence and exclusions.

### Acceptance

- Every applicable native node, wrapper and container supports its native options and template arguments in ordinary handwritten SNEX. Executable native-reference comparisons cover every applicable entry and the cross-family combinations defined in P0. No pending evidence, Missing or Defective cases remain.
- Every Inapplicable case has a documented architectural justification and maintainer agreement. Missing implementation is not an exclusion.
- Permanent automated checks fail for a new unaccounted native entry or variant, absent or failing evidence and unapproved exclusions. Demonstrate these failures and a clean run on the reconciled inventory.
- Hand off verified configurations and limitations to metadata, exporter and DSL owners. Report consumer migration separately; neither generated execution nor a branch merge can satisfy this gate.
