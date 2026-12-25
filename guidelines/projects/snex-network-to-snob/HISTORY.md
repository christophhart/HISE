# History - snex-network-to-snob

### Source-reported history

- Portable MIR transport retirement is implemented, not a D prerequisite to schedule. Historical portable and v8 tests do not establish v9 interchange.
- D and E are umbrella labels. D0 is the current priority; numbered D phases are coverage groups rather than a sequence of unchecked work to replay. E carries the handwritten fixture into a separate generated proof.
- Migration evidence, not execution dependencies: [network plan](../../../hi_snex/development_plans/migration_payload/SCRIPTNODE_NETWORK_TO_SNOB_PLAN.md), [roadmap](../../../hi_snex/development_plans/migration_payload/SNEX_META_PLAN.md), [architecture](../../../hi_snex/development_plans/migration/ARCHITECTURE.md), [inventory](../../../hi_snex/development_plans/migration/INVENTORY.md) and [claim checks](../../../hi_snex/development_plans/migration/CLAIM_RESEARCH.md), especially Q2, Q3 and Q7.

## D0 - Prove handwritten network execution and standalone deployment

D0.1 established narrower compiler and wrapper behavior, not a matched gain/tanh/gain deployment result.

- archive: Created tools/snex_compiler/graph_tests/DriveVolume.snex and handwritten/DriveVolume.snex using native core::gain, math::tanh and core::gain with constructor-bound controls. Drive ranges from -24 to +24 dB (default +6), Volume from -24 to 0 dB (default -6), with 10 ms smoothing. Reference XML structure and connections were verified.

## D0.1 - Establish inherited chains, constructor bindings and resolved callback discovery

- Earlier Windows x64 Debug CLI O3 probes ran serial/nested chains, `get<I>()`, named setters, mixed native/SNEX children and basic `wrap::fix` and `wrap::frame` with a temporary `parameter::empty` stub. Ordinary derived lookup worked; template lookup failed even with a plain base, and `NV` failed in bases but worked in members. D0.1 superseded those failures, missing registration and text-based discovery.
- Under `tools/snex_playground/test_files/inheritance/`, `template_base_methods.h` covers two specializations; `template_native_chain.h` and `template_native_chain_block.h` use real `<parameter>` and `parameter::empty` with add/mul children. `template_plain_parameter.h` binds a native child in a template constructor and keeps two instances' targets separate across frames. `template_root_constructor.h` covers stack construction and distinct specializations.
- The suite covers ordinary, fixed and dependent bases, inherited `get<I>()` and `setParameter<P>()`, implicit/explicit receivers and named writes via child references. `template_parameter_list.h` exercises two controls on distinct add children in add/mul/add frames. Direct `list.call<P>()`, invalid indices and the frame fixture reportedly passed on both backends.
- `native-root-lifetime` covers partial failure, shared roots and replay. `Channel wrappers: inherited native chain` in `hi_snex/unit_test/snex_jit_SnexComplexTests.cpp` exercises a bound setter and stereo frames on MIR and interpreter. Reset override coverage was also reported.
- `test_wrapped_inherited_chain` in `tools/snex_compiler/test_cli_additions.py` uses O3 `--wrap-node` with and without `--poly`. Its empty derived body inherits one `math::add<NV>` child with `parameter::empty`.
- The checkpoint reports macOS Debug 989 playground, 9 focused CLI and 50 LSP passes. These are historical reports, not migration reruns.

## M4 - E: Validate network eligibility and generate wrapped SNEX

The existing JIT `wrap::node` alias is not the desired implementation. `hi_dsp_library/dsl/dsl_Compiler.cpp` can yield a network, but its longer path still reports missing SNEX generation. Neither establishes a completed exporter.

## D.library-parity - Independently verify and extend DSP library parity

The old split probe used the same serial inliner as chain and returned 0.125 instead of the expected parallel 0.25. This discrepancy is independent of inheritance progress.


## M2 - D: Verify effective wrapped callbacks and properties

- archive: Fixed parameter validation in snex_jit_SourceAnalysis.cpp to discover inherited setters through declaration-only specialization. Added regression/inherited_parameter_callback.h; reproduced the missing setter on the interpreter before the fix and passed on interpreter and MIR afterward. Invalid setter signatures remain rejected. Updated compiler README and runtime documentation.
