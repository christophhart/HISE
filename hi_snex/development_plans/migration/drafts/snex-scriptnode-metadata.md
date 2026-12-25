# snex-scriptnode-metadata - One catalogue for scriptnode

North Star: Give the DSL and SNEX reliable metadata across the scriptnode library, with explicit coverage gaps.

Fill the catalogue of metadata for the entire scriptnode library to allow production use of downstream consumers
like the DSL parser or SNEX library nodes.

Own roadmap M:A and C1-C4 as implemented pilots, then C5 coverage. The old unchecked A and phase order
are superseded. Phases 1/1a define the contract, 2/3 the extraction and completion checks, 4/5 the bulk
migration and release checks. Pilot evidence is not acceptance of every binding or interpreted/exported DSP.

## When to start C5

Keep the pilot evidence below. Before bulk authoring require all three handovers:

- C1 end to end, including execution with help disabled. Reconcile any missing evidence first.
- `snex-javadoc` through J-B after `snex` review R. J-C proves prose attachment on C1-C3, not bulk import.
- Graph prerequisites through deferred C4.5 from `snex-graph-dsl`, including the agreed interactive handover.
  The DSL owner handles B6 scaling comparisons, clone capacity vs active count, forwarding and broadcast
  legality. Supply missing structural facts from fixtures; do not make all editor polish a prerequisite.

Do not gate handwritten or generated network execution on C5. Keep existing C++ exporter readers unchanged.
No DSP, callback dispatch, parameter index, XML, preset, SNOB or DLL ABI changes for documentation.

## A - Structural contract to preserve

Keep `scriptnode::metadata` in `hi_dsp_library/node_docs/`, the adapter in `hi_snex/snex_docs/` and backend
extraction in `hi_scripting`. No reverse dependency, live DspNetwork, MainController, project or audio engine.
Use explicit construction off the audio thread, not static initialization order. Use guarded unity includes.

- `Helpers.{h,cpp}` builds owned `Node`, `Parameter`, `Callback`, `Factory` and `Catalogue` values. Key by
  public `factoryPath`, never bare ID or C++ spelling. Derive local IDs. Keep prototype copies independent.
  Record supported consumers, not progress; browsing roles and grouping never drive dispatch or ABI order.
- `CatalogueJSON.cpp` validates `{ schemaVersion, nodes }` with ValidatedJSON at the boundary. Sort by path,
  retain ordered lists and reject v1/v2. Require deterministic v3 reload with and without help. Report path,
  field and offending ID for duplicates, unknown annotations, bad callbacks, symbols, defaults and layouts.
- Structure: `HISE_INCLUDE_SCRIPTNODE_METADATA` or `HISE_INCLUDE_GRAPH_PREPROCESSOR`. Optional help and
  rendering: `HISE_INCLUDE_SCRIPTNODE_DOCS`. Keep `HISE_INCLUDE_SNEX_API_DOCS` and the legacy
  `HISE_INCLUDE_SCRIPTNODE_DATABASE` independent. With help off skip description lookup, resources and prose
  export. Keep frontend and project DLL defaults off. Structural validation must still work without help.

Build ordinary values, not mutable `MetadataItem::Ptr` trees or executable callbacks. Validate once at the
wire boundary; regenerate old snapshots. Expose read-only qualified lookup. The DSL derives a separate
per-use ValidatedJSON argument scheme, never shared evaluation state. No website or SNEX docs dependency.

At J handover attach generated `/** @node factory.id ... */` help by path during finalization. Fluent scalar
overrides win; keep structured exceptions and typed builders. Zstd is help only, not a second catalogue.
Version the resource independently. Round-trip short and extended help, ordered warnings/hints, examples,
tags, member descriptions and related links. Validate targets and duplicates; missing prose permits fallback.
Derive ranges and defaults from structure. Guard generated resources and fluent prose in docs unity sources.
Backend and snex_compiler enable help; playground validates graphs without it. Removing help must not change
placement, signatures, conversion or validation.

### Configuration and network projection (1/1a)

`ConfigurationSignature` orders public `ConfigurationArgument` IDs for named and positional use. Preserve
integer, number, enum, type, string and boolean kinds, allowed symbols, required values and typed defaults.
Keep quoted strings distinct from symbols. Specialization is static; a setter does not mean automation.

- Per target store qualified type and ordered `ArgumentBinding` by public ID. `TemplateParameter` counts
  injected slots; `Constructor` runs before wiring/defaults; `BeforePrepare` and `BeforeSetExternalData`
  run before each forwarded call. Verify access, lifecycle and typed translations. No code snippets.
  Omitted native defaults emit nothing. Reject interior gaps, conflicting indices and unsupported layers.
- `wrap::oversample<4, T>` binds Factor at 0 and injects one child at 1. Record access and exposed parameters;
  unknown is not transparent. Separate container fixed prefix from variadic children. Do not invent factories.
  `math.mul` exposes no voice slot; generators own injection, distinct from polyphonic legality.
- A -> B proof: reload wrapped chains, resolve both argument styles and trace detector to parameter without
  node-specific translator branches. Include `container.chain`, `core.peak`, `core.gain`, template emission
  and synthetic `test.colour` ordered BeforePrepare enum mapping. Reject unsupported emission, not silently
  dropped keys. Spectral domains and `setFFTInfo` forwarding are future context, not pilot requirements.
- C++ and SNEX can bind differently or lack a binding. Test both. Check voice/mode consistency, exactly one
  injected unary child and the container parameter policy prefix. Preserve type defaults as types. Distinguish
  explicit expansion from omitted native defaults. Use binding order within a phase, not source key order.
  Test identity vs `Soft` -> `Mode::Soft`; reject missing translations, inaccessible methods and invalid layer
  payloads. Constructor and external-data timing are contracts, not pilot emission claims. Aliases reuse the
  signature, not mutable instances or new catalogue entries. Named properties must not shift DSP positions.
- Also retain `math.add`, `math.clear`, `math.tanh` voice checks, `core.peak` scaling/wrapping, `core.gain`
  declared indices/ranges, `control.input_toggle`, `wrap.fix` channel count and `wrap.frame_x` child-only
  access. Verify declarations per target, not execution by inference. Rerun round trips after fixture fixes.
- Network is another target, not a lifecycle layer. Map exact XML attributes, nested Properties, parameter
  values and structural settings reversibly. Resolve static/dynamic alternatives after linking each instance.
  Preserve dynamic choices without cables. Separate presentation (`IsVertical` defaults true, `Comment`)
  from compilation state (`Frozen`). Keep live source maps out. Use `define` and `export`, not old `network`.
- Check `math.expr[Code:"Math.abs(input) * 2.0"]`, escapes, alias-local presentation and default omission.
  XML support implies neither SNEX registration nor raw C++ substitution. Distinguish `Bypassed`, modulation,
  send/receive, switch slots and typed external data. Never infer public slot counts from consumers.
- Check `TemplateNodeFactory::Builder::setProperty` vs `setNodeProperty` for serialization only. Nested
  `Properties/Property` uses `ID` and `Value`. `IsVertical` is a container NodeProperty; keep `NodeColour`,
  `Folded`, `ShowParameters` and leading comments. Preserve or flag `Frozen` for `compileToSnob`. Test
  applicability both ways, unknown keys, invalid enums and unchanged DSP bindings. `math.expr` C++ lowering
  needs a generated class. Keep logical keys separate from physical IDs even when factories share IDs.
  Distinguish static-only, dynamic-only and dual; check block size/index inversion as well as factor/exponent.
- B3/B4 checks: index typed slots by `ExternalData::getDataTypeName(t, true)`; omit a local index only for
  one verified slot. Retain fixed/dynamic Table, SliderPack, AudioFile, FilterCoefficients and DisplayBuffer
  sizes through reload. Resolve exact parameter IDs before unique whitespace-stripped forms; write originals.
  Link controls via exact `Value` or explicit ID. Track scaled targets, complete ranges and offline eligibility.
  Keep ms_encode/decode, ramp, sig2mod, bipolar, pma, jlinkwitzriley, fixed blocks, modchain, branch and
  soft_bypass as graph checks, not SNEX eligibility claims.
- v3 requires a native unit per parameter (`none` allowed), fixed/forward/none output rule, mode signatures
  and ordered shared-unit groups. First known wins; warn on later conflicts. PMA shares Value/Add, not Multiply.
  Separate unscaled inputs, output normalization and formatting. Unknown is not normalized. Share
  `conversion_logic::dynamic::inputRange` for `control.converter`; DSL owns compatibility, not editor tables.

Derive native units from factory formatters; review exceptions against C++ and enrichment at registration.
Range groups share raw signal and bounds, not Step. Converter is offline with unscaled input and output.
Expose via shared DSL semantics; no inferred output intervals. For consumer checks see `dsl/dsl_CableTypes.cpp`:
native beats display; unknown units suspend checks, conflicts warn, unsupported conversions fail. Matching
inherits range, default and display unit upstream, not current value or across ordinary edges. Reject cycles
and incompatible fan-out. Raw ranges use `control.minmax2norm` (only Value unscaled), not `normaliser`;
share adapters per occupied switch slot, not target. Do not change runtime scaling to remove warnings.

## C1-C4 - Evidence and checks to retain

Paired `node_docs/{metadata,docs}/` definitions and `hi_snex/unit_test/snex_GraphFoundationTests.cpp`
support pilot and v2 rejection claims (Q1: tests 1110-1153,1308-1319; `CatalogueJSON.cpp:215-221`,
`Helpers.cpp:265,500,649-657`). `tools/snex_compiler/test_cli_additions.py:120-137` rejects `network Old`;
see `dsl/dsl_Parser.cpp:196-198,276` for placement vs assembly. `graph_tests/check_templates.py:177,209`
and `test_lsp.py:395,435,448` there check structure/tooling, not B6 live editor or audio parity.

1. **C1 `fx.reverb` (Fx.cpp).** Keep Width structural but withhold prose: `reverb::setWidth` writes damping
   in `hi_dsp_library/dsp_nodes/FXNodes.cpp`. Retain generic fallback pending DSP review. In `hi_snex/`,
   `snex_docs/snex_docs_NodeLibrary.cpp` projects `snexInclude`, Class and Method; attach after registration
   via `StructType::setApiMetadata` in `snex_library/snex_jit_NodeLibrary.cpp`. Preserve per-document imports,
   pointers and MIR labels. Compare graph/native hover, completion and all ten native overloads with OpenAPI
   (`tools/snex_compiler/test_lsp.py`). Check wet-only mono/stereo `process`, Damping range/default,
   `test_stripped.py` and playground `regression/fx_reverb_process_overloads.h` for unchanged execution.
   Require distinct native signatures and exact ID/registered setter matching, not list positions. No imported
   class tokens as session builtins. OpenAPI reverb needs both docs layers and structure (`hi_snex.cpp:128-138`);
   `test_stripped.py` checks a binary built without either docs layer. Playground covers both overloads.
2. **C2 `control.xfader` (Control.cpp).** Use `faders::dynamic::getFaderModes()`, exact XML choices including
   `"Cosine Half"`, resolved `faders::switcher`, bounds and defaults. Count immediate slots including `_`,
   enforce editor 2..8 despite DSP index 8. Exact then unique compact aliases. `ChoiceBindings.snex` checks
   `Type:LP` vs `Type:0` for verified zero-based unit steps; retain numeric XML. No native binding implied.
   Check `control.xfader[Mode:Linear, NumParameters:2]` against inferred count; reject conflicts, ineligible
   targets and out-of-bounds slots. Verify order and empty groups.
3. **C3 `envelope.ahdsr` (Envelope.cpp).** Preserve ordered CV/Gate outputs and distinct Gate input help
   (`EnvelopeEndpoints.snex`). Reload lifecycle, polyphony, placement, audio, events and control facts.
   Auto-place only confirmed outside-path controls processing neither audio nor events. Unknown is not false.
   Share envelope base labels with runtime registration; own a qualified copy, never read the bare-ID registry.
4. **C4 `wrap.oversample`.** `hi_dsp_library/dsl/dsl_Linker.cpp` and `dsl_NetworkReader.cpp` map fixed
   factor/exponent paths and dynamic `Oversampling` both ways. Retain `FilterType` and matched display labels
   in `Oversampling.snex`. Do not infer DSP equivalence from XML.

## Extraction audit (2/3)

Start at `hi_dsp_library/node_api/nodes/OpaqueNode.h::create<T>()`, `prototypes::check`, `nodes/Base.h`
and `dsp_nodes/CableNodeBaseClasses.h`. Compare effective wrappers against `HiseNodeFactory.cpp`,
`api/StaticNodeWrappers.h` and `NodeFactory::createNode` in `api/DspNetwork.cpp` under
`hi_scripting/scripting/scriptnode/` (factory in `node_library/`). Reuse traits without creating OpaqueNode.

- `Factory::node<T>()` copies safe `createParameters` results, never callbacks or global constructor effects.
  Use reviewed path snapshots for unconstructible templates. Check mono fallback vs illegal poly (`math.abs`
  vs reverb), fixed stereo `fx.haas`, dynamic `math.table`, zero switch counts and both registration orders
  for `control.intensity`/`math.intensity` and `core.table`/`math.table`.
- Use `T::getStaticId()` and guarded `T::getDescription()` where available. Copy before temporary destruction;
  constructor registrations are not authoritative. Use shared ordinary XML defaults, not per-DSP schemes.
  `polyphonic_base` optionally routes events; `T<1>::isPolyphonic()` cannot distinguish shared mono, separate
  poly and `wrap::illegal_poly`. `math.abs` still uses SNEX voice templates. Apply registration `wrap::fix`
  and `wrap::data`; raw `routing.global_cable` may differ from compiled DSP. Preserve `hasTail` and
  `suspendedOnSilence` as optional traits, not false by default.
- Check `pimpl::no_processing`, `parameter_node_base<T>`, `no_parameter`, `no_mod_normalisation` and
  `templated_mode` independently. Supply hidden constructor facts (unscaled IDs, mode namespace) explicitly.
  Control, outside-path, poly and event flags are independent. Neither method presence nor `ModulationTargets`
  proves outputs. Check `control.xy` X/Y and dynamic `control.branch_cable`/`control.sliderbank` even at zero.
- Copy `ParameterData.h` POD ranges, skew, inversion, step, declared default, converter, names and groups.
  Preserve declared index before `OpaqueNode::fillParameterList` sorting and dense assignment. Check sparse,
  reordered and modulation-remapped calls. Match exact IDs and real setters; reject sanitized collisions.
  Offer named help without `Parameters` enum until numeric dispatch is proven. Current value is not default.
  See `node_api/helpers/ParameterData.h` (`parameter::data`, `parameter::pod`, page and subgroup) and
  `node_api/nodes/OpaqueNode.cpp`. Stable-sort by `info.index`; retain it and dense vector offset on reload.
  Check remapping in `create<T>()`. Neither index alone proves numeric dispatch.
- Share callback prototypes for lifecycle, block/frame, events, modulation, external data, parameter creation,
  external modulation info and setters. Separate required lifecycle from unknown/implemented/no-op. Audit
  `node_api/helpers/node_macros.h`, handwritten bodies, hidden templates and actual declaring classes.
  `SN_EMPTY_MOD` also affects normalization. Require annotations for ambiguity. Reject required missing/empty
  handlers and advertised events with empty handlers. Check inherited `pimpl::no_processing::prepare` against
  `control::input_toggle` override and both unscaled inputs; `dynamics.envelope_follower` has no event work.

  Preserve canonical argument IDs, type refs, return type, template parameters and general help. Resolve links
  in consumers; use actual SNEX overloads. Include `initialise`, `prepare`, `reset`, `process`, `processFrame`,
  `handleHiseEvent`, `handleModulation`, `setExternalData`, `createParameters`, `createExternalModulationInfo`.
  Express prepare-before-process explicitly, not via JSON optional/default fields. Macro markers must preserve
  signatures; inherited flags and missing macros prove nothing. Review out-of-line definitions and wrappers;
  report unresolved cases separately. Initial `dsp_nodes` scan: 152 `SN_EMPTY_*` uses, 19 handwritten empties,
  five `handleModulation` false bodies (occurrences, not nodes). No mechanical no-op substitutions.

## C5 - One migration, then consumer coverage (4/5)

1. Replace remaining pilot exceptions with declarative contracts. Under `tools/api generator/scriptnode_enrichment/`
   join `base/scriptnodeList.json`, `preliminary/<factory>.<id>.json` and `output/<factory>/<id>.md` by exact
   path/member. Parse frontmatter and embedded YAML, not prose regex. Reject duplicate keys, ambiguous matches
   and invalid escaped C++ strings. Report added, removed and unmatched IDs against live registrations.
2. Draft ASCII `@node` comments per family from glossary short text, parameter tables, tags, links and mistakes.
   Review beside source, regenerate with Hizywizard and compare resolved help. Keep fluent exceptions. Never
   import guessed facts or website order. Tutorials and media stay website-side. No recurring importer.
   Use `glossary.parameters.<id>.desc` vs `parameter-table` groups for short vs extended text; preserve exact
   endpoint kinds, convert reviewed mistakes to admonitions and consult `exploration/` for evidence. Exclude
   graphs, CPU estimates and `llmRef`. Never promote preliminary flags, ranges, modes or defaults. Require
   deterministic resource regeneration; no dataset build/runtime dependency or export-to-import feedback.

   Review baselines, not quotas:
   - 194 paths (15 templates), 392 parameters on 152 paths. Base/preliminary ID sets match but 21 orders
     differ. Initial scan 347 short, 390 long, 392 combined; confirm via YAML against current C++ IDs.
   - 11 base/preliminary poly differences (ten mono math operations and `core.snex_node`); website vs
     preliminary 13. Check event routing for `dynamics.envelope_follower` and placement for `routing.global_cable`.
   - 23 output differences: seven switches lack `ModulationTargets`; 16 clone/pack/dynamics cases have that
     child but no preliminary output. `dynamics.updown_comp.RMS`: declared and base 1, preliminary 0.

3. Diff eligible registrations against `snex_jit_NodeLibrary.cpp` and `node_api/helpers/NativeNodeFunctionMap.cpp`
   by path, voices, channels and guards, not historical 32-name totals. Review Faust and `math.neural` exclusions.
   Separate graph, compiled network and standalone eligibility. Review containers, templates, host-dependent
   and third-party types separately. Add every missing eligible builtin to both paths; prove imports and
   processing per family. Under `USE_BACKEND` resolve path/member once for node creation and parameter hover,
   use short help without Markdown, retain project/missing fallback, index tags and validate related links.
   Export structured website fields from the same records.
4. Before merge require both registration paths, no unexplained differences, missing required facts or lost IDs.
   Record maintainer HISE, UI, export, frontend/DLL and docs-off checks. Keep legacy database, default trees,
   REST undo and overlays. `ValueTreeBuilder` parity and opt-in third-party DLL records need separate approval.

Keep model and migration tests in guarded unity `.cpp` includes. Cover malformed records, prototype isolation,
determinism with/without help, effective overrides, qualified IDs, dispatch, channel limits and snapshot diffs.
Use `tools/snex_compiler/README.md` Debug workflow for focused CLI/LSP regressions. Confirm docs-off builds
acquire no new catalogue dependency. HISE builds and unit tests remain maintainer-run.

### Compatibility reference only (outside C5)

- `hi_dsp_library/node_api/helpers/node_ids.h` (`CustomNodeProperties`, `NodeDatabase`) and
  `hi_snex/snex_cpp_builder/snex_jit_ValueTreeBuilder.{h,cpp}`: `getIdFromValueTree` drops the factory.
  Never seed qualified facts from it. Compare serialized content, not byte counts, and generated C++ for
  routing, modes, voice layout and unscaled inputs. Preserve dynamic registrations and project overrides.
- `IsPolyphonic` vs `TemplateArgumentIsPolyphonic`: direct vs nested voice slots. `UseUnnormalisedModulation`
  mixes output and input IDs (snapshot four true, 12 arrays). `HasModeTemplateArgument` uses `setModeNamespace`,
  not `addModOutput` names. `HasFixedParameters` means container layout, not channels. Keep `IsCloneCableNode`,
  `IsRoutingNode`, `IsPublicMod`, `UseRingBuffer`, `NeedsModConfig` and fixed/dynamic runtime targets distinct.
  `IsOptionalSnexNode` means embedded script, not import eligibility. Network `AllowCompilation` differs from
  `UncompileableNode` (snapshot `analyse.specs`, `routing.global_send`, `routing.global_receive`).
- `DspNetwork::createAllNodesOnce` captures default ValueTrees and option converters. Copied trees feed
  `hi_backend/backend/ai_tools/RestServerUndoManager*.cpp`. Cold export equivalence without node warm-up
  would not prove tree replacement: children, defaults, connections and overrides must round-trip too.
- DLL boundary: only negotiated versioned bytes copied to host before unload, host validation and older-DLL
  fallback. No JUCE objects or heap ownership across it. No change commissioned here.

## Future document relationships

- `maintains` [guidelines/snex/graph-pipeline.md](../../../../guidelines/snex/graph-pipeline.md) for metadata.
- `references` [guidelines/snex/graph-dsl.md](../../../../guidelines/snex/graph-dsl.md) for consumer syntax.

Context, not gates: [C source](../../migration_payload/SCRIPTNODE_METADATA_PLAN.md), [roadmap](snex.md),
[ownership](../ARCHITECTURE.md), [inventory C](../INVENTORY.md) and [Q1 evidence](../CLAIM_RESEARCH.md).
