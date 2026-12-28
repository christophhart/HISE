# Standing requirements - snex-operator-parity

## Established requirements

- C++ semantics are the reference for all operators and numeric types supported by SNEX. Compatibility is comprehensive, not limited to the discovered division bug.
- The correction belongs in SNEX itself, not in `snex-graph-dsl` or its expression generation.
- Expression semantics must be consistent across the interpreter, JIT and native C++ export.
- C++ compatibility takes priority over preserving previously accepted arithmetic results that depend on incorrect promotion behavior.

## Proposed requirements (not approved)

### Expression semantics
- Follow C++ precedence and associativity for all supported operators.
- Apply the C++ usual arithmetic conversions before ordinary binary arithmetic, independently of operand order. For the existing signed numeric types, the common-type ranking is `double > float > int`.
- `int` with `int` remains `int`; `int` with `float` resolves to `float`; `int` with `double` and `float` with `double` resolve to `double`, in either operand order. Integer-only arithmetic retains integer semantics.
- Resolve each operation's result type before converting it to its enclosing expression or destination type. A destination type must not retroactively change subexpression arithmetic.
- Apply C++ conversion semantics to assignments and compound assignments, function arguments and returns, explicit casts, comparison operands and result types, conditional expressions, unary operators, integral promotions, numeric literals, constant folding and compile-time evaluation.
- Operator-specific conversion rules take precedence over generic numeric promotion.

### Possible implementation
The implementation shares numeric ranking through `TypeInfo::commonNumericType()`. Supported operators retain their own legality, conversion and overload rules. Native complex-type and overload behavior remains the reference; shifts are outside the existing grammar.


## Refinements - Contract updates

- Project: Freeze existing native C++ behavior, including SNEX-specific types and overloads, as the reference for acceptance, rejection, expression types and results. SNEX must reject constructs rejected by native C++ rather than changing native operators or adding features. Defer useful rejected constructs to a follow-up implementing them on both sides together. This supersedes the unresolved conversion policy for complex types and overloaded operators.

- Project: Explicitly stage milestone-attributable files as necessary and commit each completed milestone locally, leaving unrelated changes untouched. This supersedes the proposed staging-only delivery rule. No push or merge is authorized.
