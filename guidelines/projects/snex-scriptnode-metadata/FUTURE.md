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

## C5.2 - Extract structural traits and verify legacy property parity

- Replace remaining pilot exceptions with declarative contracts. Compare every relevant `CustomNodeProperties` lookup against qualified records, including `IsCloneCableNode`. Report collisions and undocumented discrepancies rather than copying bare IDs.
- Apply the Phases 2/3 extraction audit starting at `hi_dsp_library/node_api/nodes/OpaqueNode.h::create<T>()`, `prototypes::check`, `nodes/Base.h` and `dsp_nodes/CableNodeBaseClasses.h`. Compare effective wrappers against `node_library/HiseNodeFactory.cpp`, `api/StaticNodeWrappers.h` and `NodeFactory::createNode` in `api/DspNetwork.cpp` under `hi_scripting/scripting/scriptnode/`. Reuse traits without creating OpaqueNode.
- Audit `Factory::node<T>()` safe `createParameters` copying, `T::getStaticId()`, guarded `T::getDescription()` and reviewed path snapshots for unconstructible templates. Check registration `wrap::fix` and `wrap::data`, raw `routing.global_cable` vs compiled DSP, optional `hasTail` and `suspendedOnSilence`, and optional event routing by `polyphonic_base`. Distinguish shared mono, separate poly and `wrap::illegal_poly` beyond `T<1>::isPolyphonic()`; `math.abs` still uses SNEX voice templates.
- Audit `pimpl::no_processing`, `parameter_node_base<T>`, `no_parameter`, `no_mod_normalisation` and `templated_mode` independently. Supply hidden constructor facts such as unscaled IDs and mode namespace explicitly. Check `control.xy` X/Y and dynamic `control.branch_cable`/`control.sliderbank` even at zero.
- Audit `node_api/helpers/ParameterData.h` (`parameter::data`, `parameter::pod`, page and subgroup), `node_api/nodes/OpaqueNode.cpp`, `OpaqueNode::fillParameterList` and remapping in `create<T>()`. Copy POD ranges, skew, inversion, step, declared default, converter, names and groups. Stable-sort by `info.index`, retaining declared index and dense vector offset through reload. Check sparse, reordered and modulation-remapped calls, exact IDs, real setters and sanitized collisions.
- Audit shared callback prototypes, `node_api/helpers/node_macros.h`, actual declaring classes, inherited implementations, hidden templates, wrappers, handwritten and out-of-line bodies. Include `initialise`, `prepare`, `reset`, `process`, `processFrame`, `handleHiseEvent`, `handleModulation`, `setExternalData`, `createParameters`, `createExternalModulationInfo` and setters. Check `SN_EMPTY_MOD` normalization effects. Annotate ambiguity and report unresolved cases separately.

### Acceptance

- Exercise collisions, voice policies, handler detection, scaling and dispatch using the regression cases under C5. Account for all legacy properties and show that extraction preserves qualified identity regardless of registration order.

- Progress: [Extraction audit](reference/C5.2.md) records qualified facts, both ambiguous IDs, direct legacy comparisons, remapped dispatch, verification and remaining per-family checks. Dynamic project flags are not builtin facts.

- Sync progress: implemented - [History](HISTORY.md#c5.2---extract-structural-traits-and-verify-legacy-property-parity)

## C5.3 - Register native families for DSL and handwritten SNEX

- Diff eligible registrations against `snex_jit_NodeLibrary.cpp` and `node_api/helpers/NativeNodeFunctionMap.cpp` by path, voices, channels and guards. Review Faust and `math.neural` exclusions, separately assessing containers, templates, host-dependent and third-party types. Add every missing eligible builtin to both paths and prove imports and processing per family.

### Acceptance

- Deliver reviewed family batches against the inventory. Verify DSL compilation and actual handwritten SNEX instantiation and processing for applicable entries. Document context-specific exclusions, not silent omissions.

## C5.4 - Migrate native help and verify API projection

- Author `/** @node factory.id ... */` at the public definition: above the concrete class or its template declaration, or above each public `using` alias for a shared implementation. For macro-generated aliases put the comment immediately before each invocation (e.g. `DEFINE_OP_NODE(mul);` and `DEFINE_MONO_OP_NODE(abs);` in `dsp_nodes/MathNodes.h`). Use the explicit qualified tag, not macro expansion or the generic class name. Move the three existing help pilots out of dedicated prose files too.
- Move reviewed `SN_DESCRIPTION` text into the source summary. Migrate dependent `getDescription()` readers, including the extraction fallback, before removing `SN_DESCRIPTION` from migrated builtins. Preserve project and third-party compatibility and docs-off builds. Keep website prose import one-time; regenerate downstream help from source. Update the C5.1 inventory help scan to cover the configured Hizywizard inputs, not just `node_docs/docs`.

- For Phases 4/5, join `base/scriptnodeList.json`, `preliminary/<factory>.<id>.json` and `output/<factory>/<id>.md` under `tools/api generator/scriptnode_enrichment/` by exact path/member. Parse frontmatter and embedded YAML. Report added, removed and unmatched IDs against live registrations.
- Draft ASCII `@node` comments per family from glossary short text, parameter tables, tags, links and reviewed mistakes. Use `glossary.parameters.<id>.desc` vs `parameter-table` groups for short vs extended text. Preserve exact endpoint kinds, convert reviewed mistakes to admonitions and consult `exploration/` for evidence. Review beside source, regenerate with Hizywizard and compare resolved help, preserving fluent exceptions.
- Reconcile the migration baselines against current C++ IDs and YAML. Review polyphony discrepancies, event routing for `dynamics.envelope_follower`, placement for `routing.global_cable`, output discrepancies and `dynamics.updown_comp.RMS`.
- Under `USE_BACKEND`, resolve path/member once for node creation and parameter hover, use short help without Markdown, retain project/missing fallback, index tags and validate related links. Export structured website fields from the same records.

### Acceptance

- Verify Hizywizard discovers class, template, alias and both math macro forms by path exactly once. Check regenerated pilot help, no duplicate builtin descriptions and no dependency on prose with docs disabled.
- Verify resolved help in HISE, LSP and the API projection against the inventory. Check the migration and regeneration cases under C5; retain reviewed exceptions such as reverb Width.

## C5 - Library-wide extraction, one-time migration and consumer coverage

- Automate inventory comparisons for missing structural facts, registrations and documentation. Collect C5.1-C5.4 evidence and run the combined regression checks below.
- After acceptance, audit remaining `ValueTreeBuilder` consumers before proposing legacy retirement. Preserve DLL output and the independent C4.1 scope. Project-scoped catalogue integration follows the native work and is not an acceptance requirement.
- Keep model and migration tests in guarded unity `.cpp` includes. Use `tools/snex_compiler/README.md` Debug workflow for focused CLI/LSP regressions. Record maintainer-run HISE builds and unit tests, UI, export, frontend/DLL and docs-off checks.

### Acceptance

- Check mono fallback vs illegal poly (`math.abs` vs reverb), fixed stereo `fx.haas`, dynamic `math.table`, zero switch counts and both registration orders for `control.intensity`/`math.intensity` and `core.table`/`math.table`.
- Reject required missing/empty handlers and advertised events with empty handlers. Check inherited `pimpl::no_processing::prepare` against the `control::input_toggle` override and both unscaled inputs; `dynamics.envelope_follower` has no event work.
- Reject duplicate YAML keys, ambiguous matches and invalid escaped C++ strings. Confirm deterministic resource regeneration and compare resolved help without lost IDs.
- Cover malformed records, prototype isolation, determinism with/without help, effective overrides, qualified IDs, dispatch, channel limits and snapshot diffs. Confirm docs-off builds acquire no new catalogue dependency.
- Before merge require both registration paths, no unexplained differences, no missing required facts and no lost IDs. Verify per-family imports and processing and record the specified maintainer checks.
