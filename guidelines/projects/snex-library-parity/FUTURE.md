# Outstanding work - snex-library-parity

### Planning boundaries

- This split covers the library side of `snex-network-to-snob` D.parity.1, D.parity.2 and D.library-parity. Confirm consolidation before changing ownership or dependencies. The existing D.library-parity dependency on M4.1 conflicts with library-first sequencing.
- Confirm the proposed working branch `snex-exporter-refinements`, permanent `reference/` destination and intermediate merge for `snex_fft` separately. No merge is part of verification.
- `snex-scriptnode-metadata` owns qualified descriptions. C4.1 remains paused; the proposed prerequisite is `independent-parity`. M4.1 remains downstream. The exporter owns removal of all nine synthetic implementations, generated three-way comparisons and generic eligibility. The DSL owns authoring with the same types. See [exporter research](../snex-network-to-snob/reference/m4-1-research.md).

### Evidence required for P1 through P7

- Compare ordinary handwritten SNEX using reusable types with native C++ under the same inputs and lifecycle. No exporter, DSL or generated substitute may supply node behaviour or expected results. Registration, API presence and compilation are not evidence of equivalent behaviour.
- Apply P0 criteria to every assigned configuration, including combinations across families. Retain executable regressions and link results to the inventory. Document native template mappings, public usage and qualified facts for metadata consumers. Close each family only with Verified results or explicit maintainer-approved architectural exclusions.

## P1.2 - Load builtin SNEX source libraries

- Reuse the source-library namespace linker. Resolve resource packaging and coexistence with native declarations without adding node-specific compiler paths.

### Acceptance

- Load a builtin source type from ordinary handwritten SNEX without exporter, DSL or a user-supplied library file. Test namespace coexistence, duplicate or missing declarations and source-type inventory discovery. Distinguish discoverability from behavioural evidence.

## P1.3 - Verify dual-compiled faders::linear

- Compile the same common-subset mode source as C++ and builtin SNEX. Keep the original native implementation independent as the reference.

### Acceptance

- Compare linear mode results for 2..8 slots at endpoints and intermediate inputs against the original native algorithm. Apply the full execution matrix and check optimized versus unoptimized behaviour. Record the shared-source constraints and specialization evidence.

## P1.4 - Verify generic xfader with linear dispatch

- Resolve native template order, mode types, SNEX-owned parameter lists, dispatch and state lifetime. Evaluate shared declarations and `ConfigurationSignature` / `TargetBinding` against real signatures before introducing new machinery. Record the chosen binding pattern and its limits.

### Acceptance

- Implement ordinary generic `control::xfader<ParameterList, faders::linear>` and verify all seven linear configurations against native C++ using the complete P1 delivery, lifecycle, isolation, negative and backend criteria below. Retain these fixtures for the other modes.

## P1 - Prove reusable bindings with all nine xfader modes

- Add the other eight source modes and rerun all 63 configurations, including P1.4. This remains the prerequisite for P2, P4, P5 and P6.

### Acceptance

- Run handwritten `control::xfader<ParameterList, faders::linear>` and all eight other modes with 2..8 slots. Match ordered native deliveries for endpoints, intermediate and repeated inputs, empty slots and independently ranged fan-out. Reject invalid configurations.
- Verify prepare, reset and independent instances on interpreter, MIR and source-free SNOB reload. Publish a runnable example. Demonstrate that the comparison catches a deliberately wrong delivery, not just compilation failure.

- Confirm source-type inventory coverage and optimized versus unoptimized behaviour for the completed family. Link the full evidence to the inventory and publish the template mappings and binding limits.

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


## Intake - Unapproved

- P4: Maintainer suggested using vector math functions for block-based math node implementations. Callable signatures, operation coverage and native equivalence remain unchecked.
