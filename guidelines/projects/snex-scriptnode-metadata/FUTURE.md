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
- **L5.2 cleanup owned here:** [snex-dsl-libraries L5.2](../snex-dsl-libraries/SPEC.md#l52-dsl-cable-test-decisions) may proceed before C4.1. In `snex_jit_ValueTreeBuilder.cpp`, replace its temporary `isJitControl` factory whitelist, adjacent JIT eligibility and parameter/mode checks, and cable scaling decisions based on path strings or `CustomNodeProperties` with qualified catalogue queries. Include `container.offline`, `analyse.cable_probe`, arithmetic, expressions, converters, ranges, scaling adapters and linear xfader. Keep actual code emission in the generator. Record executable binding and supported mode capabilities separately from graph visibility and `canAutoPlace()`; reject unknown or unbound cases.

### Acceptance

- Replay L5.2 cable fixtures before and after migration. Verify identical wiring and values for raw and scaled connections, probe taps and indexed fan-out, and continued rejection of unsupported bindings. Do not retain a parallel factory whitelist.
- Prove cold headless lookup without runtime node registration or UI help. Compare projected wrapper, control, scaling, voice, mode, switch count and resource decisions to native references, including unknown facts and qualified ID collisions. Check both tools and preserve byte-identical DLL goldens.

## C6 - Project node catalogue and shared language metadata

- [CLI handoff](../../snex/runtime.md#cli-project-nodes): use `ProjectInventory::Node` metadata and `dependencies(voices)`, plus inventory `dependents` and `resolve`. Preserve errors and distinguish missing poly from invalid pairs. Do not scrape CLI reports.

- Take over the metadata portion of former `snex-compiler-usability#M5`. Project the host-supplied M4.3 inventory and M4.4 dependency facts into the shared schema. Keep project records scoped to the selected context, not in the process-wide builtin cache.
- Supply a combined builtin and project catalogue to existing consumers. Represent a mono/poly pair as one qualified `project.*` record with voice capabilities, channels, callbacks, parameters, external data, dependencies and available documentation. Preserve unknown facts rather than guessing.
- Define how host-supplied DLL-only descriptions can participate without loading a DLL. Do not scan files, instantiate DSP or build a parallel editor index. `snex-external-editor#L6` owns context selection and refresh.

### Acceptance

- Verify graph completion and hover with the combined catalogue, including qualified name collisions, variant grouping, missing metadata and unchanged builtin-only results. Expose project type facts for handwritten SNEX analysis, not just graph suggestions.
- Verify separate project snapshots with identical node IDs cannot contaminate one another. No dependency on C5 bulk migration or the CLI inspection command.

## C7 - Resolve logical wrappers through the shared catalogue

- Extend C4's reversible oversampling pilot to all logical wrappers. Make the catalogue authoritative for qualified identity, accepted DSL spellings, specialization argument names and valid values, and forward/reverse physical factory mappings where supported.
- Cover `wrap.frame` and `wrap.fix_block` alongside `wrap.oversample`, `wrap.fix` and `wrap.frame_x`. Distinguish graph syntax, network factories and target-only bindings. Do not infer support from a `wrap.` prefix or add new syntax just because a record exists.
- Replace wrapper ID lists and naming conventions in `dsl_Normalizer.cpp`, `NetworkHelpers.cpp` and `dsl_Linker.cpp` with shared lookups usable by other consumers without running the normalizer. Keep this independent of C5.4 help migration, C4.1 generator integration and C6 project discovery.

### Acceptance

- Verify a non-normalizer consumer can resolve the same wrapper IDs, arguments and supported projections from the catalogue alone, with help disabled. Reject ambiguous mappings, unknown wrappers and unsupported specializations.
- Round-trip supported frame widths, fixed block sizes and fixed/dynamic oversampling through graph and network projections. Preserve existing DSL spellings, XML factory paths, factor/exponent conversions and diagnostics. Update `guidelines/snex/graph-pipeline.md` and applicable examples.
