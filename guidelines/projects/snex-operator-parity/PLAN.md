# snex-operator-parity

Project status: Completed

North Star: SNEX developers can rely on supported expressions to produce the same results as C++ across interpreted, JIT-compiled, and exported native code.

Align SNEX operator precedence, implicit conversions and arithmetic evaluation with C++ so interpreted, JIT-compiled and exported native code produce identical results for supported expressions.

## Execution contract

- Work on the `snex-operator-parity` branch in the main checkout. Proceed through A-G autonomously unless a design ambiguity, unrelated behavior change or tooling restriction requires maintainer input.
- Treat C++17 and the existing native export types as a frozen reference. Within supported syntax, match acceptance, rejection, expression types and defined results. Do not change native operators, add language features or preserve incompatible behavior behind a flag.
- Preserve existing conversion warnings where applicable to the corrected conversions. Exclude undefined behavior and document any floating-point tolerances.
- Record useful rejected constructs for a separate follow-up after parity, implemented on both sides together. For example, `span<float, 4> data; data *= 0.5;` must be rejected while `data *= 0.5f;` must compile.

- Boolean deduction exception: reject `auto` initializers that would deduce C++ bool rather than silently store int. Recommend explicit `int` for numeric storage. Local deduction happens in the parser, before folding; the existing value and runtime type IDs do not distinguish bool from int. Do not introduce a new runtime type for this.

## Stop and discuss

- Stop before introducing any static thread-local state, including in tests or temporary workarounds.
- Stop before changing a central API to pass a flag or equivalent mode through unrelated layers for a local exception (for example, `compileAndGetScope(bool retainOriginalOperators)`). Explain where the decision belongs and why it cannot be made there. Do not wait for three attempts.
- Stop for an ambiguous native contract, required native changes, a fundamental compiler redesign, unexplained regressions, verification dead ends, conflicting edits or permission limits.
- Stop after three materially different approaches fail on the same underlying issue, not after routine debugging iterations. Continue independent work only where unaffected.
- Do not weaken tests or omit failing cases. Document findings, deliver each completed milestone for staging and commit only its attributable changes locally. No push or merge.

## Milestones

- [x] A - Audit supported operators, precedence, conversion paths, overloads and checkAndSetType callers; inventory discrepancies
  Status: accepted
  Interview: pending
- [x] B - Build native C++ differential tests for acceptance, rejection, types and values against interpreter and JIT at O0 and O3
  Status: accepted
  Interview: pending
- [x] C - Verify precedence and associativity across supported operators and correct confirmed parser discrepancies
  Status: accepted
  Interview: pending
- [x] D - Resolve numeric literals, unary promotions and binary arithmetic locally before destination conversion; preserve integer division
  Status: accepted
  Interview: pending
- [x] E - Align assignments, arguments, returns, casts, comparisons, conditionals, logical and bitwise operations, shifts and SNEX-specific overloads
  Status: accepted
  Interview: pending
- [x] F - Verify and correct constant folding, compile-time evaluation and optimizer behavior across both backends
  Status: accepted
  Interview: pending
- [x] G - Run regression suites, reconcile changed expectations and verify the B6.5 Half<20000> DSP case against native C++
  Status: accepted
  Interview: pending
