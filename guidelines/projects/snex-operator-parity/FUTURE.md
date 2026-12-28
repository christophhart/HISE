# Outstanding work - snex-operator-parity

### Initialization review (historical, superseded by PLAN.md)

The original proposal below was split into A-G. The execution contract in PLAN.md resolves the design questions, and VERIFICATION.md records the scope of the graph test.

- The proposal supplies no numbered phases, stable milestone IDs or agreed execution breakdown. The local scope is represented as one generated milestone; separate audit, implementation and verification milestones have not been established.
- Which C++ language version defines compatibility where standards differ?
- Should potentially lossy implicit conversions produce compiler warnings?
- The conversion policy for complex types, overloaded operators and SNEX-specific types remains unresolved. The shared type resolution mechanism is a suggestion, not an agreed implementation.

### Outstanding notes

The graph DSL project accepted B6.5 after native DLL comparisons using the double-divisor workaround. SNEX G verified the recreated integer-divisor case against host C++ without a deployed DLL or ScriptFX render. A deployed comparison of that corrected case remains unverified. The original temporary assets were absent at audit.

### Original proposal - Implement and verify C++-compatible SNEX expression semantics

### Audit expression semantics
- Check whether the parser implements C++ precedence and associativity for every supported operator, including interactions between arithmetic, unary, comparison, logical, bitwise, conditional and assignment operators. No precedence defect has been established yet.
- Identify the expression classes that rely on `Expression::checkAndSetType()` in `hi_snex/snex_jit/snex_jit_OperationsBase.cpp:226`.
- Examine whether implicit conversions are consistent across type checking, constant folding and runtime evaluation.
- Identify existing SNEX tests and programs that depend on the incorrect promotion behavior.

### Correct type resolution and evaluation
- Replace the last-native-operand-wins behavior with C++-compatible conversion and expression-local type resolution.
- Address assignment, compound assignment, function arguments, return values, explicit numeric casts, comparisons, conditional expressions, unary operators, integral promotions, numeric literals and compile-time evaluation.
- Determine how complex types, overloaded operators and SNEX-specific types participate in conversion resolution.

### Regression verification
- Determine whether native C++ reference evaluation can be integrated directly into the SNEX regression test infrastructure.
- Compare expression types and values across the reference and SNEX execution configurations. Include operand permutations, nested expressions, mixed numeric types, explicit casts, integer division, precedence, associativity and constant folding.
- Use the existing B6.5 `Half<20000>` probe as an end-to-end DSP regression case.

### Acceptance

Evaluate equivalent expressions using native C++ as the independent reference, the SNEX interpreter at O0 and O3, and the SNEX JIT at O0 and O3. Both result values and expression types must match the C++ semantics.

### Original regression
```cpp
double calc(double input)
{
    return input / 20000;
}
```
With `input = 10000.0`, expect `0.5` in every configuration.

### Operand order
```cpp
double x = 0.5;
x + 1;   // 1.5
1 + x;   // 1.5
```

### Precedence and associativity
```cpp
2 + 3 * 4       // 14
(2 + 3) * 4     // 20
10 - 3 - 2      // 5
12 / 3 * 2      // 8
```

### Arithmetic conversions
```cpp
10000   / 20000     // 0
10000.0 / 20000     // 0.5
10000   / 20000.0   // 0.5
10000.0 / 20000.0   // 0.5
```

### Expression-local resolution
```cpp
double a = 1 / 2;         // 0.0
double b = 1 / 2.0;       // 0.5
double c = 1 / 2 * 3.0;   // 0.0
double d = 1 * 3.0 / 2;   // 1.5
```
