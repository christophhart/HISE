# History - snex-mir-instance-pointers

### Source-reported history

- The existing JIT embeds data pointers in generated code, requiring recompilation of multiple instances of the same SNOB. The proposed I Phases 0-6 cover S9 production A, delegated directly by `snex`. No shared-program implementation or acceptance is claimed.
- Source: `hi_snex/development_plans/migration/drafts/snex-mir-instance-pointers.md`. Repository paths in the plan are under `hi_snex/` unless qualified.
- Provenance and ownership context, not gates: [I](../../../hi_snex/development_plans/migration_payload/MIR_INSTANCE_POINTER_PLAN.md), [S9](../../../hi_snex/development_plans/migration_payload/SNOB_PROJECT_NODE_INTEGRATION_PLAN.md), [ownership](../../../hi_snex/development_plans/migration/ARCHITECTURE.md), [inventory](../../../hi_snex/development_plans/migration/INVENTORY.md) and [Q3/Q7](../../../hi_snex/development_plans/migration/CLAIM_RESEARCH.md).

## M0 - Establish the baseline and find every caller

### Implementation reflection

#### Discoveries

- SNEX O0 retains generated calls but MIR can still inline them. The forwarding test exceeds the bundled 200-instruction limit in both callees.

#### Deviations

- Replaced private StretchPlayer with public InstanceEcho by agreement. Its independent sample oracle caught a pre-existing 37/53 delay discrepancy, so the baseline uses equal delay lengths and distinct levels.

#### Follow-ups

- Investigate the 37/53 template specialization discrepancy separately. M1 must migrate the new Release benchmark lookups too.

<!-- end implementation reflection -->

- Pre-implementation reference: `snex_fft` merge `5dcd88148` includes C5 and `snex-compile-performance`. [Windows x64 Release verification](../../../tools/snex_compiler/compile_baseline.md#windows-x64-release-merge-verification) passed 1275 cases per interpreter/JIT and O0/O3 combination (5100 total), 310 compiler invocations per executable and 31 byte-identical final SNOB pairs. Routed8x8 CLI median fell from 18938.4 to 789.4 ms. This did not measure Windows reload, shared execution or plugin startup. M0 remains open.
- `snex-runtime-targets#M8` and the generated network proof cover placement binding and independent loads, not two instances sharing one executable. The current reader is v10 only; earlier v8/v9 evidence is historical.
- S9:7-20 reports 960 playground and 41 CLI cases, including source-free multi-node parameter dispatch, not shared execution. Its Windows x64 O3 v8 StretchPlayer Release median was 278.39 ms across seven fresh processes after one warmup, before compiler cleanup. Neither v8 exchange nor portable MIR retirement establishes v9 parity.
- Q7: `snex_cli/snex_Scenarios.cpp` rebinds callbacks and manages adapter lifetimes. `snex_core/snex_jit_JitCompiledFunctionClass.cpp:63-71` restores bytes at fixed addresses with roots inactive, then reconstructs them. `tools/snex_compiler/test_cli_additions.py` checks fresh globals. This exceeds DSP reset but does not prove concurrency.
- The reported Windows smoke and 18 sweep renders are separate from `testHardcodedCallableReset` in `unit_test/snex_jit_SnexComplexTests.cpp:90-169`, which covers binding reset and nested dispatch. Record focused results on the implementation baseline rather than inferring shared isolation from this test.


## M1 - Forward a hidden root pointer without sharing

### Implementation reflection

#### Discoveries

- MIR includes complex return blocks in nargs before the hidden root. The non-inlined test caught incorrect prefix indexing. Runtime-target tests now require distinct non-null receivers on all backends.
- Windows M0 already differed from Mac DriveVolume at 24 of 4098 samples by one LSB each. Retained exact platform hashes for M5 without changing fixtures or tolerances.

#### Follow-ups

- Windows x64 gate remains open. Use the M0 archive for source-free replay; check public float process(float) in the raw compiler since CLI node callbacks reserve process.

#### Friction

- Windows CDB exceeded 15 minutes; documented --no-cdb completed the full suite.

<!-- end implementation reflection -->


## M2 - Move globals into aligned instance storage

### Implementation reflection

#### Discoveries

- Empty roots need unique addresses and at least one reported storage byte for interpreter borrowing even when their logical size is zero.
- The layout distinguished A::n, B::n and A_n, but constructor scheduling and initial-state capture still used leaf IDs. Preserved qualified IDs and tested a namespaced constructor in JIT and SNOB.

<!-- end implementation reflection -->


## M3 - Separate immutable programs from live collections and prove isolation

### Implementation reflection

#### Discoveries

- Shared connection code and distinct roots supported two placements on one cable, with independent synchronous delivery and survival after the original session was released.

#### Friction

- Playground backend overrides selected the interpreter in explicit sibling tests. Selecting MIR explicitly kept the tests on the intended backend without enabling interpreter instantiation.

<!-- end implementation reflection -->


## M4 - Exclude active host receivers

### Implementation reflection

#### Discoveries

- The registration list includes callbacks removed by NoDebugCalls. Eligibility must use the surviving import and emitted pointer, not registration alone. SNOB callable clear previously removed only the callback list, retaining the loaded runtime.

<!-- end implementation reflection -->


## M5 - Measure before reuse

### Implementation reflection

#### Discoveries

- InstanceEcho retained 12.73 MB RSS at 16 siblings vs 33.21 MB at 16 independent loads. MIR code holders used 2816 bytes and reserved 16384 per program. The measured 827.63x ratio omits artifact validation on the explicit path; M6 needs separate hit timing.

#### Follow-ups

- Use --windows-m0 to require the exact known Windows DriveVolume hash while retaining strict default Apple archive replay. The Apple render was rejected by the Windows-only mode as expected.
- Windows first loads differed by 5.01% and 6.70% between identical paths. Rotate benchmark modes at M6. A Windows M0 Release comparison is still needed for a historical timing claim.

<!-- end implementation reflection -->


## M6 - Reuse only eligible live programs

### Implementation reflection

#### Discoveries

- Automatic hits cost 0.934 ms vs 0.0163 ms explicit construction on InstanceEcho. Validation and per-load setup remain in the automatic path. Balanced mode orders gave a cold spread below 0.4% on Apple Silicon only.

#### Follow-ups

- The Windows M5 mode spread does not establish a regression. If historical parity is required, compare Windows M0 and M6 Release on the same host; the saved M0 Debug executable is unsuitable.

<!-- end implementation reflection -->
