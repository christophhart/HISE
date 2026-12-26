# SNEX Graph Refactoring

Transform explicit scriptnode networks into readable, idiomatic and reusable graph DSL while preserving their observable DSP behavior and public interface.

## Motivation

For many HISE developers, the first graph DSL code they encounter will be generated from an existing visual network rather than written by hand.

The quality of that generated code is therefore part of the language's user experience. A converter that produces technically correct but unnecessarily verbose output risks making the language appear more complicated than it actually is.

Beyond conversion, the same infrastructure could become a general-purpose graph refactoring tool for both visually authored networks and existing DSL source.

## Existing foundation

The accepted `snex-graph-dsl#B.offline` milestone provides structural conversion through a shared pipeline:

```text
NetworkReader -> Simplifier -> Emitter
```

Conversion is available through the network root's `Export Node > Compile to DSL` command and the standalone compiler:

```bash
snex_compiler convert --input:MyNetwork.xml --stdout
```

The existing implementation already supports:

- Structural reconstruction of graph hierarchies and connections.
- Metadata-driven omission of default node properties.
- Omission of known network and presentation defaults.
- Simplification of parameter ranges, intervals and values.
- Floating-point tolerance when comparing defaults.
- Reconstruction of parameter bindings and existing offline cable chains.
- Diagnostics for unsupported constructs.

Additional scriptnode metadata will automatically improve parts of the existing simplification logic.

## Core principle

**Preserving the DSP algorithm is the absolute highest priority.**

Readability, brevity and abstraction are secondary to behavioral equivalence. A transformation must not introduce semantic changes merely to produce more attractive source code.

Missing or insufficient metadata should cause a transformation to be skipped rather than guessed.

Structural identity and behavioral equivalence are distinct concepts. Some desirable transformations may change the visual hierarchy of a network without changing its DSP behavior. Whether and under which conditions this is acceptable remains an important design question.

## Levels of reconstruction

### Structural reconstruction

The existing conversion baseline produces valid, editable DSL that reflects the original network.

Its responsibilities include preserving node identities, hierarchy, connections and parameter bindings while removing reproducible defaults and redundant syntax.

### Idiomatic reconstruction

The next level would produce code resembling what an experienced DSL author might write manually.

Possible transformations include:

- Moving eligible control nodes into their originating cable chains.
- Reconstructing inline arithmetic and expressions.
- Eliminating unnecessary node IDs and declarations.
- Recognizing equivalent shorthand syntax.
- Simplifying redundant automated parameter values.
- Improving formatting of complex graph compositions.

### Abstraction discovery

A more advanced refactoring system could identify recurring structures and express them using the language's abstraction facilities.

Possibilities include:

- Extracting repeated presentation properties, such as colours, into `.class` declarations.
- Extracting repeated node configurations into `using` declarations.
- Recognizing duplicated subgraphs.
- Identifying structurally equivalent subgraphs with varying parameter values.
- Suggesting parameterized components or templates.

These transformations could eventually be useful independently of visual network conversion.

## Motivating example: inline cable reconstruction

The network at `extras/demo_project/DspNetworks/Networks/test.snex` demonstrates a limitation of the current structural simplifier.

A visually authored network contains a `control.converter` node in the signal chain, even though its purpose is exclusively to transform an incoming parameter value.

The structurally reconstructed DSL resembles:

```cpp
Graph:control.converter[@converter, Mode:Gain2dB]
    => @gain.Gain
    -> core.gain[@gain];

Parameters:
{
    Gain[Value:0.580265625] <=> @converter;
};
```

A more idiomatic representation would be:

```cpp
Graph:core.gain[@gain];

Parameters:
{
    Gain[Value:0.580265625]
        <=> control.converter[Mode:Gain2dB]
        => @gain.Gain;
};
```

The latter expresses the converter's actual role directly within the parameter connection and keeps the audio signal chain free of unrelated control logic.

### Current limitation

The existing implementation in `dsl_Simplifier.cpp` only reconstructs inline cable chains from an existing `container.offline`:

```cpp
if (children.size() < 2 ||
    children.front().path != "container.offline")
    return;
```

Visually authored networks commonly place equivalent control nodes directly in the signal chain.

The metadata required to identify `control.converter` as an offline control that processes neither audio nor events already exists. The limitation is therefore primarily structural rather than a consequence of incomplete metadata coverage.

### Potential transformation

The simplifier could recognize eligible controls throughout the graph using existing `canAutoPlace()` metadata and reconstruct their originating cable chains.

Recompilation would potentially relocate these controls into a generated `container.offline`, changing the visual hierarchy.

Eligibility must account for more than audio and event processing. Relevant considerations include:

- Initialization behavior.
- Parameter propagation order.
- Execution context.
- Feedback and modulation dependencies.
- Shared control nodes and multiple consumers.
- Externally referenced node identities.

The converter example provides a useful first fixture for investigating these semantics.

## Possible architecture

Keep the emitter focused on producing source code from an already transformed representation. Implement refactoring logic as separate, independently testable transformation passes.

```text
NetworkReader
    |
Explicit AST
    |
Structural simplification
    |
Idiomatic simplification
    |
Abstraction discovery
    |
Emitter
    |
Recompile and verify
```

Each transformation could define its own:

- Eligibility conditions.
- Required metadata.
- Semantic invariants.
- Rewrite rules.
- Conservative fallback behavior.

This would allow individual transformations to evolve independently and make it easier to isolate regressions.

The architecture could also support different reconstruction policies, ranging from strict structural preservation to more aggressive idiomatic refactoring.

## Behavioral equivalence

Structural roundtrip comparisons are valuable for the existing converter but insufficient for transformations that deliberately change graph topology.

The verification approach established during `snex-graph-dsl#B6.5` provides a useful precedent for differential DSP testing. That milestone established bit-exact parity across 21 scaling fixtures and 42 native renders.

A refactoring equivalence framework could compare original and transformed networks using identical input signals, parameter changes and execution conditions.

Potential verification dimensions include:

- Audio output.
- Parameter response and propagation.
- Modulation behavior.
- Event processing.
- Initialization and reset behavior.
- Public parameter identities, ranges and defaults.
- Interpreted and compiled execution.

Real-world networks encountered during normal use of the conversion tool could form a regression corpus.

## Relationship to other work

| Project or milestone | Relationship |
|---|---|
| `snex-graph-dsl#B.offline` | Accepted structural conversion foundation. |
| `snex-graph-dsl#B6.5` | Precedent for differential DSP verification. |
| `snex-graph-dsl#C4.5` | Clone semantics will influence graph transformations and abstraction discovery. |
| `snex-scriptnode-metadata#C5` | Broader metadata coverage will enable more reliable and comprehensive transformations. |

The graph DSL abstraction, combined with mature scriptnode metadata, should provide a strong foundation for semantic refactoring without relying on node-specific heuristics.

## Decisions

- B.offline is accepted and archived as a structural conversion and inspection tool.
- Advanced refactoring belongs in a separate `snex-graph-refactoring` proposal rather than expanding B.offline.
- DSP preservation takes precedence over generated code quality.
- General-purpose refactoring implementation is deferred until clone semantics are better established.
- The existing converter remains useful for collecting examples of awkward generated output in the meantime.

## Open questions

- Should structural preservation and idiomatic reconstruction be separate user-selectable modes?
- Which changes to visual hierarchy are acceptable when DSP behavior is preserved?
- What metadata is sufficient to prove that a node can be relocated safely?
- How should externally referenced node identities be detected and preserved?
- How should clone boundaries, parameter distribution and cable remapping constrain transformations?
- Should abstraction discovery apply transformations automatically or present suggestions?
- How should generated declarations be named to remain readable and deterministic?
- What constitutes sufficient evidence of DSP equivalence for each transformation?
- Can the same transformation infrastructure operate directly on existing DSL source without unnecessarily rewriting authored formatting or abstractions?
- How much of the refactoring system can be developed independently of complete library-wide metadata coverage?
