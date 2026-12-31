# Outstanding work - snex-scriptnode-metadata

### Outstanding notes

- C5 uses the accepted `snex-javadoc` J-B handover. Clone authoring is independent: `snex-graph-dsl#C4.5` owns the interactive handover and any later clone-specific extension requests. J-C proves prose attachment on C1-C3, not bulk import. The DSL owner handles B6 scaling comparisons, clone capacity vs active count, forwarding and broadcast legality. All editor polish is not a prerequisite. See [roadmap](../../../hi_snex/development_plans/migration/drafts/snex.md) and [ownership](../../../hi_snex/development_plans/migration/ARCHITECTURE.md).
- Future document relationships: maintain [guidelines/snex/graph-pipeline.md](../../snex/graph-pipeline.md) for metadata; reference [guidelines/snex/graph-dsl.md](../../snex/graph-dsl.md) for consumer syntax.
- Spectral domains and `setFFTInfo` forwarding are future context, not pilot requirements. Width prose awaits separate DSP review.
- C4.1 owns scoped headless `ValueTreeBuilder` integration outside C5. General DLL exporter migration and opt-in third-party DLL records still require separate approval. `hi_dsp_library/node_api/helpers/node_ids.h` (`CustomNodeProperties`, `NodeDatabase`) and `hi_snex/snex_cpp_builder/snex_jit_ValueTreeBuilder.{h,cpp}` are compatibility references. `getIdFromValueTree` drops the factory; never seed qualified facts from it. Compare serialized content, not byte counts, and generated C++ for routing, modes, voice layout and unscaled inputs.
- Legacy distinctions: `IsPolyphonic` vs `TemplateArgumentIsPolyphonic` means direct vs nested voice slots. `UseUnnormalisedModulation` mixes output and input IDs (snapshot four true, 12 arrays). `HasModeTemplateArgument` uses `setModeNamespace`, not `addModOutput` names. `HasFixedParameters` means container layout, not channels. Keep `IsCloneCableNode`, `IsRoutingNode`, `IsPublicMod`, `UseRingBuffer`, `NeedsModConfig` and fixed/dynamic runtime targets distinct. `IsOptionalSnexNode` means embedded script, not import eligibility. Network `AllowCompilation` differs from `UncompileableNode` (snapshot `analyse.specs`, `routing.global_send`, `routing.global_receive`).
- `DspNetwork::createAllNodesOnce` captures default ValueTrees and option converters. Copied trees feed `hi_backend/backend/ai_tools/RestServerUndoManager*.cpp`. Cold export equivalence without node warm-up would not prove tree replacement; children, defaults, connections and overrides must round-trip too.
- No DLL change is commissioned. Any separately approved boundary would require negotiated versioned bytes copied to the host before unload, host validation and older-DLL fallback, with no JUCE objects or heap ownership crossing the boundary.

## C4.1 - Supply qualified headless metadata to ValueTreeBuilder after R

- After `snex#R`, reassess the catalogue and exporter against [M4.1 research](../snex-network-to-snob/reference/m4-1-research.md). Reuse A and C2, not a second registry. This targeted consumer does not require the C5 bulk migration.
- Supply qualified property resolution for `container.chain`, `wrap.fix`, `core.gain`, `math.tanh`, `core.peak`, `control.xfader` and `math.table`. Fill missing facts, including Table slot declaration and target-specific argument order. Distinguish graph declarations from executable bindings. M4.1 owns SNEX execution, generation of new connections and deployment proof.
- Review the query boundary before implementation. Preserve existing DLL behavior; discuss any unguarded exporter change first. No wholesale legacy registry or third-party DLL replacement here.

### Acceptance

- Prove cold headless lookup without runtime node registration or UI help. Compare projected wrapper, control, scaling, voice, mode, switch count and resource decisions to native references, including unknown facts and qualified ID collisions. Check both tools and preserve byte-identical DLL goldens.

## C6 - Project node catalogue and shared language metadata

- [CLI handoff](../../snex/runtime.md#cli-project-nodes): use `ProjectInventory::Node` metadata and `dependencies(voices)`, plus inventory `dependents` and `resolve`. Preserve errors and distinguish missing poly from invalid pairs. Do not scrape CLI reports.

- Take over the metadata portion of former `snex-compiler-usability#M5`. Project the host-supplied M4.3 inventory and M4.4 dependency facts into the shared schema. Keep project records scoped to the selected context, not in the process-wide builtin cache.
- Supply a combined builtin and project catalogue to existing consumers. Represent a mono/poly pair as one qualified `project.*` record with voice capabilities, channels, callbacks, parameters, external data, dependencies and available documentation. Preserve unknown facts rather than guessing.
- Define how host-supplied DLL-only descriptions can participate without loading a DLL. Do not scan files, instantiate DSP or build a parallel editor index. `snex-external-editor#L6` owns context selection and refresh.

### Acceptance

- Verify graph completion and hover with the combined catalogue, including qualified name collisions, variant grouping, missing metadata and unchanged builtin-only results. Expose project type facts for handwritten SNEX analysis, not just graph suggestions.
- Verify separate project snapshots with identical node IDs cannot contaminate one another. No dependency on C5 bulk migration or the CLI inspection command.

## C7.2 - Ordinary container composition and reversible mappings

- Describe 27 ordinary factories by composition and optional logical wrapper with constant, property or context arguments. Map MIDI, control rate and suppression as reviewed in C7.1. No conditional rules, clone or fallback to serial for missing composition. Keep live implementation internals private. Leave selection to C4.1 and recursive capabilities to `snex-node-capabilities#M2`.

### Acceptance

- Check forward and reverse lookup without the normalizer. Preserve source factory identity, canonical fixed-size authoring and dynamic alternatives. Reject ambiguity and unsupported specializations. Keep generated dynamic factor 0 distinct from runtime exponent 0 and live sentinel -1.

## C7.3 - Simplify SNEX wrapper and container registration

- Consume shared descriptors for signatures and documentation, not executable inliners. Retire legacy SNEX `core::midi` and its special handling, preserving native `control.midi`. Review serial-only `split`, child indexing, channel handling and duplicate forwarding before changing them. Do not silently advertise serial forwarding as parallel DSP.
- Cross-check `hi_snex/snex_library/snex_jit_WrapperTypeLibrary.cpp` and `hi_snex/snex_docs/snex_docs_Wrappers.cpp`. Direct SNEX registrations in this inventory: `init`, `data`, `event`, `fix`, `fix_block`, `frame`, `mod`, `node`. Reuse existing registration facts; documentation is not proof of binding. Do not infer support from a `wrap.` prefix or add DSL syntax, runtime registrations or a parallel registry.

### Acceptance

- Verify actual registrations and help agree on the eight direct signatures. Update compiler docs, examples and tests for intentional SNEX breaks. Do not infer execution proof from registration.

## C7.4 - Resolve DSL wrappers through the shared catalogue

- Preserve MIDI routing and suppression diagnostics in `dsl_CableTypes.cpp`. Check validation, cursor and completion alongside normalization.
- Replace wrapper ID lists and naming conventions in `dsl_Normalizer.cpp`, `NetworkHelpers.cpp` and `dsl_Linker.cpp` with shared lookups usable by other consumers without running the normalizer. Keep this independent of C5.4 help migration, C4.1 generator integration and C6 project discovery.

### Acceptance

- Verify a non-normalizer consumer can resolve the same wrapper IDs, ordered arguments, wrapped object positions and supported projections from the catalogue alone, with help disabled. Check target availability against registrations, including `mod` argument order and `event` without numeric specialization. Reject ambiguous mappings, unknown wrappers and unsupported specializations. Verify target-only records do not become graph syntax or physical factories.
- Round-trip supported frame widths, fixed block sizes and fixed/dynamic oversampling through graph and network projections. Preserve existing DSL spellings, XML factory paths, factor/exponent conversions and diagnostics. Update `guidelines/snex/graph-pipeline.md` and applicable examples.

- C7 follows the completed `snex-javadoc-internal` milestones. Keep structural lookup independent of documentation visibility. Registration alone does not establish execution support: `wrap::init` is registered and internal, but failed the initializer probe on both backends (see [M2](../snex-network-to-snob/FUTURE.md#m2---d-verify-effective-wrapped-callbacks-and-properties)). This is not a C7 blocker.

- Interview context for C7.1-C7.4: the original review was read-only. SNEX prototypes are not compatibility references. Keep dedicated clone handling outside this work and preserve existing DSL syntax.
