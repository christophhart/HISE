# Outstanding work - snex-node-capabilities

### Outstanding notes

### External roadmap relationships
- Recommended placement is after `snex-scriptnode-metadata#C4.1` (qualified metadata resolution in `ValueTreeBuilder`) and establishment of `snex-scriptnode-metadata#C6` (project-scoped catalogue and combined lookup). These are external roadmap relationships, not local gates.
- The proposed handover to `snex-scriptnode-metadata#C4.1` is to accept a supplied catalogue, use fully qualified factory IDs and distinguish generator requirements from runtime capabilities without implementing recursive propagation or introducing new dependencies on `CustomNodeProperties`.
- Modulation connection and external table forwarding work in M4.1 can proceed independently after C4.1.

### Separate extension possibilities
- `@unscaled` parameter annotations, for which no established ThirdParty metadata support currently exists.
- `@unit` and `@output-unit` for additional graph authoring and conversion intelligence.
- Mode namespace annotations if a concrete ThirdParty use case emerges.
- Compiled modulation layouts in C6, Javadoc for individual modulation slots and automatic exposure of nested modulation slots.
- Replacement of `project_database.dat` as an independent network discovery concern.

### Residual questions
- Whether `IsPolyphonic` should eventually disappear in favour of mandatory `template <int NV>` for new nodes.
- Whether the strict `< NumMaxModulationSources` check in `ParameterProperties::fromConnectionList()` is an existing boundary defect exposed by SBB's `max_mod_tester`.

## M1 - Header-based metadata and documentation

### Header extraction
- Reuse the shared Javadoc infrastructure and Hizywizard discovery mechanisms established for native nodes to extract metadata from `DspNetworks/ThirdParty/*.h`.
- Support `@node`, `@param` and `@node-properties`, including manually authored structural properties such as `IsFixRuntimeTarget`.
- Identify which existing boolean properties are genuine generation instructions and which describe derivable runtime capabilities.
- Keep structural extraction independent of documentation extraction and diagnose unknown property identifiers.

### Proposed authoring examples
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

```cpp
/** @node project.legacy_node
 *  @node-properties IsPolyphonic=false
 */
struct legacy_node
{
    // ...
};
```

### Catalogue and migration
- Produce records directly in the C6 project metadata catalogue for `ValueTreeBuilder`, DLL generation, UI, documentation and DSL / LSP consumers.
- Define how unknown capabilities are represented before compilation and reconciled with subsequent compiled metadata enrichment.
- Migrate existing JSON entries to equivalent annotations, preserving legacy omissions of `IsPolyphonic` as explicit `false` where necessary.
- Resolve transitional handling of legacy explicit capability flags that conflict with implementation declarations.
- Retire the JSON dependency and configuration UI once equivalent behaviour is established.

### Documentation
- Update HISE developer documentation under **Scriptnode > ThirdParty C++ Nodes** with the header authoring contract, supported annotations, property defaults, migration from `node_properties.json` and the distinction between generation requirements and implementation capabilities.
- Document catalogue integration and unknown metadata handling in the internal Scriptnode metadata architecture documentation.

### Acceptance

- No Javadoc: compilation uses defaults and documentation is absent.
- Documentation only: compilation uses defaults and documentation is available.
- Properties only: compilation uses explicit properties and documentation is absent.
- Both: compilation uses explicit properties and documentation is available.
- Disabling documentation generation or editing prose does not change generated DSP code or disable structural extraction.
- Unknown property identifiers produce diagnostics rather than silently changing generation behaviour.
- Preserve equivalent generated types and registration policies across all 14 Triaz and 13 SBB headers. Under the proposed defaults, 12 Triaz headers need no structural annotations; the other two Triaz headers and all 13 SBB headers need `AllowPolyphonic`.
- Preserve mono-only registration of Triaz's `jatin_saturation` despite its `NV > 1` capability report.
- Preserve existing runtime discovery and external modulation layouts, connection modes, parameter mappings, colours and slot ordering, including the nine SBB nodes implementing `createExternalModulationInfo()`.

## M2 - Recursive DSP capability propagation

### Event capability propagation
- Derive composite capabilities through the actual C++ type hierarchy rather than a flat generator subtree query. Investigate shared aggregation in the variadic `container_base` and optional-method detection for types without capability declarations.
- Have `ValueTreeBuilder` construct the hierarchy and `OpaqueNode` query the resulting capability without requiring a second `IsProcessingHiseEvent` declaration.
- Investigate every relevant event delivery path through `container.no_midi`, including block-based delivery: `wrap::no_midi` currently forwards `process()` while suppressing `handleHiseEvent()`.

### Conceptual aggregation
```cpp
static constexpr bool isProcessingHiseEvent()
{
    return (Helpers::processesEvents<Processors>() || ...);
}
```

### Forwarding and capability semantics
- Evaluate static immediate-child forwarding for compile-time facts, using `wrap::node` as a precedent. Review `OPTIONAL_BOOL_CLASS_FUNCTION` usage in `bypass::smoothed`, `bypass::simple`, `wrap::fix`, `wrap::init`, `wrap::event`, `wrap::no_data` and `wrap::mod`.
- Define an explicit compatibility policy for genuinely instance-dependent methods, including the observed RNBO wrapper.
- Validate the distinct propagation rules for `isProcessingHiseEvent()`, `hasTail()`, `isSuspendedOnSilence()` and `isNormalisedModulation()` against container, wrapper and runtime behaviour.

### Modulation normalisation
- Trace the actual exposed modulation source rather than aggregating all children. Reconcile C++ `isNormalisedModulation()`, inverted legacy `UseUnnormalisedModulation` and C5 `normalizedOutput`.
- Determine how `ValueTreeBuilder` can select range conversion types during connection generation without duplicate declarations. Investigate whether compile-time conditional parameter types can defer the decision entirely to C++.
- Document capability propagation rules, wrapper responsibilities and handling of instance-dependent capabilities in the internal Scriptnode metadata architecture documentation.

### Acceptance

- Runtime capabilities do not require duplicated Javadoc declarations.
- For `container.chain` containing `container.no_midi` containing `core.oscillator`, the enclosing network does not advertise event handling solely because of the suppressed oscillator.
- Wrapper-specific boundaries are respected, including intermediate wrappers that modify capability semantics.
- Interpreted and compiled networks agree on event handling and modulation scaling.
- Modulation normalisation follows the exposed output even when a container has multiple sources with different normalisation behaviour.
