# SNEX graph implementation contracts

Developer-internal. For authoring syntax see the [graph DSL reference](graph-dsl.md).
The graph compiler produces an instantiated scriptnode network (`ValueTree`). XML serializes that tree.
Neither the tree nor reconstructed graph text is executable SNEX. Keep authoring work off the audio thread.

## Ownership and pass order

- SNEX preprocessing selects active blocks and preserves original offsets. `Diagnostics::Report::resolveBlocks`
  associates declarations, parameter interfaces and graph imports before code transformation. Do not execute
  arbitrary bodies to discover interfaces. Imports resolve wrapped same-source SNEX nodes, not other graphs.
- [The DSP module](../../hi_dsp_library/hi_dsp_library.h) exposes `scriptnode::dsl::Compiler` under
  `HISE_INCLUDE_GRAPH_PREPROCESSOR`. Keep AST and pass implementations private to the
  [DSL unity build](../../hi_dsp_library/dsl/dsl.cpp). Depend on JUCE, hi_tools and metadata, not hi_snex,
  live networks, controllers or UI. The caller supplies source locations, available imports and catalogue.
- [Compiler](../../hi_dsp_library/dsl/dsl_Compiler.cpp) parses authored expressions, references and offsets.
  Validate declarations, eligibility and property contracts against a catalogue extended locally for imports.
  Normalize into fresh instances, never mutate prototypes. Apply overrides, place nodes and allocate physical
  IDs before resolving scoped endpoints. Link source-owned cables and specialize logical factories per instance.
- Resolve cable types after operator scaling. `Autofixer::report` reports findings before writing; it does not
  edit the graph or source. Retain expansion frames and diagnostics; deduplicate for presentation only.
  `analyse()` recovers partial semantic facts and stops before serialization. `compile()` returns the network
  tree and source mappings after `NetworkWriter`. Only `convert()` reads a tree back into DSL. Source analysis
  rejects executable expansion of active graphs until SNEX generation is connected.

## Structural catalogue

`HISE_INCLUDE_SCRIPTNODE_METADATA || HISE_INCLUDE_GRAPH_PREPROCESSOR` includes structure. Keep optional
`HISE_INCLUDE_SCRIPTNODE_DOCS` help independent of SNEX API docs and the legacy scriptnode database.
Removing prose must not change signatures, placement, conversion or validation. Do not infer structure from help.

- Author qualified `@node` help at the public declaration or alias invocation. Regenerate with
  [Scriptnode.hizy](../../tools/hizywizard/Scriptnode.hizy); do not load website files at runtime.
  The backend looks up the factory path at interpreted node creation and the parameter ID at slider
  construction. Missing help preserves the legacy description or tooltip. Detailed prose, notes and
  links belong in the catalogue, not the short tooltip. See [authoring](../style/snex-api-documentation.md).
- Create Node caches `@tags` by qualified factory path when it builds the list. Typed searches match
  names first, then case-insensitive substrings of individual tags (for example `spatial` finds
  `fx.reverb`). Factory buttons, clipboard entries and unused node IDs use name matching only.
  Tag search needs backend metadata and docs; name search does not.
- Build explicitly on the authoring thread. [Factory::node<T>](../../hi_dsp_library/node_docs/Helpers.h)
  constructs a temporary safe type, calls `createParameters`, copies parameter PODs and choice names, then
  stable-sorts by `info.index`. Dense position is the resulting vector offset; `info.index` remains the
  declared index. Preserve both across reload. Do not assume either is the native setter or enum binding:
  check sparse, reordered and modulation-remapped dispatch before exposing numeric calls. An undeclared
  index stays `-1` (for example `envelope.voice_manager` / `Kill Voice`). Reject repeated nonnegative
  indices and decreasing order. `Node::validateNativeSetters` checks a supplied native map entry by
  exact ID, declared index and registered setter pointer, not list order. It rejects sanitized label
  collisions. Separately, `Node::validateModulationRemap` compares the original and post-sort
  `modulation::ParameterProperties` by slot, declared ID index, dense offset, mode and connection state.
  Supply the real before/after maps. It neither performs swaps nor changes dispatch.
- [Registration](../../hi_dsp_library/node_docs/Helpers.cpp) supplies effective wrapper, voice, channel,
  processing, output and configuration facts. Key by qualified public `factoryPath`, not bare ID or C++ type.
  Keep declared defaults separate from current values, input IDs from ordered output labels, and local external
  data indices from public network slots. Never derive public counts from consumers.
- [CatalogueJSON](../../hi_dsp_library/node_docs/CatalogueJSON.cpp) validates `{ schemaVersion, nodes }`,
  v4 only. Regenerate v2/v3 snapshots; neither is accepted. Optional `documentation` stores structured
  [help](../style/snex-api-documentation.md) without changing structural facts. Reload validates the
  bound records without merging generated prose again.
  Require a native unit enum per parameter (`none` if unitless), output rule, applicable mode
  signatures and ordered shared-unit groups. Keep compatibility policy in the DSL. Unknown support is not
  false: auto-place only confirmed outside-path controls with neither audio nor event processing.

### Wrapper signatures

[WrapperDescriptors.h](../../hi_dsp_library/node_api/nodes/WrapperDescriptors.h) supplies the 21 non-clone
processing, functional and infrastructure signatures from `processors.h` plus `bypass::smoothed`.
Look up `catalogue.find("wrap.mod")` and inspect `configuration.cpp` or `configuration.snex`. The
parameter class occupies slot 0, the injected child occupies slot 1, and neither index describes a
physical member offset. `wrap.midi` takes only its child; `wrap::event` is a C++ compatibility alias,
not a second SNEX registration. A nonempty SNEX binding records registration,
not execution proof. A wrapper record does not grant a DSL spelling or identify a physical factory.
The eight direct SNEX registrations and their help consume the same named descriptors for template
slots and access. `wrap::init` remains internal. The SNEX container library registers only serial
`container::chain`; native `container.split` remains a valid parallel composition. Neither the old serial
SNEX split prototype nor `core::midi` is a supported SNEX binding.

`Node::wrapperDescriptor()` matches a builtin C++ binding to its compiled signature, including native
alias composition, slot constraints and defaults, without reading help. JSON stores the projected
configuration, not a second copy of the C++ descriptors. Omit a native default rather than substituting
its text: `wrap::data<T>` uses the C++ default, while the SNEX binding requires `DataHandler` via
`requiredOnTarget`. Keep `wrap::oversample<0, T>` (dynamic) distinct from runtime exponent 0 (unity).

### Ordinary container composition

[ContainerComposition.cpp](../../hi_dsp_library/node_docs/ContainerComposition.cpp) maps the 27 ordinary
physical factories to serial, split, multi or branch composition and an optional qualified wrapper.
`Catalogue::resolveContainer(factory, properties, context, result)` uses constants, declared property
values (or their defaults), and the caller's `NumChannels` for `container.framex_block`. `container.clone`
has dedicated handling. Missing composition is not serial. These facts do not choose exporter bypass,
root or polyphonic behavior and do not add DSL syntax.

For example, `container.fix_blockx` with `BlockSize=64` resolves to serial `wrap.fix_block` with
`BlockSize=64`. `resolveContainerFactory(result, path)` preserves the imported path. Clearing `result.factoryPath`
selects `container.fix64_block` for new authoring. A property size of 512 has no canonical fixed factory.
Ambiguous matches and unsupported specializations fail. Dynamic `container.oversample` selects template
factor 0; its `Oversampling` parameter still stores the exponent, not the template argument. The v4
factory lists remain for compatibility, but graph conversion selects by composition, not array index.
Regenerate snapshots without composition from builtins.

### Graph queries

[GraphQueries.cpp](../../hi_dsp_library/node_docs/GraphQueries.cpp) answers graph questions without
constructing DSP nodes or consulting help. Use `Catalogue::getGraphWrappers()` for discovery and
`findGraphWrapper(name)` to look up a spelling. `getGraphName` returns the preferred spelling.
Use `getGraphArgumentName` and `getGraphArgumentValues` for positional arguments and choices.
For example, `frame<2>` assigns `Channels`, while the shared composition uses `NumChannels`.
`resolveGraphFactory` selects the dedicated factory; `getGraphProjection` recovers the logical
record and constant on import. Property and context factories keep their own short names so an XML
round trip cannot silently convert them to a dedicated fixed factory. Target-only wrappers have no
network mapping and are not offered. Operators and `empty` remain language constructs.

During traversal, pass `MidiContext` by value to each child. Start enabled unless the network explicitly
selects mono. Call `entering(record)` before testing `active()`. `midi` supplies a MIDI context and
`no_midi` suppresses it throughout its subtree, even inside another `midi`. A missing context permits a
wrap suggestion; explicit suppression does not. The caller owns traversal and diagnostics.

[GraphWrappers.snex](../../tools/snex_compiler/graph_tests/GraphWrappers.snex) covers all 27 ordinary
factories in `graph_tests/check_templates.py`. This verifies structural conversion, not DSP execution.

### Extracting native registrations

Use `Factory::node<T>()` for a reviewed safe leaf when the factory policy is unknown. Use
`registeredNode<Mono, Poly>()` when the effective factory types are known. For example:

```cpp
using namespace scriptnode;
auto reverb = metadata::Factory{ "fx" }.registeredNode<fx::reverb, wrap::illegal_poly<fx::reverb>>();
using Table = wrap::data<math::table, data::external::table<7>>;
auto lut = metadata::Factory{ "math" }.registeredNode<Table>();
```

The second example has one local Table slot, not eight. The extractor reads `wrap::fix` and plain
external `wrap::data` declarations and constructs only their leaf. Do not substitute arbitrary dynamic
host wrappers, instantiate unsafe types, or infer a binding from a leaf's static ID alone.

Optional v4 fields default to unknown/zero when absent. `voicePolicy` distinguishes mono fallback,
same-type registration, distinct types and explicit illegal poly. It does not declare SNEX template
arity or per-voice state. `fixedChannels` is a positive constraint when known. `hasTail`,
`suspendedOnSilence` and `cloneCable` are tri-state. Callback `implementation` distinguishes unknown,
known empty and reviewed active. An inherited `no_processing::prepare` is empty; a different declaring
class alone cannot prove work. Keep named no-ops callable where required by the API, but do not use
known empty callbacks to justify event or audio processing.

For builtin leaves `processesEvents` describes effective HISE event handling in a supported mode or
voice variant, not a requirement for a MIDI parent. For example `core.file_player` handles note-on in
MIDI mode and `routing.global_receive` uses the timestamp for polyphonic read offsets. A tempo listener
or a prewarm pool does not imply an event handler. `control.clone_cable` remains unknown until its logic
is selected. Do not infer this flag from the historical website classification.

`control.xy` has fixed X/Y labels;
`control.branch_cable` and `control.sliderbank` retain a dynamic output count even at zero. These
extraction rules do not by themselves publish new builtins.

### Native factory facts

Use `Factory::declaration("routing.global_cable")` to start a reviewed host-only snapshot without
constructing the host. This returns a partial `Node`, not a catalogue lookup or proof of availability.
For example its `native.fixedTarget` is `hise::runtime_target::RuntimeTarget::GlobalCable`, but the raw
factory does not prove the compiled type's outside-path behavior. Do not auto-place it from that type.
Complete parameter snapshots before applying `extraction::describeScaling`. Typed `Factory::node<T>`
already performs both steps. Never consult the shared constructor registry during extraction or reload.

Optional v4 `native` data stores positive generator requirements, not an eligibility mask. Missing facts
must not authorize execution. `fixedTarget` identifies the host resource, not a hash or connection.
`needsModConfig` is separate: global and extra modulation require it, pitch modulation does not.
`modeNamespace` qualifies the C++ choices for `Mode`. `voiceTemplateArgument` describes an inner template
argument, not the factory's own voice policy. `optionalSnex`, `routing`, `publicMod`, `ringBuffer` and
`fixedParameters` describe distinct registration behavior. Existing v4 records without the object remain
readable; regenerate them to acquire the facts. No registration is added by decoding a snapshot.

### Native family coverage

Use the [factory inventory](../projects/snex-scriptnode-metadata/reference/native-factories.csv) for
per-path coverage. `record` means graph structure, not a license to generate or execute SNEX. Check
both registration columns for handwritten types. For example `math.abs` uses host mono fallback but
`math::abs<1>` still takes a voice argument. `math.table` and `math.pack` declare one Table and one
SliderPack respectively; these declarations do not wire external data into generated programs.
`math.expr` needs generated code. `math.neural` needs a runtime target, not a generic math operator.

All six FX paths have graph records. `fx.haas` is stereo only; `fx.pitch_shift` has a reviewed
`FreqRatio` snapshot because headless tools lack the time stretcher. Its frame callback asserts, so
it is not a handwritten import. In `<core>`, `phasor<1>`, `phasor_fm<1>` and `smoother<1>` use
`ProcessData<1>` or `span<float, 1>`. `core::peak_unscaled` takes no voice argument and its modulation
output is raw. These are native library types, not new generator rules.

Use the exact member ID and kind when resolving help. For example `core.oscillator` exposes `Freq Ratio`
while `core.file_player` exposes `FreqRatio`. `envelope.simple_ar` has both a `Gate` parameter and a
`Gate` output. `routing.global_cable.Connection` is a property, not a modulation input. The public
`core.stretch_player.Prewarm` input is present even though older website snapshots omit it. Host routing
help is scanned from `hi_scripting/scripting/scriptnode/dynamic_elements` without constructing a network.

`control.delay_cable` inherits the legacy outside-path flag, but its countdown advances in `process` and
`processFrame`. It requires audio processing time even though it does not change the audio samples.
Do not auto-place it offline. `control.xy` has separate X and Y parameters and named outputs, whereas
`control.branch_cable` and `control.sliderbank` use `NumParameters` for dynamic output slots.

`<filters>`, `<dynamics>` and `<jdsp>` provide handwritten imports for the registered processors.
`filters.convolution` stays graph-only because its frame entry asserts. `jdsp::jpanner<1>`,
`routing::ms_encode`, `routing::ms_decode` and `core::mono2stereo` require stereo. Importing a family
can construct nodes other than the one named in the source. In particular, all three JDSP delay
constructors must size their delay lines without reading a previous process specification.

See the [family review](../projects/snex-scriptnode-metadata/reference/C5.3.md) for exclusions and
channel restrictions. All 48 controls and seven envelopes have graph records. An extracted receiver,
mode choice or switch count does not provide the destination or voice service a real node needs.
For example `control.midi[Mode:Velocity]` selects a host mode, while `control.timer[Mode:Custom]`
does not supply the custom source. `control.ppq` and `core.clock_ramp` resolve tempo names even before
host initialisation. Tempo factors still use host startup. `core.table` and `math.table` share neither
an execution contract nor a lookup key.

Containers use the existing composition and wrapper projections. Look up host help by the exact
`container.*` factory path, including fixed variants. A help entry does not imply a graph node or a
handwritten SNEX type. For example, `container.oversample` exposes `Oversampling` (an exponent), while
`oversample<4>` specifies a multiplier. `container.fix_blockx.BlockSize` is a property, not the indexed
parameter on `container.dynamic_blocksize`.

Host help is not a compiler binding. `core.snex_node`, `core.snex_osc` and `core.snex_shaper` are
deprecated. `core.faust` and `math.neural` describe host-provided processing, not SNEX targets.

The 15 template factories expand recipes, not native leaf classes. Run `python -B tools/snex_compiler/graph_tests/check_native_families.py`
with the Debug compiler on PATH for graph-to-XML checks, import compilation and block/frame examples.
`check_templates.py` covers the recipes separately. Neither test establishes deployment support.

### Scaling and pilot constraints

Input `unscaled`, output `normalizedOutput`, physical unit and display formatting are separate facts.
Unknown scaling is not normalized. Infer adjacent operators from actual endpoints; diagnose unresolved or
incompatible requirements. Matching propagates range, default and display unit upstream, not current value;
flow remains downstream. Ordinary edges stop inheritance. Reject match cycles and incompatible fan-out.

Use shared converter mode ranges. A raw range lowers to `control.minmax2norm` (only Value unscaled), not
legacy `normaliser`, which forwards a numeric position as normalized modulation. Raw adapters are shared
per occupied switch slot, not per target. In [type resolution](../../hi_dsp_library/dsl/dsl_CableTypes.cpp),
native units outrank display overrides. Unknown units suspend checks; known mismatches warn, unsupported
conversions fail. Do not change runtime scaling to silence a domain warning.

Registration pilots, not full factory coverage:

- `fx.reverb`: withhold Width help pending review of `setWidth` writing damping. Do not fix DSP in metadata.
- `control.xfader`: count immediate slots including holes, 2..8. Preserve XML mode names and C++ mappings.
- `envelope.ahdsr`: ordered CV/Gate outputs; Gate input and output are distinct endpoints.
- `wrap.oversample`: link before choosing fixed or dynamic factory. Reverse factor/exponent mappings and
  preserve `FilterType` and the dynamic `Oversampling` parameter.

## Live declaration comments

The shared SNEX and graph tokenizer retains only `/** ... */` for automatic documentation.
A later `//` or `/* ... */` clears pending help, so commented-out code cannot document the next
node. The graph parser pairs a leading documentation comment with
an identifier offset in the block-local AST, including imports, constants, aliases, prototypes,
instances, template formals, property classes, named terms and parameter rows. A comment directly
before a bracketed `@id` takes precedence over the term's comment for symbol help. Uses do not
rebind declarations. Node `Comment` properties keep their existing precedence and representation.

`ModelBuilder` maps comment ranges and structured annotations through `Input::locationAt` just like
declaration ranges. For `/** ... */`, the symbol keeps
the shared parser report and exposes its summary as the description. Live diagnostics combine its
findings with name checks against graph symbols and catalogue entries. `documentationWarnings`
keeps these apart from `errors` and `blockIssues`. Both editors use the original source span,
falling back to token highlighting for issues without an explicit length. No source rescan,
discovery marker or network generation is needed for analysis.

### Public input help

During analysis the linker exposes its scoped input lookup after placement and indexing, before
binding mutates cable paths. This lets a partial `@stage.Vo` request use already placed interfaces.
The model stores public spellings and help per receiver and copies help to inspected endpoints.
An exact `@param`
on the receiver or owning declaration takes precedence, followed by a documented parameter row.
Absent explicit prose, follow only the first target of a direct `<=>` through public rows to factory
member help. Repeated rows, unresolved inputs, conversions, raw adapters and ordinary `=>` stop
that lookup. Do not search later fan-out branches for better prose. Help lookup never marks inputs
automated or changes range, default or unit resolution. Cable hover retains its inspection details.

## Structural reconstruction and editor analysis

`NetworkReader` projects supported physical trees to explicit instances. `Simplifier` may recover shorthand
only when IDs, order, hierarchy, state and wiring survive. `Emitter` formats canonical DSL, not original
prototypes or arrow provenance. Diagnose unsupported states rather than dropping them. Structural stability
is not DSP parity. Reserve emission for inspection and one-time migration, not live write-back or deployment.
Keep authoring bindings transient. Network XML does not need extra metadata to reconstruct DSL source.
Graph builds include source map data independently of the backend live loader. Only GUI builds include
`CodeDocument` write-back. Headless consumers can inspect the same source ranges without editor dependencies.

`scriptnode::dsl::Compiler::convert` accepts a complete Network snapshot. The root-only backend action
copies the live tree regardless of whether it came from XML or DSL; `snex_compiler convert` reads XML
for this direction. With `.snex` input the CLI instead preprocesses and resolves exactly one active graph,
then serializes the compiled tree directly. This stops at NetworkWriter, before reverse conversion
or deployment. The explicit graph name or anonymous input stem supplies the network ID.
The reader checks snapshot structure, restores XML attribute types and omits editor bookmarks.
Read decimal `NodeColour` through a 64-bit integer so all 32 ARGB bits survive emission as `0xAARRGGBB`.
After simplification and emission the converter recompiles the body using the builtin
catalogue before returning a named `#graph` block. Embedded payloads and missing factory metadata
are conversion errors. UI, clipboard, file replacement and reporting
belong to callers. Neither XML compilation nor interactive editing requires reverse conversion support.

For snapshots, use `PropertyIds::Helpers` for network defaults except host-dependent `AllowPolyphonic`.
Restore a stripped parameter default from `Value` as the visual editor does. The simplifier compares
node properties and inputs against catalogue defaults, tolerating XML rounding at factory precision.
Keep unrecognized settings explicit for validation. A matched parameter can omit `DefaultValue` when
all its targets supply that default. Keep these omissions separate from the structural debug roundtrip.

[GraphCompletion](../../hi_snex/snex_components/snex_GraphCompletion.cpp) shares cursor and candidate logic
between LSP and the embedded editor. Use current-document diagnostics and linked facts even for incomplete
input. Preserve choice order and original offsets. The editor owns replacement spans; exclusive graph results
replace cached/general tokens. Reuse receiver offsets only within the edited word. Analysis must not rebuild DSP.

## Backend graph loading

[Host integration](../../hi_scripting/scripting/scriptnode/api/DspNetwork.cpp) requires `USE_BACKEND` and
`HISE_INCLUDE_GRAPH_PREPROCESSOR`. The network selector merges XML and `.snex`
by file stem. XML takes priority, including when a graph snapshot was embedded in a preset. With only `.snex`,
the selected ID must match the graph. A broken graph does not fall back to the snapshot or an empty
network. Keep the parent editor session for broken source.

F5 in either editor recompiles the owning processor. After API setup and before `onInit`, rebuild all its
loaded SNEX-backed networks whose `.snex` files still exist. Disconnect retired targets and invalidate
pending edits. Preserve XML and embedded networks, even if a same-ID SNEX file appears. Non-F5 compilation
does not replace networks. Neither dropdown selection nor project recall requires `Engine.createDspNetwork()`.
The code editor lists `.snex` files
watched by the selected processor, followed by its virtual debug sessions. For example, a file watched
only by a Script FX should not appear in the Interface processor's selector.

- Use routed source channels. Compile instantiated imports once per type into network-local immutable SNOBs;
  share definitions, not state. Local entries shadow disk entries only here; reject DLL collisions. Debug mode
  instead creates a read-only interpreter session per placement. Rebind callbacks under voice suspension.
  Keep UI edits and undo on the message thread; queue only the DSP callback while debugging.
- [Writer bindings](../../hi_dsp_library/dsl/dsl_NetworkWriter.cpp) are transient. Edit unambiguous effective
  literals or direct formula bodies. Insert missing fields at the most specific unique authored site for DSP
  or presentation separately; ID alone does not count. Fall back to a safe local invocation or skip. Move
  invocation spans only for same-parent serial permutations of original identities; keep offline prefixes fixed.
- After 300 ms of message-thread edit inactivity, [SourceMap](../../hi_dsp_library/dsl/dsl_SourceMap.cpp)
  regenerates against the compiled snapshot. Three-way merge previous generated text, new generated text and
  current document. Apply minimal edits in one undo transaction. Conflicts preserve document and baseline.
  Unmapped edits stay visual. No automatic save or compile; F5 resets the baseline and drops pending edits.

## Open verification

[Foundation fixtures](../../hi_snex/unit_test/snex_GraphFoundationTests.cpp) cover catalogue and graph
contracts, not live editor behavior or interpreted/exported audio equivalence. Two separate checks establish
narrower results:

- [M5](../projects/snex-network-to-snob/reference/m5-review.md) demonstrated generated standalone execution
  and SNOB reload without the original source for supported XML fixtures. It did not establish direct
  graph DSL deployment or arbitrary XML support.
- [B6.5](../projects/snex-graph-dsl/HISTORY.md) verified 21 scaling fixtures in Script FX and the matching
  native DLL through HardcodedMasterFX. All 42 native renders matched interpreted audio byte for byte and
  the independent expected values exactly. The mixed numeric promotion defect remains separate.

Broader deployment and scaling coverage, bulk metadata migration, clone authoring, arbitrary topology edits,
failure silence and repeated debug switches are not established by those results.
