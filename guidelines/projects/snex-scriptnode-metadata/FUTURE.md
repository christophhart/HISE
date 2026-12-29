# Outstanding work - snex-scriptnode-metadata

### Outstanding notes

- External C5 bulk-authoring handovers: `snex-javadoc` through J-B after `snex` review R, and `snex-graph-dsl` through deferred C4.5 including the agreed interactive handover. J-C proves prose attachment on C1-C3, not bulk import. The DSL owner handles B6 scaling comparisons, clone capacity vs active count, forwarding and broadcast legality. All editor polish is not a prerequisite. See [roadmap](../../../hi_snex/development_plans/migration/drafts/snex.md) and [ownership](../../../hi_snex/development_plans/migration/ARCHITECTURE.md).
- Future document relationships: maintain [guidelines/snex/graph-pipeline.md](../../snex/graph-pipeline.md) for metadata; reference [guidelines/snex/graph-dsl.md](../../snex/graph-dsl.md) for consumer syntax.
- Spectral domains and `setFFTInfo` forwarding are future context, not pilot requirements. Width prose awaits separate DSP review.
- C4.1 owns scoped headless `ValueTreeBuilder` integration outside C5. General DLL exporter migration and opt-in third-party DLL records still require separate approval. `hi_dsp_library/node_api/helpers/node_ids.h` (`CustomNodeProperties`, `NodeDatabase`) and `hi_snex/snex_cpp_builder/snex_jit_ValueTreeBuilder.{h,cpp}` are compatibility references. `getIdFromValueTree` drops the factory; never seed qualified facts from it. Compare serialized content, not byte counts, and generated C++ for routing, modes, voice layout and unscaled inputs.
- Legacy distinctions: `IsPolyphonic` vs `TemplateArgumentIsPolyphonic` means direct vs nested voice slots. `UseUnnormalisedModulation` mixes output and input IDs (snapshot four true, 12 arrays). `HasModeTemplateArgument` uses `setModeNamespace`, not `addModOutput` names. `HasFixedParameters` means container layout, not channels. Keep `IsCloneCableNode`, `IsRoutingNode`, `IsPublicMod`, `UseRingBuffer`, `NeedsModConfig` and fixed/dynamic runtime targets distinct. `IsOptionalSnexNode` means embedded script, not import eligibility. Network `AllowCompilation` differs from `UncompileableNode` (snapshot `analyse.specs`, `routing.global_send`, `routing.global_receive`).
- `DspNetwork::createAllNodesOnce` captures default ValueTrees and option converters. Copied trees feed `hi_backend/backend/ai_tools/RestServerUndoManager*.cpp`. Cold export equivalence without node warm-up would not prove tree replacement; children, defaults, connections and overrides must round-trip too.
- No DLL change is commissioned. Any separately approved boundary would require negotiated versioned bytes copied to the host before unload, host validation and older-DLL fallback, with no JUCE objects or heap ownership crossing the boundary.

## A - Structural catalogue, configuration and network projection

- Reconcile the remaining declaration, binding and projection checks against the pilot evidence. Verify C++ and SNEX independently; a declaration is not execution evidence. Rerun round trips after fixture fixes.
- Verify target access, lifecycle, typed translations, voice/mode consistency, exactly one injected unary child and container parameter policy prefix. Check `math.add`, `math.clear`, `math.tanh` voice declarations, `core.peak` scaling/wrapping, `core.gain` declared indices/ranges, `control.input_toggle`, `wrap.fix` channel count and `wrap.frame_x` child-only access.
- Check reversible network serialization against `TemplateNodeFactory::Builder::setProperty` vs `setNodeProperty`, including applicability in both directions. Check block size/index inversion as well as factor/exponent.
- Retain the B3/B4 structural fixture checks for typed slots, ranges, scaled targets, offline eligibility and graph-only cases. Supply missing structural facts from fixtures to the graph owner.

### Acceptance

- A -> B proof: reload wrapped chains, resolve named and positional arguments, and trace detector to parameter without node-specific translator branches. Include `container.chain`, `core.peak`, `core.gain`, template emission and synthetic `test.colour` ordered BeforePrepare enum mapping. Reject unsupported emission rather than dropping keys.
- Test differing or absent C++ and SNEX bindings, type defaults, explicit expansion vs omitted native defaults, binding order vs source key order, identity vs `Soft` -> `Mode::Soft`, and rejection of missing translations, inaccessible methods, interior gaps, conflicting indices and invalid layer payloads. Constructor and external-data timing are contracts, not pilot emission claims.
- Check `math.expr[Code:"Math.abs(input) * 2.0"]`, escapes, alias-local presentation, default omission, unknown keys, invalid enums and unchanged DSP bindings. Preserve or flag `Frozen` for `compileToSnob`. Check static-only, dynamic-only and dual alternatives, including dynamic choices without cables.
- Reload fixed/dynamic Table, SliderPack, AudioFile, FilterCoefficients and DisplayBuffer sizes. Check exact parameter IDs before unique whitespace-stripped forms, writing originals; link controls by exact `Value` or explicit ID. Retain ms_encode/decode, ramp, sig2mod, bipolar, pma, jlinkwitzriley, fixed blocks, modchain, branch and soft_bypass as graph checks, not SNEX eligibility claims.
- Verify deterministic v3 reload with and without help, rejection of v1/v2 and diagnostics identifying path, field and offending ID for duplicates, unknown annotations, bad callbacks, symbols, defaults and layouts.

## C1 - End-to-end fx.reverb metadata and SNEX pilot

- Reconcile missing end-to-end evidence before bulk authoring, particularly execution with help disabled.
- Compare graph/native hover, completion and all ten native overloads with OpenAPI using `tools/snex_compiler/test_lsp.py`.
- Check wet-only mono/stereo `process`, Damping range/default, `test_stripped.py` and playground `regression/fx_reverb_process_overloads.h` for unchanged execution.

### Acceptance

- Distinct native signatures and exact ID/registered setter matching, not list positions. Preserve per-document imports, pointers and MIR labels; imported class tokens must not become session builtins.
- Both playground overloads and the stripped configuration retain execution behavior. Width remains structural with generic fallback pending DSP review.

## C2 - control.xfader choices and switch-slot pilot

- Verify `faders::dynamic::getFaderModes()`, exact XML choices including `"Cosine Half"`, resolved `faders::switcher`, bounds and defaults.
- Verify inferred slot count, ordering, empty groups and exact then unique compact aliases. No native binding is implied.

### Acceptance

- Check `control.xfader[Mode:Linear, NumParameters:2]` against inferred count; count immediate slots including `_`. Enforce editor 2..8 despite DSP index 8. Reject conflicts, ineligible targets and out-of-bounds slots.
- Preserve numeric XML for verified choice bindings.

## C3 - envelope.ahdsr endpoint and placement pilot

- Verify ordered CV/Gate outputs and distinct Gate input help. Reload lifecycle, polyphony, placement, audio, events and control facts.
- Verify envelope base labels are shared with runtime registration while the catalogue owns a qualified copy, without reading the bare-ID registry.

### Acceptance

- Auto-place only confirmed outside-path controls processing neither audio nor events. Unknown is not false.
- Preserve endpoint ordering and input/output distinctions through reload.

## C4 - wrap.oversample reversible network pilot

- Verify fixed and dynamic round trips, `FilterType` and matched display labels in `Oversampling.snex`.

### Acceptance

- Preserve both projection directions and distinguish fixed factor/exponent from dynamic `Oversampling`. XML correspondence is not evidence of DSP equivalence.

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

## C5 - Library-wide extraction, one-time migration and consumer coverage

- Before bulk authoring, reconcile C1 end-to-end evidence and obtain the external J and graph handovers recorded in followUp. Replace remaining pilot exceptions with declarative contracts.
- Apply the Phases 2/3 extraction audit starting at `hi_dsp_library/node_api/nodes/OpaqueNode.h::create<T>()`, `prototypes::check`, `nodes/Base.h` and `dsp_nodes/CableNodeBaseClasses.h`. Compare effective wrappers against `node_library/HiseNodeFactory.cpp`, `api/StaticNodeWrappers.h` and `NodeFactory::createNode` in `api/DspNetwork.cpp` under `hi_scripting/scripting/scriptnode/`. Reuse traits without creating OpaqueNode.
- Audit `Factory::node<T>()` safe `createParameters` copying, `T::getStaticId()`, guarded `T::getDescription()` and reviewed path snapshots for unconstructible templates. Check registration `wrap::fix` and `wrap::data`, raw `routing.global_cable` vs compiled DSP, optional `hasTail` and `suspendedOnSilence`, and optional event routing by `polyphonic_base`. Distinguish shared mono, separate poly and `wrap::illegal_poly` beyond `T<1>::isPolyphonic()`; `math.abs` still uses SNEX voice templates.
- Audit `pimpl::no_processing`, `parameter_node_base<T>`, `no_parameter`, `no_mod_normalisation` and `templated_mode` independently. Supply hidden constructor facts such as unscaled IDs and mode namespace explicitly. Check `control.xy` X/Y and dynamic `control.branch_cable`/`control.sliderbank` even at zero.
- Audit `node_api/helpers/ParameterData.h` (`parameter::data`, `parameter::pod`, page and subgroup), `node_api/nodes/OpaqueNode.cpp`, `OpaqueNode::fillParameterList` and remapping in `create<T>()`. Copy POD ranges, skew, inversion, step, declared default, converter, names and groups. Stable-sort by `info.index`, retaining declared index and dense vector offset through reload. Check sparse, reordered and modulation-remapped calls, exact IDs, real setters and sanitized collisions.
- Audit shared callback prototypes, `node_api/helpers/node_macros.h`, actual declaring classes, inherited implementations, hidden templates, wrappers, handwritten and out-of-line bodies. Include `initialise`, `prepare`, `reset`, `process`, `processFrame`, `handleHiseEvent`, `handleModulation`, `setExternalData`, `createParameters`, `createExternalModulationInfo` and setters. Check `SN_EMPTY_MOD` normalization effects. Annotate ambiguity and report unresolved cases separately.
- For Phases 4/5, join `base/scriptnodeList.json`, `preliminary/<factory>.<id>.json` and `output/<factory>/<id>.md` under `tools/api generator/scriptnode_enrichment/` by exact path/member. Parse frontmatter and embedded YAML. Report added, removed and unmatched IDs against live registrations.
- Draft ASCII `@node` comments per family from glossary short text, parameter tables, tags, links and reviewed mistakes. Use `glossary.parameters.<id>.desc` vs `parameter-table` groups for short vs extended text. Preserve exact endpoint kinds, convert reviewed mistakes to admonitions and consult `exploration/` for evidence. Review beside source, regenerate with Hizywizard and compare resolved help, preserving fluent exceptions.
- Reconcile the migration baselines against current C++ IDs and YAML. Review polyphony discrepancies, event routing for `dynamics.envelope_follower`, placement for `routing.global_cable`, output discrepancies and `dynamics.updown_comp.RMS`.
- Diff eligible registrations against `snex_jit_NodeLibrary.cpp` and `node_api/helpers/NativeNodeFunctionMap.cpp` by path, voices, channels and guards. Review Faust and `math.neural` exclusions, separately assessing containers, templates, host-dependent and third-party types. Add every missing eligible builtin to both paths and prove imports and processing per family.
- Under `USE_BACKEND`, resolve path/member once for node creation and parameter hover, use short help without Markdown, retain project/missing fallback, index tags and validate related links. Export structured website fields from the same records.
- Keep model and migration tests in guarded unity `.cpp` includes. Use `tools/snex_compiler/README.md` Debug workflow for focused CLI/LSP regressions. Record maintainer-run HISE builds and unit tests, UI, export, frontend/DLL and docs-off checks.

### Acceptance

- Check mono fallback vs illegal poly (`math.abs` vs reverb), fixed stereo `fx.haas`, dynamic `math.table`, zero switch counts and both registration orders for `control.intensity`/`math.intensity` and `core.table`/`math.table`.
- Reject required missing/empty handlers and advertised events with empty handlers. Check inherited `pimpl::no_processing::prepare` against the `control::input_toggle` override and both unscaled inputs; `dynamics.envelope_follower` has no event work.
- Reject duplicate YAML keys, ambiguous matches and invalid escaped C++ strings. Confirm deterministic resource regeneration and compare resolved help without lost IDs.
- Cover malformed records, prototype isolation, determinism with/without help, effective overrides, qualified IDs, dispatch, channel limits and snapshot diffs. Confirm docs-off builds acquire no new catalogue dependency.
- Before merge require both registration paths, no unexplained differences, no missing required facts and no lost IDs. Verify per-family imports and processing and record the specified maintainer checks.
