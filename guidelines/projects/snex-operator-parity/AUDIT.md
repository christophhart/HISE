# A - Operator parity audit

Static inspection, not a runtime test report. Paths below are relative to hi_snex unless noted. The original 10000.0 / 20000 failure is reported in the proposal on both backends at O0 and O3. Test the following paths independently in B before changing them.

## Grammar boundary

- `snex_parser/snex_jit_BlockParser.cpp:877-983` parses right-nested `?:` above left folds for `||`, `&&`, equality, relational, additive and multiplicative operators (loose to tight). No ordinary precedence defect apparent. Test chained subtraction, division then multiplication, mixed comparisons and nested conditionals.
- `:987-1126,1485`: grouping and ordinary casts, unary `+ - !`, restricted prefix increments, member/subscript/call chains and postfix increments. Test template casts separately: the template path recurses into a full expression rather than a term. Check the template closing `>` guard and negative literals.
- `snex_jit_FunctionParser.cpp:362` parses one assignment statement (`= += -= *= /= %=`), not chained assignments. Bitwise and shift expressions have no grammar levels. Do not introduce these language features in C or E.

## Conversion paths

- `snex_jit/snex_jit_OperationsBase.cpp:226`: `checkAndSetType` takes the last non-complex child when no expected type is supplied, then threads each `setTypeForChild` result into the next conversion. The latter handles dynamic variables, constexpr storage, complex cast validity and implicit casts. Do not rank complex types as scalars.
- All active calls: `snex_jit_OperationsOperators.cpp:185` assignment uses target child 1 (also for compound operations); `:307` logical binary forces integer; `:320` ordinary binary infers from operands; `snex_jit_OperationsBranching.cpp:233` ternary skips the condition. Direct child conversion also handles returns (`OperationsBranching:175`), selected function arguments (`OperationsFunction:1031`), assignment (`OperationsOperators:171`) and vector scalar (`:359`).
- Binary type initially follows child 0 (`snex_jit_OperationsOperators.h:70`). Auto deduction can take a fixed RHS type during data allocation before type checking (`OperationsOperators.cpp:49-110`). Test `auto a = 1 + x` and the reverse with fractional double x. Avoid applying destination type to nested integer division. Test compound assignment with `int i = 3; i *= 0.5;` (expected 1).
- Compare (`OperationsOperators.cpp:612`) casts right to left and always warns about int. Check `1 < 1.5` and its reverse. Logical not rejects non-integers, and logical binary truncates instead of testing nonzero. Check fractional, negative and non-unit truth, short circuit side effects and invalid RHS diagnostics. Increment restricts operands to integer (`:385`); explicit casts have a separate path (`:261`).
- Comparison and logical results have no distinct bool storage ID (`../hi_dsp_library/snex_basics/snex_Types.h:168`, `snex_TypeHelpers.cpp:31`). `auto b = x < 1; b = 2; return b;` in an int function must return 1 in C++. A 0/1 result check alone cannot establish type parity. Resolve the semantic type boundary before designing the type oracle.
- Float array operations can be rewritten before scalar checking. VectorOp coerces scalar to float. Native `../hi_dsp_library/snex_basics/snex_ArrayTypes.h:169,328` requires the exact span scalar type, unlike `dyn<float>::operator*=(float)` at 617. Pair positive float and negative double span probes with a positive dyn probe. Check index casts, user overload selection and reference returns independently of numeric ranking.

## Evaluation paths

- `snex_jit/snex_jit_OptimizationPasses.cpp:76,410`: VOps arithmetic computes in double and stores the left type, comparisons use double, logical operations use int. Folding can run before symbol resolution. Probe constants, constexpr references and runtime values separately, including `16777216.0f == 16777217` and `1 / 2 * 3.0`. Check negation, reciprocal rewriting and operand swaps against unoptimized results.
- `snex_interpreter/snex_InterpreterOperators.cpp:5` selects a typed function; `snex_InterpreterDataExpressions.cpp:139` selects assignment by value type. `snex_mir/snex_MirInstructions.cpp:258` selects binary instruction and register from child 0. Verify inserted conversions on both paths rather than patching one backend.
- G: `/tmp/b65.mmhdtw/` is absent here. Graph DSL HISTORY records the passing workaround `Half<20000.0>`, not the original integer divisor. Recreate the integer case; do not count that earlier render as verification.
