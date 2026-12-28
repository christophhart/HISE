# History - snex-operator-parity

### Source-reported history

Source: `guidelines/proposals/snex-operator-cpp-parity.md`.

The external `snex-graph-dsl` B6.5 typed conversions and scaling verification passed 20 of 21 interpreted graph probes. The failing `Half<20000>` expression exposed the SNEX arithmetic bug independently of DSL template substitution. B6.5 is a direct consumer of the correction, not a local milestone.

## operator-parity - Implement and verify C++-compatible SNEX expression semantics

The reported root cause is `Expression::checkAndSetType()` in `hi_snex/snex_jit/snex_jit_OperationsBase.cpp:226`:

```cpp
for (int i = offset; i < getNumChildStatements(); i++)
{
    auto thisType = getChildStatement(i)->getTypeInfo();
    if (thisType.isComplexType())
        continue;

    exprType = thisType;
}
```

The last native operand determines the expression type, and both operands are subsequently cast to that type. Because this occurs during type checking, both execution backends are affected independently of optimization level.

For `input / 20000` with `double input = 10000.0`, the interpreter and JIT both returned `0.0` at O0 and O3 instead of the expected C++ result `0.5`. With `double x = 0.5`, SNEX returned `1.0` for `x + 1` but `1.5` for `1 + x`, whereas C++ expects `1.5` for both.


## A - Audit supported operators, precedence, conversion paths, overloads and checkAndSetType callers; inventory discrepancies

### Implementation reflection

#### Discoveries

- Native span scalar compound arithmetic uses a templated operand and an exact element-type check, not an implicitly converting scalar parameter. Mismatched scalar types fall through to the span-to-span implementation, explaining why ordinary numeric conversion rules cannot determine overload acceptance.
- Comparison results map to int throughout SNEX. Auto reassignment makes the missing C++ bool distinction observable; settle semantic representation before B's type oracle.

#### Follow-ups

- Original /tmp/b65.mmhdtw assets absent. G needs a recreated integer divisor case; graph DSL acceptance used a double divisor.

<!-- end implementation reflection -->


## C - Verify precedence and associativity across supported operators and correct confirmed parser discrepancies

### Implementation reflection

#### Discoveries

- Ternary return values passed but all 12 ternary mutation witnesses failed before providing the common branch type at parser-time deduction.

<!-- end implementation reflection -->


## D - Resolve numeric literals, unary promotions and binary arithmetic locally before destination conversion; preserve integer division

### Implementation reflection

#### Discoveries

- 48 distinct expression/backend/optimization cases failed before the numeric fix. Parser-time deduction, pre-symbol folding and ordinary type checking all need the same common type.

<!-- end implementation reflection -->


## E - Align assignments, arguments, returns, casts, comparisons, conditionals, logical and bitwise operations, shifts and SNEX-specific overloads

### Implementation reflection

#### Discoveries

- Local auto deduction runs before type checking. Diagnosing boolean initializers there avoids adding a runtime bool type. Mixed compound updates can use the existing typed interpreter arithmetic and store, but MIR needs an explicit promoted temporary.

#### Friction

- Lazy logical lowering initially retained a dead call in the O0 realtime dependency graph. Handling literal short circuits before dependency collection restored the realtime safety test.

<!-- end implementation reflection -->


## F - Verify and correct constant folding, compile-time evaluation and optimizer behavior across both backends

### Implementation reflection

#### Discoveries

- O3 alone lost the unselected ternary arm's conversion type and rewrote division by three using rounded reciprocals. Exact comparisons reproduced both defects on both backends.

<!-- end implementation reflection -->


## G - Run regression suites, reconcile changed expectations and verify the B6.5 Half<20000> DSP case against native C++

### Implementation reflection

#### Discoveries

- Inlining removed the last call but left x30 allocated as a temporary. Guarding MIR's AArch64 leaf frame omission with the used-register bitmap fixed the baseline nested-loop crash. Retain the guard when updating vendored MIR.

#### Deviations

- Recreated B6.5 in the playground using emitted cable code and native math.mul stereo samples. This verifies the integer divisor without a deployed DLL or ScriptFX render.

<!-- end implementation reflection -->
