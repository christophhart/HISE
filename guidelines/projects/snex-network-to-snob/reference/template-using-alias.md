# SNEX Template Alias Support

Support templated `using` declarations in SNEX so that generated network code can share the established C++ generator's type structure without introducing unnecessary differences between the two targets.

## Context

**Project:** `snex-network-to-snob`  
**Proposed milestone:** `M4.alias`  
**Dependency:** M4  
**Blocks:** M4.1

The existing C++ exporter uses templated type aliases extensively to construct network types. During M4, the SNEX generator instead emitted complete template expressions directly into inheritance declarations because the SNEX compiler cannot currently resolve template parameters inside `using` declarations.

This limitation becomes increasingly significant with nested containers, parameter chains, modulation connections and specialized node types.

M4.alias should resolve the underlying language limitation before M4.1 introduces these more complex structures.

## Current limitation

The following minimal example fails on both MIR and the interpreter:

```cpp
#include <core>

template <int X> using Y = core::gain<X>;

Y<1> gain;
```

Compiler diagnostic:

```text
Line 2(38): X can't be resolved
```

The equivalent non-templated alias works:

```cpp
#include <core>

using Y = core::gain<1>;

Y gain;
```

The failure is independent of network generation, inheritance and container semantics. It is a limitation of the shared SNEX parser.

### Suspected cause

`snex_jit_BlockParser.cpp`, around line 761, currently resolves the target type immediately inside `parseUsingAlias()`:

```cpp
if (!matchIfType({}))
    location.throwError("Expected type");
```

A templated alias requires a template parameter scope and deferred resolution of dependent types until specialization.

The precise implementation remains open.

## Motivation

The current SNEX generator produces structures resembling:

```cpp
template <int NV> struct DriveVolume: public container::chain<
    parameter::list<
        parameter::plain<core::gain<NV>, 0>,
        parameter::plain<core::gain<NV>, 0>>,
    wrap::fix<2, core::gain<NV>>,
    math::tanh<NV>,
    core::gain<NV>>
{
    // ...
};
```

With template alias support, the same structure could be expressed as:

```cpp
template <int NV> using DriveVolumeParameters = parameter::list<
    parameter::plain<core::gain<NV>, 0>,
    parameter::plain<core::gain<NV>, 0>>;

template <int NV> using DriveVolumeChain = container::chain<
    DriveVolumeParameters<NV>,
    wrap::fix<2, core::gain<NV>>,
    math::tanh<NV>,
    core::gain<NV>>;

template <int NV> struct DriveVolume: public DriveVolumeChain<NV>
{
    // ...
};
```

This progressively decomposes complex network types into readable, reusable definitions.

The benefits extend beyond readability:

- Greater reuse of existing `ValueTreeBuilder` generation machinery.
- Less target-specific type construction.
- Reduced structural drift between C++ and SNEX output.
- Better support for deeply nested networks.
- Improved compatibility with eventual SNEX-to-C++ conversion.
- A generally useful language feature for handwritten SNEX.

## C++ generator as the coverage reference

The language feature should not be designed exclusively around the minimal single-integer reproduction.

The existing `ValueTreeBuilder` C++ generation path should serve as the primary reference for determining the template alias constructs that SNEX needs to support.

Relevant implementation files include:

- `hi_snex/snex_cpp_builder/snex_jit_ValueTreeBuilder.h`
- `hi_snex/snex_cpp_builder/snex_jit_ValueTreeBuilder.cpp`
- `hi_snex/snex_cpp_builder/snex_jit_CppBuilder.h`
- `hi_snex/snex_cpp_builder/snex_jit_CppBuilder.cpp`

The analysis should examine both the `UsingTemplate` infrastructure and the actual generated C++ declarations, including their specialization and consumption sites.

### Generator constructs of interest

| Construct | Required capability |
|---|---|
| Polyphonic node types | Forward integer template parameters |
| Container definitions | Compose multiple dependent child types |
| Nested containers | Reference previously declared template aliases |
| Fixed-channel wrappers | Combine constant and dependent arguments |
| Parameter descriptors | Combine dependent target types with constant indices |
| Parameter lists | Compose heterogeneous dependent types |
| Parameter chains | Express nested parameter and range conversion types |
| Modulation connections | Reference dependent target types across aliases |
| Multi-output modulation | Compose specialized logic types and parameter lists |
| External data wrappers | Combine resource descriptors and dependent node types |
| Network base classes | Inherit from specialized aliases |

This is an initial coverage model, not a confirmed inventory of every construct currently emitted by the C++ exporter.

The generator analysis should identify which additional language features are actually required, rather than assuming either that a single integer parameter is sufficient or that complete C++ template compatibility is necessary.

## Proposed language coverage

### Integer template parameters

The minimal reproduction must compile and specialize correctly.

```cpp
template <int NV> using Gain = core::gain<NV>;

Gain<1> monoGain;
Gain<4> polyGain;
```

Different specializations must resolve independently.

### Multiple template parameters

Aliases should support more than one template parameter, including arguments forwarded in a different order.

```cpp
template <int NC, int NV>
using FixedGain = wrap::fix<NC, core::gain<NV>>;

FixedGain<2, 1> gain;
```

### Type template parameters

Where supported by the existing SNEX template system, aliases should accept and forward type parameters.

```cpp
template <typename T>
using Stereo = wrap::fix<2, T>;

Stereo<core::gain<1>> gain;
```

### Mixed template parameters

Type and integer parameters should be composable within a single declaration.

```cpp
template <typename T, int P>
using Target = parameter::plain<T, P>;

Target<core::gain<1>, 0> parameterTarget;
```

### Alias composition

One templated alias should be usable inside another.

```cpp
template <int NV>
using Gain = core::gain<NV>;

template <int NV>
using StereoGain = wrap::fix<2, Gain<NV>>;
```

Alias resolution must preserve the correct template parameter scope at each level.

### Dependent parameter structures

Network parameter definitions should support dependent node types and constant parameter indices.

```cpp
template <int NV>
using GainParameter = parameter::plain<core::gain<NV>, 0>;

template <int NV>
using Parameters = parameter::list<
    GainParameter<NV>,
    GainParameter<NV>>;
```

### Inheritance from specialized aliases

A specialized alias must be usable as a base class.

```cpp
template <int NV>
using Base = container::chain<
    parameter::empty,
    wrap::fix<2, core::gain<NV>>,
    math::tanh<NV>>;

template <int NV>
struct Network: public Base<NV>
{
};
```

Inherited methods, parameter access and processing callbacks must remain available through the alias.

### Specialized modulation types

The upcoming M4.1 xfader support provides a particularly valuable stress case:

```cpp
control::xfader<
    fader_logic::linear,
    parameter::list<...>>
```

Template aliases must be capable of expressing equivalent nested structures, including dependent parameter lists, without requiring the generator to expand the entire expression inline.

Actual modulation generation remains M4.1 scope.

## Semantic requirements

A template alias should behave as an alias, not as a newly introduced struct or wrapper type.

In particular:

- An alias specialization must resolve to its underlying type.
- Aliases must not introduce additional object storage.
- Aliases must not change memory layout or callback ABI.
- Equivalent aliases must preserve type identity where required by existing SNEX semantics.
- Nested specializations must resolve consistently.
- Template parameters must not leak into unrelated scopes.
- Repeated specialization must not introduce duplicate or conflicting definitions.
- Alias resolution must work consistently across MIR and interpreter backends.

Existing non-templated aliases must remain unaffected.

## Regression coverage

Regression coverage should include positive and negative language tests as well as generated-network integration tests.

### Positive cases

- Single integer template parameter.
- Multiple integer template parameters.
- Type template parameters.
- Mixed type and integer parameters.
- Constant and dependent template arguments.
- Alias-to-alias composition.
- Multiple independent specializations.
- Nested aliases inside container definitions.
- Aliases as template arguments.
- Aliases as base classes.
- Parameter lists and parameter chains.
- Fixed-channel wrappers.
- Constructor calls and inherited method access.
- Representative declarations derived from actual C++ exporter output.

### Negative cases

- Missing template arguments.
- Excess template arguments.
- Incorrect template argument kinds.
- Unresolved template parameters.
- Invalid dependent types.
- Recursive or cyclic alias definitions.
- Conflicting alias declarations.
- Invalid specialization arguments.
- Template parameter scope violations.

Invalid programs should produce actionable diagnostics rather than assertions, crashes or silently incorrect specializations.

### Generator integration

The existing network fixtures provide a natural integration reference:

- `DriveVolume.xml`
- `NestedRanges.xml`
- `MissingClass.xml`

Generated SNEX should exercise template aliases through the existing network generation path rather than relying exclusively on isolated compiler tests.

The resulting code must preserve:

- Network topology.
- Parameter connections and defaults.
- Parameter range conversions.
- Channel specialization.
- First-child compile-time channel derivation.
- Inherited processing callbacks.
- Existing eligibility and rejection behavior.

The automatically generated `.snex` fixture dumps should remain available for visual inspection.

## Generator adoption

Once supported by the compiler, generated SNEX should use templated aliases wherever the existing C++ generation architecture provides a suitable equivalent.

The preferred direction is to reuse the existing `UsingTemplate` infrastructure rather than introduce a separate SNEX-specific alias generator.

The C++ exporter remains an architectural reference, not merely a behavioral reference. Structural differences between generated SNEX and C++ should have an explicit target-specific justification.

Exact textual equivalence is not required. SNEX can retain its legitimate syntactic simplifications, including direct templated method calls without C++ `template` disambiguators.

## Established safeguards

The existing M4 engineering policies remain applicable:

- Fix language and compiler defects at their source.
- Do not introduce generator workarounds for unsupported idiomatic syntax.
- Preserve production C++ exporter output byte-for-byte.
- Preserve existing DLL eligibility behavior.
- Guard JIT-specific generator changes with `Format::JitCompiledInstance`.
- Discuss unguarded changes affecting C++ export before implementation.
- Ignore backward compatibility requirements for legacy `JitCompiledInstance` consumers.
- Validate compiler behavior through the documented playground and Debug `snex_compiler` workflows.

## Scope boundaries

M4.alias concerns template alias language support and its adoption in network generation.

It does not independently introduce:

- Modulation connection generation.
- Multi-output modulation support.
- External table generation.
- Additional container types.
- Standalone generated SNOB deployment.
- General SNEX-to-C++ conversion improvements.
- Full C++ template language compatibility.

These features may provide representative syntax or regression cases without becoming implementation requirements of this milestone.

## Open questions

- Which template alias patterns does the existing C++ exporter actually emit across its supported network configurations?
- Can the existing SNEX template definition and specialization infrastructure represent aliases directly?
- Should aliases retain an unresolved type expression, or reuse an existing deferred template representation?
- Does the generator require default template arguments, dependent integer expressions or variadic template parameters?
- Are aliases inside namespaces or struct scopes required by actual generated output?
- How should specialization caching and alias identity interact with the existing complex type registry?
- How much of `UsingTemplate` can be reused without modifying shared C++ emission behavior?
- Should template alias formatting follow the existing C++ exporter exactly, or use a more compact SNEX-specific presentation?

## Acceptance principle

M4.alias is complete when the template alias constructs required by representative `ValueTreeBuilder` output are supported by the SNEX compiler, covered by dedicated regressions and exercised by generated networks without changing production DLL output.

M4.1 remains blocked until this capability is established.

**SNEX and C++ generation should differ because of genuine target requirements, not avoidable language limitations.**
