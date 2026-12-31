# Self-describing ThirdParty nodes and DSP capabilities

Make ThirdParty nodes self-describing by replacing `node_properties.json` with header-based metadata and deriving DSP capabilities from their C++ implementations, eliminating redundant declarations and simplifying project management.

## Architectural principle

Each piece of information should have exactly one authoritative source.

| Information | Source of truth |
|---|---|
| Node and parameter documentation | Javadoc in the node header |
| Explicit C++ generation requirements | `@node-properties` |
| DSP capabilities | C++ implementation |
| Composite capabilities | Container and wrapper semantics |
| External modulation slots | `createExternalModulationInfo()` |
| Shared metadata representation | C5/C6 metadata catalogue |

The proposed `snex-node-capabilities` project combines two complementary milestones under this principle.

## Background and observed behaviour

### Existing ThirdParty projects

Analysis of Triaz and SBB revealed a surprisingly small set of explicitly authored node properties.

| Property | Triaz | SBB |
|---|---:|---:|
| ThirdParty nodes | 14 | 13 |
| `template <int NV>` | 14 | 13 |
| `IsPolyphonic` | 14 | 13 |
| `AllowPolyphonic` | 2 | 13 |
| Other JSON properties | 0 | 0 |

All 27 headers have corresponding JSON entries and generated registrations.

The two polyphony flags have distinct meanings:

- `IsPolyphonic` instructs the generator to supply an `NV` template argument.
- `AllowPolyphonic` permits registration of a polyphonic specialization.

Neither can safely be inferred from `isPolyphonic()` alone. For example, Triaz's `jatin_saturation` reports `NV > 1` but contains an internally hardcoded mono processor and is deliberately registered as mono-only.

### Existing metadata mechanisms

`NetworkCompiler::updateNodeProperties()` in `dialog_library.cpp` writes only the two polyphony flags. However, the reader supports additional manually authored properties, including `IsFixRuntimeTarget`.

The current configuration UI reconstructs the JSON file and can discard manually added flags.

The existing mechanisms serve different purposes:

| Mechanism | Responsibility |
|---|---|
| `node_properties.json` | Pre-compilation generation hints |
| `project_database.dat` | Derived network discovery cache |
| Project DLL and `OpaqueNode` | Compiled implementation and runtime capabilities |
| `CustomNodeProperties` | Legacy shared property registry |

Neither inspected `project_database.dat` contains ThirdParty catalogue entries. Replacing that cache is therefore unrelated to this proposal.

## M1 - Header-based metadata and documentation

ThirdParty developers should be able to distribute a self-describing node header without maintaining an accompanying property configuration file.

### Proposed authoring format

```cpp
/** @node project.my_filter
 *  A resonant filter with selectable saturation.
 *
 *  @node-properties AllowPolyphonic, IsFixRuntimeTarget
 *
 *  @param Frequency: Cutoff frequency in Hz.
 *  @param Resonance: Filter resonance.
 */
template <int NV> struct my_filter
{
    // Existing implementation.
};
```

Reuse the shared Javadoc infrastructure and Hizywizard discovery mechanisms already established for native nodes.

The `@node-properties` tag communicates structural requirements that must be known before constructing the C++ type.

### Property defaults

| Property | Default |
|---|---|
| `IsPolyphonic` | `true` |
| `AllowPolyphonic` | `false` |
| Other supported boolean properties | `false` |

Bare identifiers imply `true`. Explicit `=false` overrides a default.

A standard templated mono node requires no annotation. A legacy non-templated node can explicitly declare:

```cpp
/** @node project.legacy_node
 *  @node-properties IsPolyphonic=false
 */
struct legacy_node
{
    // ...
};
```

Unknown property identifiers should produce diagnostics rather than silently changing generation behaviour.

Under these defaults, 12 of the 14 Triaz headers require no structural annotations. The remaining two Triaz headers and all 13 SBB headers require `AllowPolyphonic`.

### Documentation independence

Structural extraction and documentation extraction must remain independent, even though they share a comment format.

| Header contents | Compilation | Documentation |
|---|---|---|
| No Javadoc | Defaults | None |
| Documentation only | Defaults | Available |
| Properties only | Explicit properties | None |
| Both | Explicit properties | Available |

Disabling documentation generation must not disable structural metadata extraction. Missing or edited documentation prose must never change generated DSP code.

### Catalogue integration

```text
DspNetworks/ThirdParty/*.h
            |
     Shared extraction
            |
     +------+------+
     |             |
 Properties   Documentation
     |             |
     +------+------+
            |
 Project metadata catalogue (C6)
            |
     +------+------+----------+
     |             |          |
ValueTreeBuilder  UI       DSL / LSP
DLL generation    Docs
```

The extractor should produce records directly in the new metadata scheme. It must not depend on populating `CustomNodeProperties` or generating another `node_properties.json`.

Compiled metadata can subsequently enrich the same catalogue records. Information that cannot yet be established should remain unknown rather than being guessed.

### Compatibility requirements

- Preserve existing ThirdParty generation and registration behaviour.
- Support additional manually authored structural properties, not just the two flags exposed by the current UI.
- Provide migration from existing JSON entries to equivalent header annotations.
- Preserve legacy omissions of `IsPolyphonic` as explicit `false` where necessary.
- Preserve existing runtime metadata discovery and external modulation behaviour.
- Retire the JSON dependency and configuration UI once equivalent behaviour is established.

Legacy capability flags may require transitional compatibility, but the new authoring model should not introduce mandatory duplicate declarations.

### External modulation slots

Nine of the thirteen SBB nodes implement `createExternalModulationInfo()`.

The existing discovery path is independent of `node_properties.json`:

```text
ThirdParty C++ implementation
            |
createExternalModulationInfo()
            |
OpaqueNode::ModulationProperties
            |
Parameter index remapping
            |
HardcodedModuleBase
```

This mechanism supports programmatically constructed modulation layouts, connection modes, parameter mappings, colours and slot ordering.

Compiled networks separately derive their public modulation slots from root parameter definitions in the network ValueTree.

No additional annotation format is required. Existing slot layouts, parameter remapping and modulation behaviour must survive the migration unchanged.

## M2 - Recursive DSP capability propagation

The second milestone addresses properties that describe the behaviour of an implementation rather than instructions for constructing its C++ type.

The objective is to make the implementation authoritative and derive composite capabilities through the actual C++ type hierarchy.

### The double-definition problem

Currently, `OpaqueNode` discovers event-processing support from the node implementation:

```cpp
static constexpr bool isProcessingHiseEvent()
{
    return true;
}
```

However, `ValueTreeBuilder` consults the legacy `IsProcessingHiseEvent` property to determine whether the generated enclosing network should advertise the same capability.

Simply replacing JSON with Javadoc would preserve this duplication:

```cpp
/** @node project.my_synth
 *  @node-properties IsProcessingHiseEvent
 */
template <int NV> struct my_synth
{
    static constexpr bool isProcessingHiseEvent()
    {
        return true;
    }
};
```

The two declarations can disagree. The long-term solution should eliminate the second declaration rather than relocate it.

### Recursive event capability propagation

Ordinary containers can derive event-processing support from their children using compile-time aggregation.

Conceptually:

```cpp
static constexpr bool isProcessingHiseEvent()
{
    return (Helpers::processesEvents<Processors>() || ...);
}
```

An optional-method detection helper can handle types without the capability declaration.

The existing variadic `container_base` provides a natural location for shared aggregation behaviour.

Each type is responsible for its own semantics:

| Type | Event capability |
|---|---|
| Leaf node | Declares its own behaviour |
| Transparent wrapper | Forwards the wrapped capability |
| `wrap::no_midi` | Suppresses event capability |
| `wrap::event` | Explicitly advertises event capability |
| Ordinary container | OR of reachable child capabilities |
| `ValueTreeBuilder` | Constructs the type hierarchy |
| `OpaqueNode` | Queries the resulting capability |

### Why a flat generator query is insufficient

Consider:

```text
container.chain
    container.no_midi
        core.oscillator
```

Although `core.oscillator` processes events, the enclosing network should not advertise event handling solely because of an oscillator whose event path is suppressed.

The existing `hasChildNodeWithProperty()` traversal appears to search the subtree without respecting such propagation boundaries. This is a potential existing correctness issue, not yet a confirmed runtime defect.

Recursive capability propagation allows the wrapper itself to define the boundary without duplicating its semantics inside `ValueTreeBuilder`.

Block-based event delivery must also be investigated because `wrap::no_midi` currently forwards `process()` while suppressing `handleHiseEvent()`.

### Static capability forwarding

The existing `OPTIONAL_BOOL_CLASS_FUNCTION` macro is used by seven wrappers, with fourteen invocations in total:

- `bypass::smoothed`
- `bypass::simple`
- `wrap::fix`
- `wrap::init`
- `wrap::event`
- `wrap::no_data`
- `wrap::mod`

No leaf DSP nodes were found using the macro directly.

The current implementation forwards through an instance method and can query the innermost wrapped object rather than the immediate child. Both details matter when intermediate wrappers modify capability semantics.

A static forwarding mechanism is preferable for capabilities guaranteed to be compile-time facts. `wrap::node` already provides a precedent for static event capability detection.

Genuinely instance-dependent implementations, such as the observed RNBO wrapper, require an explicit compatibility policy.

### Capability-specific semantics

Recursive analysis should cover applicable runtime flags, but their propagation rules must not be assumed identical.

| Capability | Proposed semantics |
|---|---|
| `isProcessingHiseEvent()` | OR of reachable event consumers |
| `hasTail()` | Generally OR of tail-producing children |
| `isSuspendedOnSilence()` | Generally AND, subject to container behaviour |
| `isNormalisedModulation()` | Follow the actual exposed modulation source |

Each rule requires validation against the relevant container, wrapper and runtime behaviour.

### Modulation normalisation

The existing representations are:

| Representation | Name |
|---|---|
| C++ implementation | `isNormalisedModulation()` |
| Legacy property | `UseUnnormalisedModulation` |
| C5 catalogue | `normalizedOutput` |

`CableNodeBaseClasses.h` already contains both a C++ declaration and a manually registered inverted property.

Unlike event processing, modulation normalisation is not a collective property of all children. A container may contain several modulation sources with different normalisation behaviour.

The authoritative capability must follow the actual modulation output path.

Additionally, `ValueTreeBuilder` currently needs this information when selecting range conversion types during connection generation. Compile-time conditional parameter types may provide a way to defer that decision to C++, but the exact mechanism remains open.

Equivalent parameter scaling across interpreted and compiled networks is a required guarantee.

## Scope boundaries

The initial scope is intentionally limited to existing ThirdParty authoring capabilities, documentation support and elimination of redundant runtime capability declarations.

The following are separate extension possibilities:

| Extension | Rationale |
|---|---|
| `@unscaled` parameter annotations | No established ThirdParty metadata support currently exists |
| `@unit` and `@output-unit` | Additional graph authoring and conversion intelligence |
| Mode namespace annotations | Requires a concrete ThirdParty use case |
| Compiled modulation layouts in C6 | Richer catalogue integration |
| Javadoc for individual modulation slots | Documentation enhancement |
| Automatic exposure of nested modulation slots | New network behaviour |
| Replacement of `project_database.dat` | Independent network discovery concern |

A separate metadata compilation target, arbitrary C++ source analysis and wholesale retirement of the legacy registry are not required.

## Architectural relationships

The recommended placement is after C4.1 and the establishment of the C6 project catalogue.

| Related milestone | Responsibility |
|---|---|
| `snex-scriptnode-metadata#C4.1` | Qualified metadata resolution in `ValueTreeBuilder` |
| `snex-scriptnode-metadata#C6` | Project-scoped catalogue and combined lookup |
| `snex-node-capabilities#M1` | Header-based ThirdParty metadata and documentation |
| `snex-node-capabilities#M2` | Recursive DSP capability propagation |

C4.1 should anticipate this architecture by accepting a supplied catalogue, using fully qualified factory IDs and distinguishing generator requirements from runtime capabilities.

It should not itself implement recursive propagation or introduce new dependencies on `CustomNodeProperties`.

The modulation connection and external table forwarding work in M4.1 can proceed independently after C4.1.

## Required guarantees

- ThirdParty headers become the authoritative source for explicit generation requirements and documentation.
- Existing projects retain equivalent generated types and registration policies after migration.
- Documentation availability cannot influence compilation behaviour.
- Runtime capabilities do not require duplicated Javadoc declarations.
- Wrapper-specific capability boundaries are respected.
- Interpreted and compiled networks agree on event handling and modulation scaling.
- Existing external modulation layouts and parameter mappings remain intact.
- The new metadata architecture does not depend on the legacy property registry.

Triaz and SBB provide complementary regression fixtures for these guarantees.

## Open questions

- Which existing boolean properties are genuine generation instructions, and which can be derived from C++ capabilities?
- How should instance-dependent capability methods participate in otherwise static analysis?
- How should legacy explicit capability flags be reconciled with conflicting implementation declarations during migration?
- Does `container.no_midi` suppress every relevant event delivery path, including block-based delivery?
- Can modulation range conversion types be selected entirely through compile-time capability queries?
- How should unknown capabilities be represented before compilation and reconciled with compiled catalogue records?
- Should `IsPolyphonic` eventually disappear entirely in favour of a mandatory `template <int NV>` convention for new nodes?
- Is the strict `< NumMaxModulationSources` check in `ParameterProperties::fromConnectionList()` an existing boundary defect exposed by SBB's `max_mod_tester`?

## Documentation destination

The HISE developer documentation under **Scriptnode > ThirdParty C++ Nodes** should describe the header authoring contract, supported annotations, property defaults, migration from `node_properties.json`, and the distinction between generation requirements and implementation capabilities.

The internal Scriptnode metadata architecture documentation should additionally describe capability propagation rules, wrapper responsibilities, catalogue integration and the handling of unknown or instance-dependent capabilities.
