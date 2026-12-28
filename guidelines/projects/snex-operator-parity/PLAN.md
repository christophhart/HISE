# snex-operator-parity

North Star: SNEX developers can rely on supported expressions to produce the same results as C++ across interpreted, JIT-compiled, and exported native code.

Align SNEX operator precedence, implicit conversions and arithmetic evaluation with C++ so interpreted, JIT-compiled and exported native code produce identical results for supported expressions.

## Execution contract

- Work on the `snex-operator-parity` branch in the main checkout. Proceed through A-G autonomously unless a design ambiguity, unrelated behavior change or tooling restriction requires maintainer input.
- Treat C++17 and the existing native export types as a frozen reference. Within supported syntax, match acceptance, rejection, expression types and defined results. Do not change native operators, add language features or preserve incompatible behavior behind a flag.
- Preserve existing conversion warnings where applicable to the corrected conversions. Exclude undefined behavior and document any floating-point tolerances.
- Record useful rejected constructs for a separate follow-up after parity, implemented on both sides together. For example, `span<float, 4> data; data *= 0.5;` must be rejected while `data *= 0.5f;` must compile.

## Milestones

- [ ] A - Audit supported operators, precedence, conversion paths, overloads and checkAndSetType callers; inventory discrepancies
  Interview: pending
- [ ] B - Build native C++ differential tests for acceptance, rejection, types and values against interpreter and JIT at O0 and O3
  Interview: pending
- [ ] C - Verify precedence and associativity across supported operators and correct confirmed parser discrepancies
  Interview: pending
- [ ] D - Resolve numeric literals, unary promotions and binary arithmetic locally before destination conversion; preserve integer division
  Interview: pending
- [ ] E - Align assignments, arguments, returns, casts, comparisons, conditionals, logical and bitwise operations, shifts and SNEX-specific overloads
  Interview: pending
- [ ] F - Verify and correct constant folding, compile-time evaluation and optimizer behavior across both backends
  Interview: pending
- [ ] G - Run regression suites, reconcile changed expectations and verify the B6.5 Half<20000> DSP case against native C++
  Interview: pending
