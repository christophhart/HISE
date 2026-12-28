> Original proposal - read-only historical reference.
> The actual implementation is subject to change. Consult PLAN.md and SPEC.md for current requirements.
> Do not update this snapshot during implementation. Compare it with HISTORY.md at completion.
> Original location for resolving relative links: guidelines/proposals/snex-operator-cpp-parity.md

# C++-Compatible Operator Precedence and Type Promotion in SNEX

Align SNEX operator precedence, implicit type conversions and arithmetic evaluation with C++ so that interpreted, JIT-compiled and exported native code produce identical results for supported expressions.

## Motivation

DSP verification of typed conversions and scaling in `snex-graph-dsl` (B6.5) exposed a fundamental type promotion bug in SNEX.

The interpreted graph verification passed 20 of 21 probes. The failing `Half<20000>` expression was traced to incorrect arithmetic evaluation, independently of DSL template substitution.

```cpp
double calc(double input)
{
    return input / 20000;
}
```

With `input = 10000.0`:

| Backend | O0 | O3 |
|---|---:|---:|
| SNEX JIT | 0.0 | 0.0 |
| SNEX Interpreter | 0.0 | 0.0 |
| Expected C++ | 0.5 | 0.5 |

The issue also makes arithmetic dependent on operand order:

```cpp
double x = 0.5;

x + 1;   // SNEX: 1.0, C++: 1.5
1 + x;   // SNEX: 1.5, C++: 1.5
```

This creates a potential discrepancy between SNEX expressions and their exported native C++ equivalents.

## Root cause

`hi_snex/snex_jit/snex_jit_OperationsBase.cpp:226`

In `Expression::checkAndSetType()`:

```cpp
for (int i = offset; i < getNumChildStatements(); i++)
{
    auto thisType = getChildStatement(i)->getTypeInfo();
    if (thisType.isComplexType())
        continue;

    exprType = thisType;
}
```

The last native operand determines the expression type. Both operands are subsequently cast to that type.

Because this happens during type checking, the bug affects both execution backends independently of optimization level.

## Design decisions

- C++ semantics are the reference for all operators and numeric types supported by SNEX.
- Compatibility should be comprehensive, rather than limited to the discovered division bug.
- The fix belongs in SNEX itself, not in the graph DSL or its expression generation.
- Expression semantics must be consistent across the interpreter, JIT and native C++ export.

## Semantic requirements

### Operator precedence and associativity

Expression parsing must follow C++ precedence and associativity rules for all supported operators.

```cpp
2 + 3 * 4       // 14
(2 + 3) * 4     // 20
10 - 3 - 2      // 5
12 / 3 * 2      // 8
```

This includes interactions between arithmetic, unary, comparison, logical, bitwise, conditional and assignment operators where supported.

No precedence defect has been established yet. The confirmed type promotion bug warrants a broader review of expression semantics.

### Arithmetic type promotion

Mixed numeric expressions must follow the C++ usual arithmetic conversions.

For ordinary binary arithmetic involving the existing signed numeric types, the common type follows:

```text
double > float > int
```

| Left operand | Right operand | Common type |
|---|---|---|
| `int` | `int` | `int` |
| `int` | `float` | `float` |
| `float` | `int` | `float` |
| `int` | `double` | `double` |
| `double` | `int` | `double` |
| `float` | `double` | `double` |
| `double` | `float` | `double` |

Conversion must occur before the operation, independently of operand order.

```cpp
10000   / 20000     // 0
10000.0 / 20000     // 0.5
10000   / 20000.0   // 0.5
10000.0 / 20000.0   // 0.5
```

Integer-only arithmetic must retain integer semantics.

### Expression-local type resolution

Each operation must determine its own result type before conversion to its enclosing expression or destination type.

```cpp
double a = 1 / 2;         // 0.0
double b = 1 / 2.0;       // 0.5
double c = 1 / 2 * 3.0;   // 0.0
double d = 1 * 3.0 / 2;   // 1.5
```

The destination type must not retroactively change the arithmetic performed by a subexpression.

### Implicit and explicit conversions

C++ compatibility extends beyond ordinary arithmetic to:

- Assignment and compound assignment.
- Function arguments and return values.
- Explicit numeric casts.
- Comparison operands and result types.
- Conditional expression type resolution.
- Unary operators and integral promotions.
- Numeric literal types.
- Constant folding and compile-time expression evaluation.

Operator-specific conversion rules must take precedence over any generic numeric promotion mechanism.

## Possible implementation

A shared type resolution mechanism could replace the current last-operand-wins behavior.

For each operation, it could determine:

- The required type of each operand.
- The conversions applied before evaluation.
- The resulting expression type.
- Whether the operand combination is legal.

This would allow arithmetic operators to share common conversion rules while retaining specialized behavior for assignments, comparisons, shifts and other operators.

Existing complex-type handling and overloaded operators require separate consideration. A simple numeric type ranking is not sufficient to implement complete C++ expression semantics.

## Verification

Native C++ provides an independent semantic reference for regression tests.

Equivalent expressions should be evaluated across:

- Native C++.
- SNEX interpreter at O0 and O3.
- SNEX JIT at O0 and O3.

Coverage should include operand permutations, nested expressions, mixed numeric types, explicit casts, integer division, precedence, associativity and constant folding.

Both result values and expression types matter. Matching numeric output alone can conceal incorrect type resolution that affects subsequent operations.

The B6.5 `Half<20000>` probe provides an existing end-to-end DSP regression case.

## Compatibility considerations

Correcting type promotion may change the behavior of existing SNEX programs that inadvertently depend on the current semantics.

The intended behavior is C++ compatibility, even where that changes previously accepted arithmetic results.

## Open questions

- Does the current SNEX parser implement C++ precedence and associativity correctly for every supported operator?
- Which expression classes currently rely on `Expression::checkAndSetType()`?
- Are implicit conversions applied consistently during type checking, constant folding and runtime evaluation?
- How should complex types, overloaded operators and SNEX-specific types participate in conversion resolution?
- Should potentially lossy implicit conversions produce compiler warnings?
- Which existing SNEX tests or programs depend on the incorrect promotion behavior?
- What C++ language version should define compatibility where conversion rules differ between standards?
- Can native C++ reference evaluation be integrated directly into the SNEX regression test infrastructure?

## Related work

B6.5 typed conversions and scaling verification is a direct consumer of this correction. Native DLL comparison remains outstanding, so the anticipated interpreted-versus-native discrepancy has not yet been measured directly.

The original DSP fixtures, rendered WAVs and comparison reports are retained in `/tmp/b65.mmhdtw/`.
