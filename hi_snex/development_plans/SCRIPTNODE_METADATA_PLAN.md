# Scriptnode metadata implementation plan

Status: A, B and C1-C4 complete. B6.1-B6.6 implemented. [Interactive graph development](INTERACTIVE_GRAPH_PLAN.md) precedes C4.5 and C5. This plan owns A and C of the
[SNEX roadmap](SNEX_META_PLAN.md). The sequence below supersedes the original phase order; the numbered
phases further down retain extraction, migration and verification details. Paths are repository-relative.

## J handover before C5

The [Javadoc plan](JAVADOC_PLAN.md) owns the new prose authoring path (J-A -> J-C -> J-B). J-C uses
`fx.reverb`, `control.xfader` and `envelope.ahdsr` as parity pilots before bulk migration. Extract marked
`/** @node factory.id ... */` comments beside the implementation or registration. Attach generated help
by public factory path during finalization. Fluent scalar overrides win. Keep exceptional structured help
and all typed structural builders. Preserve the independent scriptnode and SNEX documentation guards.

The embedded Zstd resource is documentation only, not a second node catalogue. Account for short and long
help, ordered warnings/hints, examples, tags and related links in catalogue round trips. Review the catalogue
wire version independently of the embedded documentation version. Keep v3 checks until an explicit transition.

## Agreed C sequence

- C1 (complete): `fx.reverb` from typed extraction and validated paired builders to catalogue v2, graph and native
  SNEX hover/completion and standalone API export. Withhold Width prose pending DSP review. No DSP edits.
  Gate bulk authoring on this end-to-end proof, including a docs-disabled build.
- C2 (complete): `control.xfader` in `node_docs/{metadata,docs}/Control.cpp`. The shared list already
  lives in `faders::dynamic::getFaderModes()` in hi_dsp_library. The v2 property records retain exact
  XML choices, resolved C++ types (including `faders::switcher`), defaults and integer bounds. The
  xfader editor offers 2..8 outputs; use this limit even though the DSP also dispatches index 8.
  Infer the count from immediate output slots, including `_`. No standalone SNEX xfader binding implied.
  Exact XML names win; accept unique compact aliases. Labelled numeric parameters accept verified names
  (Type:LP or Type:0) for zero-based unit-stepped choices; retain numeric XML. See `ChoiceBindings.snex`.
- C3 (complete): `envelope.ahdsr` in `node_docs/{metadata,docs}/Envelope.cpp`. The envelope base shares
  ordered CV/Gate labels with runtime registration. The catalogue owns the qualified copy and never reads
  the bare-ID registry. Gate input and output have distinct annotations. Lifecycle callbacks, audio and
  event processing, control status, polyphony and signal-path placement survive JSON reload. Auto-placement
  requires a confirmed outside-path control with neither audio nor event processing. Unknown is not false.
  See `EnvelopeEndpoints.snex` for input/output disambiguation and fixed slot ordering.
- C4 (complete): `wrap.oversample` selects fixed or dynamic XML after linking. The catalogue pairs
  fixed factory paths with exponent indices, the dynamic factory and its `Oversampling` parameter ID.
  Both forms retain `FilterType`. `Oversampling.snex` exercises both forms and matched display labels.
  See the [DSL plan](GRAPH_DSL_PLAN.md).
- B6/C4.5: see the [DSL plan](GRAPH_DSL_PLAN.md). Model modulation
  output scaling separately from input scaling, mode-dependent ranges, logical factories sharing physical
  IDs, structural multiplicity, forwarded interfaces and clone-aware connection contracts. Do not treat
  unknown scaling as normalized. B6.4 registers control.converter as an offline control with unscaled
  input and output. The DSL and editor use conversion_logic::dynamic::inputRange for mode-specific bounds.
- B6.6: expose v3 signatures, native units and scaling through the shared DSL semantic model.
  Do not duplicate converter tables or infer numerical output intervals in editor clients.
- B6.5.1: v3 only. Required ValidatedJSON enum unit on every parameter, none for unitless. Derive from
  factory formatters and review exceptions against enrichment and C++ for current catalogue only. One
  output rule per node (fixed, forward or none), mode signatures and ordered shared-unit input group.
  First known member wins; warn on incompatible later members. PMA: Value/Add, not Multiply. Range nodes:
  raw signal and bounds, not Step. Keep compatibility policy in the DSL. Review new nodes at registration.
- C5: migrate remaining pilot exceptions to declarative contracts, then import reviewed per-family drafts
  once. C++ owns shared help after review. Keep all existing C++ exporter readers unchanged throughout C.
  Any exporter refactor is optional, separately approved and not a release gate.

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
        `-- target verification: compare against cppgen without changing it
```

The graph DSL in `hi_dsp_library` consumes the structural records directly. It does not import SNEX docs,
parse the website export or own a second builtin catalogue. Keep configuration signatures and connection facts
usable without authored prose or `HISE_INCLUDE_SNEX_API_DOCS`.

Put the model, schema, builder and builtin definitions in `hi_dsp_library/node_docs/`. `hi_snex` already includes
`hi_dsp_library`; do not introduce a reverse dependency. Put the SNEX adapter in `hi_snex/snex_docs/` and keep
backend-only graph extraction in `hi_scripting`. Include new sources through the corresponding module unity files.

`HISE_INCLUDE_SCRIPTNODE_METADATA` enables the structural `scriptnode::metadata` catalogue. Enabling the
DSL also includes that catalogue. `HISE_INCLUDE_SCRIPTNODE_DOCS` independently enables the optional
`scriptnode::docs` descriptions and Markdown renderer. The backend and snex_compiler enable help; the
playground exercises graph validation with help off. Frontend and project DLL builds default to neither.
Keep generated prose resources and fluent exceptions behind the docs unity guard in `node_docs/`.
Source comments can live beside DSP declarations; never include generated prose in structural-only files.
The factory skips native description lookup when help is off. Omit documentation from structural-only
exports. Never derive structural facts from prose. Keep `HISE_INCLUDE_SNEX_API_DOCS` independent.
Keep `HISE_INCLUDE_SCRIPTNODE_DATABASE` independent during migration. No strings, catalogue construction or
validation on the audio thread. No static registration dependent on translation unit initialization order.

## Phase 1 - Build the record and one factory

1. Add `node_docs/Helpers.h` and `Helpers.cpp` in `scriptnode::metadata`. Define `Node`, `Parameter`, `Callback`,
   `Factory` and `Catalogue` as owned values. Use ordinary C++ data while authoring. Materialize `ValidatedJSON`
   once at the boundary, not a mutable `MetadataItem::Ptr` tree copied between fluent calls.
2. Define one shared `ValidatedJSON` schema for `{ schemaVersion, nodes }`, version 3 only. Use `factoryPath`
   as the unique key, e.g. `fx.reverb`. Derive local ID and factory from that path. Sort records by path for
   deterministic output. Preserve ABI order in lists. Fail validation with the path, field and offending ID.
3. Implement `Factory::node<T>()` using `T::getStaticId()` and `T::getDescription()` where available. Inspect
   the effective wrapped type as well as the DSP class. Construct a temporary node only for safe extraction
   such as `createParameters(list)`. Copy owned values before destruction. Do not retain pointers or callbacks.
   Constructors can register global properties; do not use that global state as the authority for a record.
4. Provide a path-based entry for graph-only types and templates that cannot be constructed this way. Accept
   reviewed data from the backend snapshot for those entries. Never instantiate a live graph in the compiler.
5. Pair `node_docs/metadata/Fx.cpp` with `node_docs/docs/Fx.cpp`. Extract reliable facts from the type and
   registration, specifying only missing facts and exceptions. Validate documentation targets and duplicates.
   Use shared defaults for ordinary XML bindings. Do not add `createScheme()` to every DSP class.

Use value definitions, not an executable callback language. Keep summaries, warnings, related paths and
member descriptions in the optional attached documentation. Derive displayed ranges and defaults from
structural fields. Validate referenced members, but allow genuinely missing text during migration.

The `fx.reverb` documentation omits `Width` deliberately. `hi_dsp_library/dsp_nodes/FXNodes.cpp::reverb::setWidth`
currently assigns `p.damping`. Keep the parameter in the extracted list, flag the mismatch for review and do not
silently fix the DSP or publish an unverified claim. Missing text falls back to generic help during migration.

**Exit:** serialize and reload `fx.reverb` without HISE. Reject duplicate paths, duplicate parameter IDs, unknown
annotations and invalid callback IDs. Two builders based on the same prototype must not mutate each other.

## Phase 1a - Configuration signatures and DSL handover (milestone A)

Implement this alongside the subset of phase 2 needed for the pilot below. Do not wait for bulk registration,
autocomplete, the website importer or legacy database replacement. The provisional v1 catalogue is retired at C1. Regenerate snapshots; do not retain a v1 reader.
This does not change scriptnode XML, SNOB or preset formats.

### Shared structural records

- Give each configurable leaf or wrapper one owned `ConfigurationSignature`. Its ordered `ConfigurationArgument`
  list is the public interface for positional and named syntax, completion and validation. Each argument has a
  unique ID, kind (integer, number, enum or type), permitted values or symbols, required/default policy and help.
  Exclude injected voice arguments. Preserve type defaults as types. All values are statically known
  at specialization; a setter does not create an automatable parameter or a graph property.
- Store the emitted qualified type and ordered `ArgumentBinding` entries per target, referencing public IDs.
  Share identical bindings where possible. C++ and SNEX may implement the same key differently or lack a
  binding. Never expose target layout through public argument order. Check voice and mode facts for consistency.

| `ConfigurationLayer` | Binding payload and timing |
|---|---|
| `TemplateParameter` | Target template index, counting injected child slots. |
| `Constructor` | Setter after instance construction, before wiring and public parameter defaults. |
| `BeforePrepare` | Setter immediately before each forwarded `prepare` on the configured instance. |
| `BeforeSetExternalData` | Setter immediately before each forwarded `setExternalData` on that instance. |

- A setter binding names the method and requires a verified access path and lifecycle hook. Within a phase,
  binding array order determines call order, never source key order. Allow a typed public-to-target value map
  (e.g. `Soft` to the target enum `Mode::Soft`); use identity where compatible. No arbitrary code snippets.
- Distinguish explicit expansion defaults from omitted native defaults. Omission emits no setter or trailing
  template argument. Never guess a skipped interior template argument. Reject conflicting target positions,
  missing value translations, invalid layer payloads and unsupported bindings rather than dropping arguments.
- Add standalone wrapper records keyed by qualified ID, e.g. `wrap.oversample`, using the same signatures.
  Do not invent graph factory registrations for them. A unary wrapper has exactly one `child` slot, supplied
  by the wrapped expression, not a user argument. Record child access and exposed parameter behavior where
  required for addressing and wiring. Unknown access is not equivalent to transparent access.
- Represent a container's fixed prefix (including parameter policy) and ordered variadic child tail separately
  from a unary wrapper. Keep operator spelling and precedence in the DSL, not in the catalogue.
- Validate duplicate IDs, invalid child layouts, incompatible defaults and symbols, and inconsistent binding
  claims at the catalogue boundary. Preserve signature order across deterministic serialization and reload.
  Include standalone wrappers in the versioned schema. Test missing target bindings and distinct target forms.

Example: `wrap.oversample` exposes `Factor: integer`. Its C++ binding places `Factor` at index 0 and
injects the child at index 1 in `wrap::oversample<4, T>`. `math.mul` takes no public voice argument.
The network generator owns voice template injection, including whether the target requires a slot at all.
Neither the reader nor the validator reconstructs that slot. Keep polyphonic legality separate from voice
count and template layout. Verify actual declarations per target; this is not proof of SNEX execution.

**Pilot boundary:** support template emission and one synthetic `BeforePrepare` fixture (`test.colour` in the
DSL plan). Round-trip its public enum, mapping and ordered bindings. Reserve the other layers; the DSL must
reject any layer it cannot emit. A configured alias reuses this signature, not a mutable instance or a new
catalogue entry.

**Future context metadata:** distinguish time-domain audio, complex spectra and magnitude/phase spectra.
Channel counts alone cannot describe a wrapper's child domain. Record required context callbacks such as
`setFFTInfo` and verify their forwarding through nested containers before accepting spectral compositions.
No FFT registrations, domain inference or offline scheduling are required for the pilot.

### Next iteration - Graph properties and XML bindings

The DSL uses scriptnode IDs directly (`CompileChannelAmount`, `Name`, `NodeColour`, parameter IDs).
Keep logical fields like `Factor` and `Range` distinct from physical bindings. Move remaining prototype
factory mappings into the catalogue. XML serializes the instantiated network; the emitter only writes DSL.
`using`, `define`, `template` and `network` are the only declarations with keywords. `Graph`, `Parameters`,
`Connections` and `ExternalData` are contextual collection/expression keys, not catalogue node types.
Authoring provenance is optional and separate from structural records and runtime bindings.
[Interactive X0-X2](INTERACTIVE_GRAPH_PLAN.md) keeps literal and invocation ranges in a transient
per-compilation source map. Do not add editor write-back state to catalogue records or SNOB metadata.

Coordinate with the [graph DSL plan](GRAPH_DSL_PLAN.md). Extend
`ConfigurationArgument` with string and boolean kinds. Match enum symbols and quoted names against exact catalogue
choices. Preserve the difference between type tokens, symbols, quoted strings, booleans and numeric values
before projecting into `ValidatedJSON`. Positional DSP arguments must not shift when adding named properties.

- Add an optional network binding alongside C++ and SNEX, not a lifecycle layer. Map public IDs to exact
  XML identifiers and storage: node attribute, nested `Properties/Property` by `ID` and `Value`, parameter
  value or structural configuration. Validate both directions, including defaults and applicability. Use
  `TemplateNodeFactory::Builder::setProperty` and `setNodeProperty` as serialization references only.
- Share exact presentation IDs: `NodeColour`, `IsVertical`, `Folded`, `ShowParameters`.
  Leading comment text maps to `Comment`. `IsVertical`
  is a container NodeProperty defaulting to true. Do not treat all UI values as direct attributes. Exclude
  `Frozen` from presentation: dynamic expressions use it for `compileToSnob`. Preserve or explicitly flag
  unsupported compilation state; never strip it as decoration.
- Pilot `math.expr[Code:"Math.abs(input) * 2.0"]` and `control.xfader[Mode:Linear, NumParameters:2]`.
  Infer configurable output counts from routing slots, checking explicit counts. Validate available choices including `"Cosine Half"`. Verify
  output limits, order, empty groups and target parameter eligibility. XML support does not imply SNEX
  support. C++ expression lowering needs a generated expression class, not raw string template substitution.
- B4 pilot: retain ordered modulation labels separately from input IDs, including envelope CV/Gate.
  Resolve exact parameter IDs first, then unique whitespace-stripped spellings. Keep original IDs in XML.
  Model Bypassed separately from ordinary parameters. Cover ms_encode/decode, ramp, sig2mod, bipolar,
  pma and jlinkwitzriley, plus fixed blocks, modchain, branch and soft_bypass. Do not infer SNEX support.
- For B3 distinguish parameter modulation, routing send/receive, ordered switch outputs and typed data
  slots. Index slots by `ExternalData::getDataTypeName(t, true)`; one verified slot permits an omitted
  local index. Never derive public counts from consumers. Preserve records through catalogue JSON reload.
- Link control inputs by exact `Value` or explicit ID. Track scaled targets, complete ranges, defaults,
  current values and offline eligibility. `OutsideSignalPath` and `IsControlNode` are different facts.
- Model static-only, dynamic-only and dual bindings per logical property. Choose after resolving incoming
  cables per instance. Record reversible factor/exponent and block size/index conversions; defer clone
  counts. Preserve dynamic XML choices even without automation. Keep presentation and DSP bindings distinct.
- Test unknown keys, invalid enum spelling, preserved escapes, alias instances with distinct presentation,
  default omission and unchanged DSP bindings. Keep the network projection usable without backend factories.

### Pilot coverage

| Entry | Structural question |
|---|---|
| `fx.reverb` | Ordinary native node, parameter metadata and polyphony restrictions |
| `math.add`, `math.mul`, `math.clear`, `math.tanh` | No public voice slot; verify generator-side voice requirements |
| `core.peak` | Modulation output, scaling and wrapper requirement |
| `core.gain` | Multiple target parameters, ranges and declared indices |
| `control.input_toggle` | Control path and unscaled inputs |
| `wrap.fix`, `wrap.oversample`, `wrap.frame_x` | `channelCount`, `factor`, child-only form and access paths |
| `container.chain` | Parameter prefix and variadic child order |

Use the same owned records and builder as production. Add split and multi signatures when testing their
expansion; do not infer working DSP from a type declaration. Expose read-only qualified lookup to the DSL.
The DSL projects a per-use `ValidatedJSON` argument scheme from these records, distinct from the versioned
catalogue validation scheme. Do not share mutable evaluation state between consumers.

**Handover A -> B:** round-trip the pilot, resolve both positional and named arguments for a wrapped chain,
and trace one detector-to-parameter connection using recorded facts. No node-specific branches in the
translator, live graph, SNEX compiler or documentation build required. Record unsupported bindings explicitly.

**Return B -> C:** incorporate missing fields exposed by the DSL fixtures, rerun catalogue round trips and
verify the `fx.reverb` autocomplete milestone before bulk migration. Continue the remaining phases below.

## Phase 2 - Implement extraction and validation rules

### Record fields and owners

| Field | Source and invariant |
|---|---|
| `factoryPath: string` | Public registration, not the C++ type spelling. Never key by bare ID. |
| `consumers: set` | Supported graph, compiled network and SNEX uses for the build. No planned status. |
| `role: enum` | Authored browsing role: processor, control source, container, utility or analysis. Never dispatch on it. |
| `configuration` | Ordered public arguments, allowed values and default policy from phase 1a. |
| `bindings` | Per-target configuration layers, graph voice policy, fixed channels and SNEX voice/channel forms. |
| `outsideSignalPath`, `isControlNode` | Infer independently from helper bases and graph binding. |
| `processesHiseEvents` | Routing contract from actual flag or binding; not inferred from polyphony alone. |
| `hasTail`, `suspendedOnSilence` | Optional declared traits. Missing information is not false. |
| `parameters[]` | Declared index, dense index, ID, range, default, formatting, scaling and authored text. |
| `properties[]` | Non-automatable graph properties, types, defaults and valid choices. Keep separate from parameters. |
| `externalData[]` | Table, SliderPack, AudioFile, FilterCoefficients and DisplayBuffer slot counts or dynamic sizing. |
| `outputs[]` | Modulation, cable or switch outputs; names, scaling and fixed or dynamic count. |
| `callbacks` | Shared prototype ID plus effective implementation, lifecycle requirements and node-specific help. |
| `codegen` | Routing, modulation wrapping, runtime target and exporter requirements in the post-C reference. |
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

1. `hi_snex/snex_docs/snex_docs_NodeLibrary.cpp` projects the same C1 definitions into `Class` and
   `Method` for OpenAPI and completion. The explicit `snexInclude` identifies the import. Native setters
   are matched by exact ID and actual registration, not by position. The pilot covers mono/stereo reverb.
2. `hi_snex/snex_library/snex_jit_NodeLibrary.cpp` attaches the definition with `StructType::setApiMetadata`
   after registering callbacks and setters. This checks native overload signatures and preserves fallback
   help, function pointers and MIR labels. Imported class tokens are per-document, never session builtins.
3. `snex_GraphFoundationTests.cpp` exercises v3 round trips with and without help, rejection of v2 and
   invalid annotations. `tools/snex_compiler/test_lsp.py` compares graph and native hover and all ten native
   overloads against OpenAPI. `test_stripped.py` checks the binary without either docs layer. The playground
   `regression/fx_reverb_process_overloads.h` exercises both process overloads without scriptnode help.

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
3. Generate reviewable per-family drafts of `@node` source comments, not a parallel set of prose builders.
   Preserve short vs extended descriptions, exact member names and distinct input/output kinds. Route reviewed
   common mistakes to appropriate admonitions. Do not import preliminary booleans, ranges, ABI order, defaults
   or guessed mode choices as facts. Report added, removed and unmatched nodes against live registrations.
4. Review the comments beside the implementations, run Hizywizard and check deterministic resource generation.
   Compare resolved catalogue help with the reviewed input. C++ source comments and explicit fluent exceptions
   now own shared prose. Export enriched fields to the website; do not feed generated data into the importer.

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

## Optional post-C reference - codegen parity

Do not change the running exporter as part of this plan. Only if separately commissioned, start in `hi_dsp_library/node_api/helpers/node_ids.h` (`CustomNodeProperties` and `NodeDatabase`) and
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
