# History - snex-mir-instance-pointers

### Source-reported history

- The existing JIT embeds data pointers in generated code, requiring recompilation of multiple instances of the same SNOB. The proposed I Phases 0-6 cover S9 production A, delegated directly by `snex`. No shared-program implementation or acceptance is claimed.
- Source: `hi_snex/development_plans/migration/drafts/snex-mir-instance-pointers.md`. Repository paths in the plan are under `hi_snex/` unless qualified.
- Provenance and ownership context, not gates: [I](../../../hi_snex/development_plans/migration_payload/MIR_INSTANCE_POINTER_PLAN.md), [S9](../../../hi_snex/development_plans/migration_payload/SNOB_PROJECT_NODE_INTEGRATION_PLAN.md), [ownership](../../../hi_snex/development_plans/migration/ARCHITECTURE.md), [inventory](../../../hi_snex/development_plans/migration/INVENTORY.md) and [Q3/Q7](../../../hi_snex/development_plans/migration/CLAIM_RESEARCH.md).

## M0 - Establish the baseline and find every caller

- S9:7-20 reports 960 playground and 41 CLI cases, including source-free multi-node parameter dispatch, not shared execution. Its Windows x64 O3 v8 StretchPlayer Release median was 278.39 ms across seven fresh processes after one warmup, before compiler cleanup. Neither v8 exchange nor portable MIR retirement establishes v9 parity.
- Q7: `snex_cli/snex_Scenarios.cpp:15-53,61-71` rebinds callbacks and manages adapter lifetimes. `snex_core/snex_jit_JitCompiledFunctionClass.cpp:63-71` restores bytes at fixed addresses with roots inactive, then reconstructs them. `tools/snex_compiler/test_cli_additions.py:978` checks fresh globals. This exceeds DSP reset but does not prove concurrency.
- The reported Windows smoke and 18 sweep renders are separate from `testHardcodedCallableReset` in `unit_test/snex_jit_SnexComplexTests.cpp:90-169`, which covers binding reset and nested dispatch and has an unconfirmed result.
