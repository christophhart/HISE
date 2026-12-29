# Retrospectives - snex-operator-parity

## 2026-12-28 - Completed

### Closure assessment

The project met the North Star for the supported expressions and execution configurations verified. SNEX now resolves mixed arithmetic independently of operand order and preserves integer division before destination conversion. The original `10000.0 / 20000` regression produces `0.5` rather than `0.0`. Exported native equivalence was checked against host C++ calculations, not demonstrated through deployment of the corrected integer-divisor graph.

The maintainer explicitly accepted A-G, including G's narrower native comparison. This is recorded acceptance, not an inference from passing tests. SNEX implemented the correction; `snex-graph-dsl` B6.5 was its consumer. (`HISTORY.md`, A-G; `VERIFICATION.md`.)

### SNEX expressions before and after

With `double frequency = 10000.0;` and `double x = 0.5;`:

| Expression | Before | Now (C++17) |
| --- | --- | --- |
| `frequency / 20000` | `0.0` | `0.5` |
| `x + 1` | `1.0` | `1.5` |
| `1 + x` | `1.5` | `1.5` |
| `1 < x + 1.0` | `false` | `true` |
| `(true ? 1 : 0.5) / 2` at O3 | `0` | `0.5` |

Arithmetic used to take the right operand's type, while comparisons converted the right operand to the left operand's type. Both now convert to a common type first. At O3, the unused `0.5` branch still makes the conditional result a `double`, so division by `2` preserves the fraction.

```cpp
int samples = 3;
samples *= 0.5;  // Before: 0. Now: 1.
```

Previously SNEX converted `0.5` to `int` before multiplying. It now computes `3 * 0.5` and converts `1.5` to `int` only when storing the result. Conversely, `double ratio = 1 / 2;` still gives `0.0`: both operands are integers. Use `1 / 2.0` for `0.5`.

The compiler also catches invalid whole-span operations before native export:

```cpp
span<float, 4> data = { 1.0f };
data *= 0.5;     // Previously accepted by SNEX, now rejected like native C++.
data *= 0.5f;    // Valid: the scalar matches the span's element type.
data[0] *= 0.5;  // Also valid: this updates one float, not the whole span.
```

### Architecture and proposal disposition

The original proposal correctly located the defect in shared type checking rather than graph generation. The suggested shared resolver was adopted in part: `TypeInfo::commonNumericType()` supplies `double > float > int`, while individual operators retain responsibility for legality, conversions and overload selection. This avoids applying scalar promotion to native span overloads that require an exact element type. (`hi_snex/snex_core/snex_jit_TypeInfo.cpp:251`; `hi_snex/snex_jit/snex_jit_OperationsBase.cpp:226`; `hi_snex/snex_jit/snex_jit_OperationsOperators.cpp:365-383`; `hi_dsp_library/snex_basics/snex_ArrayTypes.h:169-229`.)

The contract settled on C++17, frozen native overloads and preservation of applicable conversion warnings. The audit found no ordinary precedence defect; the apparent ternary problem required earlier type deduction, not a grammar rewrite. Bitwise operators, shifts and chained assignments remain outside supported syntax despite broader milestone wording. The proposal's general resolver and new language features were not delivered as such. (`PLAN.md`, execution contract; `SPEC.md`, refinements; `AUDIT.md`; `HISTORY.md`, C and E.)

Boolean `auto` deduction is an intentional exception to native acceptance. SNEX diagnoses it and recommends explicit `int` rather than silently losing the distinction between bool and int. Parser-time detection avoids introducing a runtime bool type. (`hi_snex/snex_parser/snex_jit_BlockParser.cpp:882-909`; `hi_snex/snex_parser/snex_jit_FunctionParser.cpp:199`; `HISTORY.md`, E.)

### Implementation obstacles and lessons

- Correcting ordinary type checking alone would have been too late. Local deduction and early folding also need the common type. All 12 ternary mutation witnesses initially failed despite correct returned values; 48 arithmetic cases failed before correction. Testing inferred types separately from initial values was essential. (`HISTORY.md`, C-D; `hi_snex/unit_test/snex_OperatorParityTests.cpp`.)
- Backend-specific evaluation still mattered. The interpreter evaluates the compound RHS before locating the target; MIR needs a promoted temporary. Lazy logical evaluation initially left an unreachable call in O0 realtime dependency analysis, requiring literal short circuits to be handled before dependency collection. (`hi_snex/snex_interpreter/snex_InterpreterDataExpressions.cpp:173`; `hi_snex/snex_mir/snex_MirInstructions.cpp:450`; `hi_snex/snex_parser/snex_jit_BlockParser.cpp:927-957`.)
- O3 discarded the unselected ternary arm's contribution to the result type and changed division results through rounded reciprocals. Folding now preserves conditional types and restricts reciprocal substitution. Exact comparisons exposed differences that approximate checks could have hidden. (`hi_snex/snex_jit/snex_jit_OptimizationPasses.cpp:200-210,436,1058-1080`; `HISTORY.md`, F.)
- A separate AArch64 nested-loop crash reproduced against pre-project SNEX. Inlining removed the last call but left x30 in use. MIR now checks the used-register bitmap before omitting the leaf frame. This was a baseline backend defect, not evidence of a promotion regression. (`VERIFICATION.md`; `hi_snex/snex_mir/src/mir-gen-aarch64.c:1032`.)

### Verification and remaining boundaries

`VERIFICATION.md` records four successful Debug macOS arm64 runs of 1262 cases each. The focused suite independently selects four modes and uses reassignment of `16777217.75` to distinguish inferred numeric types. Rejection cases generally verify SNEX diagnostics rather than compiling invalid native translation units. No Windows run is documented. The results do not establish exhaustive grammar coverage, cross-platform floating-point equivalence or an ABI guarantee. No specific legacy program dependent on the old arithmetic was identified; external compatibility impact remains unknown. (`hi_snex/unit_test/snex_OperatorParityTests.cpp`; `HISTORY.md`, B and G.)

The original temporary DSP assets were absent at audit. G recreated `Half<20000>` using emitted cable code and compared control values and stereo `math.mul` samples with native calculations in all four modes. The maintainer accepted this without a ScriptFX render or deployed DLL. (`AUDIT.md`; `hi_snex/unit_test/snex_GraphFoundationTests.cpp:950-1000`; `HISTORY.md`, G.)

Separately, `snex-graph-dsl` accepted B6.5 after 21/21 scaling fixtures and 42 exact comparisons against a matching rebuilt DLL using the double-divisor workaround. `hise-cli-sample-accurate-sequence` M5 supplied deterministic replay; the graph project owned scaling evidence and DLL identity. That handover is complete. A deployed comparison using the corrected integer divisor remains unverified, with no established sibling commitment to repeat it. (`guidelines/projects/snex-graph-dsl/HISTORY.md:49-53`; `guidelines/projects/hise-cli-sample-accurate-sequence/HISTORY.md:75` and `POSTMORTEM.md:61`.)

### Knowledge transfer

The SNEX compiler maintainers should carry the deduction, folding and boolean exception rationale from this project's `HISTORY.md` into `guidelines/projects/snex-operator-parity/SPEC.md`. The SNEX MIR maintainers should preserve the x30 guard and nested-loop regression recipe from G in `guidelines/projects/snex-operator-parity/VERIFICATION.md` as a vendored-MIR update check. Coordinated extensions for useful native-rejected constructs remain deferred; no particular extension is approved.

### Possible follow-ups

- Preserve the AArch64 x30 guard during vendored MIR updates and run `tools/snex_playground/test_files/stress_tests/nested_loops_calls.h` against its expected 256 calls and sum of 32640.
- If deployed integer-divisor equivalence is needed, use the graph DSL project's established DLL identity and deterministic replay procedure with the corrected `Half<20000>` case; keep this distinct from accepted G and B6.5 evidence.
- Consider exact-element span scalar restrictions as a candidate for a separate, coordinated native and SNEX extension, retaining current rejection behavior unless both sides change.
