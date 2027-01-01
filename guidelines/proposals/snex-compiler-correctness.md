# SNEX Compiler Correctness

Establish a permanent C++ playground system test suite that verifies SNEX execution against native C++ behaviour and independent expectations, exposing compiler defects caused by interactions between otherwise working language features.

## Motivation

Three compiler defects surfaced during development of higher-level SNEX features despite 1,285 passing playground tests.

| Defect | Discovery context | Observed behaviour |
|---|---|---|
| Template specialization contamination | `snex-mir-instance-pointers` M0 | `EchoLine<37>` and `EchoLine<53>` both behaved as 37-sample delays |
| Repeated range loop expansion | `snex-dsl-libraries` L5 | Combined inlining and loop optimization caused a duplicate MIR register declaration and compiler abort |
| Qualified root storage | Review of `snex-mir-instance-pointers` M2 constructor qualification | Interpreter execution failed to resolve namespaced object storage correctly |

The defects exposed gaps in interaction coverage rather than basic language feature coverage.

| Existing coverage | Missing dimension |
|---|---|
| Template classes | Multiple concrete specializations coexisting |
| Range-based loops | Repeated expansion under combined optimizations |
| Namespaces | Qualified construction and shared storage across backends |

Reusable DSP libraries, generated networks and shared runtime instances increasingly exercise these combinations.

## Existing corrective work

All three defects have been fixed locally on `snex_fft`.

| Defect | Root cause | Correction |
|---|---|---|
| Template specialization | Scope lookup selected the first matching specialization | Prefer the enclosing lexical scope |
| Repeated range loops | Unrolled reference assignments bypassed MIR register declaration tracking | Declare once and rebind on each expansion |
| Namespace storage | Namespace blocks allocated independent storage instead of following root ownership | Preserve qualified identity through construction and MIR storage borrowing |

Six regression fixtures were added under `tools/snex_playground/test_files/regression/`.

| Fixture | Expected result |
|---|---:|
| `template_member_specialisation.h` | 3753 |
| `template_echo_delay.h` | 3753 |
| `inline_repeated_range_loop.h` | 12 |
| `namespace_root_variables.h` | 33 |
| `namespace_root_constructor.h` | 7 |
| `namespace_root_identity.h` | 7335 |

Focused verification produced 48/48 matching results across playground and CLI interpreter execution, MIR O0 and O3, and reloaded SNOB O0 and O3.

Three shared-storage tests and three MIR forwarding tests also passed. Shared-storage coverage now includes nested namespaces and bidirectional mutations between MIR and the interpreter.

The full playground suite was not run. The fixes and fixtures remain uncommitted at the time of this discussion.

These findings are the motivating examples for broader system coverage, not evidence that the proposed system test infrastructure already exists.

## Design decisions

- Use the existing C++ playground infrastructure.
- Keep Python limited to the existing build launcher.
- Compile single-source fixtures both natively and through SNEX wherever the common language subset permits.
- Use native SNEX C++ types as the primary compiler parity reference.
- Supplement native parity with independent mathematical expectations.
- Organize fixtures into self-contained families with family-local `Tests.cpp` registration.
- Keep execution configuration independent of fixture source.
- Maintain separate regression and system test suites.
- Support individually selectable tests and tiered coverage.

## Single-source fixtures

The same source file should serve as both the native C++ implementation and the SNEX compiler input.

```text
Shared fixture
    |
    +-- Native C++ reference
    +-- Interpreter
    +-- MIR O0
    +-- MIR optimization combinations
    +-- MIR O3
    +-- Reloaded SNOB
```

This avoids maintaining two subtly different implementations of the same computation and directly tests SNEX's C++ compatibility.

For example, `templates/member_specialisation.h`:

```cpp
template <int N> struct Line
{
    span<float, N> data = { 0.0f };

    int size()
    {
        return data.size();
    }
};

struct Test
{
    Line<37> left;
    Line<53> right;

    int run(int input)
    {
        return left.size() * 100 + right.size();
    }
};
```

The native harness includes the fixture within an isolated namespace with access to native SNEX types. The SNEX runner loads the same file as source text and supplies the appropriate execution entry point.

Fixtures should contain no registration machinery, JUCE dependencies, backend-specific code or conditional compilation.

Ordinary globals and free functions must also be supported. Requiring every fixture to use a `Test` object would prevent coverage of important namespace and root storage behaviour.

## Reference semantics

### Native C++ parity

Use `snex::Types` implementations rather than standard library substitutes wherever SNEX provides a native counterpart.

For example:

```cpp
snex::Types::span<int, 4> data = { 5 };
```

The native SNEX span initializes all four elements to `5`. A corresponding `std::array` aggregate would initialize the remaining elements to zero.

Using a substitute would introduce incorrect expectations even before compiler execution is considered.

### Independent expectations

Native parity alone is insufficient. A defect shared by the native implementation and compiler could produce matching but incorrect results.

Likewise, the template specialization defect demonstrated that every execution backend can agree on the wrong answer.

A stereo delay fixture should therefore establish both:

- Compiled SNEX matches native C++ using `span<float, N>` and `index::wrapped<N>`.
- An input impulse produces its delayed output at the independently expected sample position.

**Backend agreement is evidence of parity, not proof of correctness.**

## Proposed file structure

```text
tools/snex_playground/
    test_files/
        regression/
    network_fixtures/

    system_tests/
        README.md

        templates/
            Tests.cpp
            member_specialisation.h
            nested_specialisation.h
            declaration_order.h
            template_methods.h

        storage/
            Tests.cpp
            namespace_roots.h
            nested_namespaces.h
            constructor_order.h
            member_initialisation.h

        iteration/
            Tests.cpp
            repeated_range_loop.h
            nested_range_loop.h
            reference_iterator.h
            value_iterator.h

        functions/
            Tests.cpp
            overload_resolution.h
            reference_arguments.h
            inherited_methods.h
            complex_return.h

        containers/
            Tests.cpp
            span_initialisation.h
            dyn_referencing.h
            heap_lifetime.h
            wrapped_index.h

        dsp/
            Tests.cpp
            stereo_delay.h
            smoothing.h
            biquad.h
            envelope.h

        networks/
            Tests.cpp
            serial_chain.h
            nested_chain.h
            parameter_forwarding.h

hi_snex/unit_test/
    system/
        SystemTests.cpp
        SystemTestRunner.cpp
        SystemTestCases.cpp
```

The fixture families and individual filenames are illustrative. The preferred integration is through the existing unity build infrastructure without an additional build target.

## Family-local registration

Each family owns its native includes, concrete template instantiations, input values, supported permutations and independent expectations.

For example, `templates/Tests.cpp` could contain:

```cpp
namespace member_specialisation
{
    #include "member_specialisation.h"
}

namespace nested_specialisation
{
    #include "nested_specialisation.h"
}
```

Conceptual registration:

```cpp
addTest<member_specialisation::Test>(
    "templates/member_specialisation",
    { 1, 2, 4 },
    3753
);
```

The shared runner should not need knowledge of template semantics, delay lines or individual DSP algorithms.

Adding a fixture to an existing family should require only:

1. Writing a valid shared source fixture.
2. Registering its native counterpart in the family's `Tests.cpp`.

This avoids a central registration file becoming a maintenance bottleneck or merge hotspot.

## Combinatorial coverage

Separate source permutations from execution permutations.

### Source permutations

Prefer ordinary C++ templates and concrete instantiations over a general-purpose source generation framework.

Relevant dimensions include:

| Dimension | Examples |
|---|---|
| Storage | Local, global, member, namespaced, nested |
| Type | Primitive, struct, template, nested template |
| Access | Value, reference, member function, inherited method |
| Iteration | Indexed, range-based, repeated, nested |
| Instantiation | Single, repeated, differently specialized |
| Invocation | Direct, free function, member function, template function |

Interesting template sizes include:

```text
1, 2, 3, 4, 7, 8, 9, 16, 37, 53
```

These exercise degenerate cases, common DSP widths, optimization boundaries and distinct non-power-of-two specializations.

Structural differences that cannot be represented cleanly through the common template subset should use separate readable fixtures.

Each family should explicitly identify meaningful combinations rather than generating invalid programs indiscriminately.

### Execution permutations

A proposed execution matrix is:

| Backend | Configuration |
|---|---|
| Native C++ | Reference |
| Interpreter | O0 |
| MIR | O0 |
| MIR | Inlining |
| MIR | LoopOptimisation |
| MIR | Inlining + LoopOptimisation |
| MIR | O3 |
| Reloaded SNOB | O0 |
| Reloaded SNOB | O3 |

Individual optimization combinations are important because the repeated range loop defect required both inlining and loop optimization. Inlining alone passed.

Execution permutations belong to the runner, not the fixture.

## Required guarantees

- Every applicable backend receives equivalent input and initial state.
- Independent executions cannot accidentally inherit mutable state from previous executions.
- Stateful call sequences preserve state within their designated instance.
- Repeated instances retain independent mutable state.
- Native reference execution uses the actual SNEX type semantics.
- Independently known results are checked even when all backends agree.
- Optimization combinations remain individually identifiable and reproducible.
- Reloaded SNOB execution verifies the serialized artifact rather than merely repeating live JIT execution.
- Failures identify the fixture, source permutation, backend, optimization configuration, input, expected result and observed result.
- Individual failing combinations can be selected without rerunning the entire suite.

The system should be capable of detecting all three motivating compiler defects.

## Possible fixture contracts

Different computation shapes may warrant separate runner contracts.

| Contract | Purpose |
|---|---|
| `ScalarTest` | Single input/output computation |
| `StatefulTest` | Persistent state across multiple calls |
| `FrameTest` | Frame-based DSP processing |
| `NodeTest` | Scriptnode lifecycle and processing |

DSP fixtures could additionally exercise frame/block equivalence, parameter changes, multiple instances and external data.

These contracts are proposed abstractions rather than settled APIs.

## Execution cost

The existing playground suite already has a significant execution cost. Broader coverage should not make ordinary compiler development unnecessarily slow.

| Proposed tier | Coverage | Intended usage |
|---|---|---|
| Smoke | Small curated combinations | Ordinary development |
| Standard | Deterministic pairwise coverage | Focused compiler verification |
| Exhaustive | All supported combinations | Explicit extended runs |

Deterministic pairwise testing is preferable to unrestricted random generation as a starting point. It provides reproducible failures, measurable interaction coverage and a manageable execution budget.

Higher-order combinations must remain explicitly expressible where known defects require them.

The existing playground filtering mechanism should be reused where possible, including selection by family, fixture and individual permutation.

## Relationship with regression testing

| Regression suite | System suite |
|---|---|
| Minimal reproductions | Realistic feature combinations |
| Explicit expected results | Native parity and independent expectations |
| Valid and invalid programs | Primarily valid programs |
| SNEX-specific syntax permitted | Shared C++/SNEX subset preferred |
| Narrow behavioural checks | Cross-backend execution matrix |

When a system test discovers a compiler defect, reduce it to a conventional playground regression fixture and retain both tests.

An optional facility to emit a ready-to-use `BEGIN_TEST_DATA` regression fixture would simplify this process.

## Open questions

- Which existing native parity tests and playground helpers can be reused?
- How should native global storage be reset between executions without changing the semantics under test?
- How should the runner isolate compiler assertions and aborts while preserving useful diagnostics?
- How should floating-point tolerances, PCM comparisons and stateful output sequences be specified?
- How should deterministic pairwise selection account for unsupported combinations and explicitly required higher-order interactions?
- How should the runner ensure that the native compiled fixture and runtime-loaded source represent the same revision?
- Which coverage tier should participate in default playground execution?
- How should the existing `--solo` mechanism address individual execution permutations?

## Documentation and knowledge transfer

Use `tools/snex_playground/system_tests/README.md` as the permanent documentation destination for:

- Fixture authoring and family-local registration.
- Shared C++/SNEX source restrictions.
- Native reference semantics and independent expectations.
- Execution contracts and state isolation.
- Coverage tiers, filtering and failure reproduction.
- Reduction of system failures into regression fixtures.

Keep compiler and runtime invariants in `guidelines/snex/runtime.md`, including the qualified root ownership and shared-storage behaviour established by the recent fixes.

## Scope boundaries

This concept concerns compiler correctness and observable execution parity. It does not replace compiler performance benchmarks, the existing regression suite or project-specific integration verification.

It should remain independent of the active DSL libraries and exporter workstreams. Library composition and exporter-specific fixture families can be considered after their respective integrations.

The goal is a durable system testing capability within the existing playground, not another compiler framework, standalone test executable or Python-based testing infrastructure.
