# Scriptnode metadata implementation plan

Status: planned. First milestone: one native node (`fx.reverb`) documented end to end in SNEX autocomplete.
All paths are relative to the repository root. Proposed APIs below are illustrative C++17, not existing symbols.

## Goal and scope

Define each public scriptnode node once as a machine-readable record. Generate structural facts from C++ and
registration, then add reviewed descriptions and semantics. Use the same records for SNEX imports, the website,
HISE node search and tooltips, graph validation and C++ export. Reading the builtin catalogue must not require a
`DspNetwork`, a `MainController`, a loaded project or a running audio engine.

Before merging to main, register every eligible builtin in SNEX. Record supported consumers, not implementation
progress. Derive missing registrations by set difference. Do not equate every graph entry with a standalone DSP
type: containers, templates, host-dependent nodes and third-party nodes need separate treatment.

Do not change DSP behaviour, callback dispatch, parameter indices or the DLL ABI as a side effect of adding docs.
Do not remove the existing database until its non-documentation responsibilities have replacements.

## Architecture

```text
DSP type + factory binding + reviewed annotations
    -> value-type builder -> validate -> versioned node catalogue
        |-- hi_snex: SNEX class/method metadata, autocomplete and API export
        |-- hi_backend / hi_scripting: search, tooltips and graph diagnostics
        |-- website: structured reference fields
        `-- cppgen: qualified property lookup alongside legacy ValueTrees
```

Put the model, schema, builder and builtin definitions in `hi_dsp_library/node_docs/`. `hi_snex` already includes
`hi_dsp_library`; do not introduce a reverse dependency. Put the SNEX adapter in `hi_snex/snex_docs/` and keep
backend-only graph extraction in `hi_scripting`. Include new sources through the corresponding module unity files.

Add `HISE_INCLUDE_SCRIPTNODE_METADATA` in `hi_dsp_library/hi_dsp_library.h`, defaulting on for backend and
standalone authoring tools, off for frontend and project DLL builds. Guard SNEX documentation integration with
both this flag and `HISE_INCLUDE_SNEX_API_DOCS`. Do not tie native function registration to documentation flags.
Keep `HISE_INCLUDE_SCRIPTNODE_DATABASE` independent during migration. No strings, catalogue construction or
validation on the audio thread. No static registration dependent on translation unit initialization order.

## Phase 1 - Build the record and one factory

1. Add `node_docs/Helpers.h` and `Helpers.cpp` in `scriptnode::docs`. Define `Node`, `Parameter`, `Callback`,
   `Factory` and `Catalogue` as owned values. Use ordinary C++ data while authoring. Materialize `ValidatedJSON`
   once at the boundary, not a mutable `MetadataItem::Ptr` tree copied between fluent calls.
2. Define one shared `ValidatedJSON` schema for `{ schemaVersion, nodes }`, initially version 1. Use `factoryPath`
   as the unique key, e.g. `fx.reverb`. Derive local ID and factory from that path. Sort records by path for
   deterministic output. Preserve ABI order in lists. Fail validation with the path, field and offending ID.
3. Implement `Factory::node<T>()` using `T::getStaticId()` and `T::getDescription()` where available. Inspect
   the effective wrapped type as well as the DSP class. Construct a temporary node only for safe extraction
   such as `createParameters(list)`. Copy owned values before destruction. Do not retain pointers or callbacks.
   Constructors can register global properties; do not use that global state as the authority for a record.
4. Provide a path-based entry for graph-only types and templates that cannot be constructed this way. Accept
   reviewed data from the backend snapshot for those entries. Never instantiate a live graph in the compiler.
5. Add `node_docs/node_docs_Fx.cpp` and explicitly call its registration function from the catalogue builder.
   Later mirror the other DSP families in separate files. Do not add a `createScheme()` method to every DSP class.

Target authoring syntax (the builder owns the returned values; callback prototypes are shared):

```cpp
void registerFx(Catalogue& catalogue)
{
	auto& factory = catalogue.factory("fx");
	factory.add(factory.node<fx::reverb>()
		.withConsumers({ Consumer::Graph, Consumer::CompiledNetwork, Consumer::Snex })
		.withDescription("A Freeverb-style reverb with a fully wet output.")
		.withCallback(Callback::Process, "Applies reverb in place without mixing in the dry signal.")
		.withParameter("Damping", "High-frequency absorption in the reverb tail.",
			"Higher values make high frequencies decay faster than low frequencies.")
		.withParameter("Size", "Room size controlling the length of the reverb tail.")
		.withWarning("Use a parallel dry path to control the wet mix."));
}
```

This abbreviated example omits `Width` deliberately. `hi_dsp_library/dsp_nodes/FXNodes.cpp::reverb::setWidth`
currently assigns `p.damping`. Keep the parameter in the extracted list, flag the mismatch for review and do not
silently fix the DSP or publish an unverified claim. Missing text falls back to generic help during migration.

**Exit:** serialize and reload `fx.reverb` without HISE. Reject duplicate paths, duplicate parameter IDs, unknown
annotations and invalid callback IDs. Two builders based on the same prototype must not mutate each other.

## Phase 2 - Implement extraction and validation rules

### Record fields and owners

| Field | Source and invariant |
|---|---|
| `factoryPath: string` | Public registration, not the C++ type spelling. Never key by bare ID. |
| `consumers: set` | Supported graph, compiled network and SNEX uses for the build. No planned status. |
| `role: enum` | Authored browsing role: processor, control source, container, utility or analysis. Never dispatch on it. |
| `bindings` | Graph voice policy, fixed channel count, SNEX voice form and supported mono/stereo/dynamic signatures. |
| `outsideSignalPath`, `isControlNode` | Infer independently from helper bases and graph binding. |
| `processesHiseEvents` | Routing contract from actual flag or binding; not inferred from polyphony alone. |
| `hasTail`, `suspendedOnSilence` | Optional declared traits. Missing information is not false. |
| `parameters[]` | Declared index, dense index, ID, range, default, formatting, scaling and authored text. |
| `properties[]` | Non-automatable graph properties, types, defaults and valid choices. Keep separate from parameters. |
| `externalData[]` | Table, SliderPack, AudioFile, FilterCoefficients and DisplayBuffer slot counts or dynamic sizing. |
| `outputs[]` | Modulation, cable or switch outputs; names, scaling and fixed or dynamic count. |
| `callbacks` | Shared prototype ID plus effective implementation, lifecycle requirements and node-specific help. |
| `codegen` | Template, routing, runtime target and exporter requirements listed in phase 6. |
| `description`, `tags`, `seeAlso`, `warnings`, `examples` | Reviewed text and links. Keep short help usable without Markdown rendering. |
| `variantGroup`, `parameterGroups` | Optional presentation only. Never change binding order. |

### Types and registrations

Start with `hi_dsp_library/node_api/nodes/OpaqueNode.h::create<T>()`, `prototypes::check`, `nodes/Base.h` and
`hi_dsp_library/dsp_nodes/CableNodeBaseClasses.h`. Reuse trait checks without constructing an `OpaqueNode` just
for docs. Inspect `hi_scripting/scripting/scriptnode/node_library/HiseNodeFactory.cpp`, `api/StaticNodeWrappers.h`
and `NodeFactory::createNode` in `api/DspNetwork.cpp` for the effective graph contract.

- `polyphonic_base` registers a voice property and optionally event routing. `T<1>::isPolyphonic()` describes
  one instantiation. Distinguish shared mono fallback, separate poly implementation and explicitly illegal poly.
  `fx.reverb` has a `wrap::illegal_poly` entry. `math.abs` uses graph mono fallback but SNEX voice templates.
- Detect `pimpl::no_processing`, `parameter_node_base<T>`, `no_parameter`, `no_mod_normalisation` and
  `templated_mode` independently. Capture constructor arguments such as unscaled input IDs and mode namespace
  explicitly when traits cannot expose them. A control node can be polyphonic and outside the signal path.
- Apply `wrap::fix` and `wrap::data` constraints from registration. Check `fx.haas` (stereo) and `math.table`
  (dynamic table). A raw graph registration may differ from the compiled DSP type, e.g. `routing.global_cable`.
- Do not infer outputs from `ModulationTargets` or method presence alone. Preserve named switch outputs such as
  `control.xy` X/Y and variable counts such as `control.branch_cable` and `control.sliderbank` even at zero.

### Parameters

Read `parameter::data` and `parameter::pod` in `hi_dsp_library/node_api/helpers/ParameterData.h`. Copy min, max,
step, skew, inversion, declared default, converter, value names, page and subgroup. Never replace a missing default
with the current value. Keep unscaled input flags separate from output normalisation.

Match `OpaqueNode::fillParameterList` in `node_api/nodes/OpaqueNode.cpp`: preserve declared indices before sorting
and assigning dense indices. Account for modulation remapping in `create<T>()`. Check the native setter's sanitized
name and real binding independently. Reject collisions after sanitization. Only expose a SNEX `Parameters` enum
if the numeric mapping to actual parameter calls is proven, including sparse and reordered cases. Otherwise ship
named setter help without an enum. Never derive indices from website order.

### Callback prototypes and no-ops

Define the shared catalogue once for initialise, prepare, reset, process, processFrame, handleHiseEvent,
handleModulation, setExternalData, createParameters, createExternalModulationInfo and parameter setters. Store
canonical argument IDs, type references, return type, template parameters and general help. Resolve type links
in the consumer. Use actual SNEX overloads rather than regenerating callable signatures from prose.

Represent unknown, implemented and no-op separately from a requirement such as prepare-before-process. Do not
encode these as JSON `optional`, `defaultValue` or a magic string. Add explicit authoring only for non-inferable
contracts, e.g. `.requiresCallback(Callback::Prepare)`.

1. Audit `hi_dsp_library/node_api/helpers/node_macros.h`. Initial source scan of `dsp_nodes` found 152
   `SN_EMPTY_*` uses, 19 handwritten empty bodies and five `handleModulation` bodies returning false. Review
   out-of-line definitions and wrappers separately. These are source occurrences, not node counts.
2. Add metadata to empty macros without changing signatures. Detect the effective declaring class, not an
   inherited boolean. Prove this first on `pimpl::no_processing::prepare` and the real virtual override in
   `control::input_toggle`. Test hidden template methods too. If detection is ambiguous, require an explicit
   annotation before using the result for validation. Do not infer implemented from absence of a macro.
3. Convert equivalent handwritten no-ops only after review. `SN_EMPTY_MOD` also defines a normalisation method.
   Preserve existing behaviour. Reject advertised event processing with a known empty effective handler and
   required callbacks that are absent or empty. Report unresolved cases separately. Do not change runtime dispatch.

**Exit:** add `control.input_toggle` as the second prototype. Verify both unscaled inputs, inherited no-ops and
real prepare override. Check `dynamics.envelope_follower` has no event processing. Cover both factory orders for
`control.intensity` / `math.intensity` and `core.table` / `math.table`.

## Phase 3 - Prove SNEX autocomplete before bulk migration

1. Add a projection in `hi_snex/snex_docs/` using existing `Class`, `Method` and `DocumentationContext` from
   `Helpers.h`. Use the same definitions for catalogue and autocomplete. Attach class metadata to the registered
   `StructType` and use `FunctionData` documentation for the actual callback and setter overloads.
2. In `hi_snex/snex_library/snex_jit_NodeLibrary.cpp`, look up the record by qualified path. Extend `addMethod`
   after `ScriptnodeCallbacks::getPrototype` and before member insertion. In `addParameterCallbacks`, replace
   generic setter text when a verified match exists. Preserve fallback help and all function pointers, MIR
   labels and channel-specific argument types. Expose only methods that the binding actually provides.
3. Add focused catalogue and autocomplete checks using the existing SNEX documentation test patterns in
   `hi_snex/unit_test/snex_jit_DiagnosticsParserTest.cpp` and `tools/snex_compiler/test_lsp.py`. Verify a real
   import of `fx::reverb`, completion on `obj.process` and `obj.setDamping`, and the standalone API export.

**Exit:** mono and stereo `process` show the wet-only behaviour and retain distinct signatures. Damping help
shows the correct native range and default. With docs disabled the same source compiles and executes unchanged.
Do not start bulk authoring until this works. Only the reverb subset of phase 2 is required for this milestone.

## Phase 4 - Import the existing website dataset once

Use `tools/api generator/scriptnode_enrichment/` as migration input, never a build or runtime dependency.

1. Add a one-time importer beside the dataset. Join `base/scriptnodeList.json`, `preliminary/<factory>.<id>.json`
   and `output/<factory>/<id>.md` by exact path. Parse frontmatter and embedded YAML blocks, not prose or regex
   alone. Match parameters by exact ID. Fail on duplicate keys, ambiguous matches and invalid generated C++ strings.
2. Import short help from `glossary.parameters.<id>.desc`, long help from `parameter-table` groups, then reviewed
   descriptions, tags, related links and common mistakes. Escape strings and normalize to ASCII. Use `exploration/`
   for source evidence. Keep tutorials, graphs, CPU estimates, screenshots and `llmRef` website-side.
3. Generate reviewable per-family builder definitions. Do not import preliminary booleans, ranges, ABI order,
   defaults or guessed mode choices as facts. Report added, removed and unmatched nodes against live registrations.
   After review, the C++ records own the shared fields. Export those fields to the website, not back into the importer.

Migration baselines, not hardcoded release counts:

| Snapshot comparison | Expected review work |
|---|---|
| 194 paths including 15 templates; 392 parameters on 152 paths | All base and preliminary ID sets match; 21 orders differ. |
| Initial text scan: 347 short, 390 long, 392 combined matches | Confirm with YAML parsing and current C++ IDs. |
| 11 base/preliminary polyphony differences | Ten mono-registered math operations plus `core.snex_node`. Website vs preliminary differs on 13 paths. |
| One event and one signal-path difference | `dynamics.envelope_follower` and `routing.global_cable`; review the actual binding. |
| 23 output differences | Seven switch nodes without `ModulationTargets`; 16 clone, pack and dynamics cases with the child but no preliminary output. |
| `dynamics.updown_comp.RMS` | Preliminary says 0; C++ and base say 1. Use the declared default. |

## Phase 5 - Complete consumer coverage

- Compare eligible SNEX entries against `hi_snex/snex_library/snex_jit_NodeLibrary.cpp` and
  `hi_dsp_library/node_api/helpers/NativeNodeFunctionMap.cpp`. Both currently list the same 32 node names.
  Compare path, voice form and channel masks, not just totals. Use actual build guards. Review exclusions such as
  Faust and `math.neural` explicitly. Add missing supported nodes family by family with import and processing tests.
  Require zero unexplained differences before merge. Do not store planned, pending or registration progress fields.
- In backend node creation and parameter hover code, resolve the path and parameter ID once, use the short text,
  and retain existing fallback for project nodes and missing records. Add tags to search and validate related links.
  Feed the website structured export from the same catalogue. Keep IDE code behind `USE_BACKEND`.
- For project DLLs, keep the builtin catalogue disabled. As a separate opt-in extension, let third-party nodes
  supply a versioned serialized record via a negotiated DLL interface. Copy bytes to host storage before unloading,
  validate on the host and fall back for older DLLs. Never pass JUCE objects or heap ownership across the boundary.

## Phase 6 - Migrate codegen without losing graph data

Start in `hi_dsp_library/node_api/helpers/node_ids.h` (`CustomNodeProperties` and `NodeDatabase`) and
`hi_snex/snex_cpp_builder/snex_jit_ValueTreeBuilder.{h,cpp}`. Implement qualified lookup alongside legacy access.
`getIdFromValueTree` currently discards the factory; do not seed canonical records from global bare-ID lookups.

| Legacy property | Required representation |
|---|---|
| `IsPolyphonic`, `TemplateArgumentIsPolyphonic` | Separate direct and nested voice template requirements. |
| `OutsideSignalPath`, `IsControlNode`, `IsProcessingHiseEvent` | Independent graph and routing fields. |
| `UseUnnormalisedModulation` | Output scaling plus individual unscaled input IDs. Legacy export has four true values and 12 arrays. |
| `HasModeTemplateArgument` | Mode property and namespace from `setModeNamespace`. Preserve names from `addModOutput` separately. |
| `HasFixedParameters` | Fixed container parameter layout, not channel count. |
| `IsCloneCableNode`, `IsRoutingNode`, `IsPublicMod` | Distinct routing requirements. |
| `UseRingBuffer`, `NeedsModConfig` | Explicit implementation requirements. |
| `IsFixRuntimeTarget`, `IsDynamicRuntimeTarget` | Runtime target kind, including dynamic even though absent from snapshot. |
| `IsOptionalSnexNode` | Optional embedded user script, unrelated to SNEX import eligibility. |
| `UncompileableNode` | Exclude compiled networks for `analyse.specs`, `routing.global_send` and `routing.global_receive` in the snapshot. |

Keep network `AllowCompilation` separate from type support. Compare old and new queries on representative networks
before switching readers. Verify generated C++ for mode arguments, unscaled inputs, polyphony and routing. Compare
serialized content, not just byte count. Preserve project overrides and dynamic registrations.

`DspNetwork::createAllNodesOnce` also captures default ValueTrees and option converters. REST undo actions in
`hi_backend/backend/ai_tools/RestServerUndoManager*.cpp` consume copied trees. Retain the embedded tree payload
and project overlay. Only retire property warm-up after a cold exporter produces equivalent output without creating
all nodes. Only replace the tree store after round-trip tests preserve children, defaults, connections and overrides.

## Verification and release gates

- Add model and migration tests in guarded `.cpp` unity includes. Check deterministic serialization, malformed
  records, no-op overrides, qualified identities, parameter mapping, channel restrictions and snapshot differences.
- Run focused SNEX CLI and LSP regressions with the documented Debug workflow in `tools/snex_compiler/README.md`.
  HISE builds, HISE unit tests, backend UI, export and frontend/DLL configuration checks are maintainer-run.
- Before merge: every eligible builtin has working SNEX registration in both paths; no unresolved required fields,
  unexplained binding differences or silently dropped authored IDs. Verify docs-off configurations have no new
  catalogue dependency. Keep legacy readers in place wherever parity has not been demonstrated.
