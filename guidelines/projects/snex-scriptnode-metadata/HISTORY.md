# History - snex-scriptnode-metadata

### Source-reported history

Source: `hi_snex/development_plans/migration/drafts/snex-scriptnode-metadata.md`. The controlling local roadmap is M:A and C1-C4 as implemented pilots, then C5 coverage. The old unchecked A and phase order are superseded. Phases 1/1a supply contract detail, 2/3 extraction and completion checks, and 4/5 bulk migration and release checks. Pilot evidence is not acceptance of every binding or interpreted/exported DSP.

Context only, not gates: [C source](../../../hi_snex/development_plans/migration_payload/SCRIPTNODE_METADATA_PLAN.md), [roadmap](../../../hi_snex/development_plans/migration/drafts/snex.md), [ownership](../../../hi_snex/development_plans/migration/ARCHITECTURE.md), [inventory C](../../../hi_snex/development_plans/migration/INVENTORY.md) and [Q1 evidence](../../../hi_snex/development_plans/migration/CLAIM_RESEARCH.md).

## A - Structural catalogue, configuration and network projection

### Implementation reflection

#### Discoveries

- Decimal XML NodeColour values above INT_MAX saturated during conversion. Reading through int64 and emitting uint32 preserved all ARGB bits in Constants, GraphDemo and WetDry.

<!-- end implementation reflection -->

Roadmap M:A is an implemented pilot. The structural and configuration contract comes from Phases 1/1a. Paired `node_docs/{metadata,docs}/` definitions and `hi_snex/unit_test/snex_GraphFoundationTests.cpp` support the pilot and v2 rejection claims. Q1 evidence: tests 1110-1153,1308-1319; `CatalogueJSON.cpp:215-221`, `Helpers.cpp:265,500,649-657`. `tools/snex_compiler/test_cli_additions.py:120-137` rejects `network Old`; `dsl/dsl_Parser.cpp:196-198,276` distinguishes placement from assembly. `graph_tests/check_templates.py:177,209` and `test_lsp.py:395,435,448` check structure and tooling, not B6 live editor or audio parity.

- accepted: Debug graph_foundation passed 21 cases and the full check_templates.py suite passed after the ARGB fix. Schema contract reconciled to v4.

- Debug `graph_foundation` passed 21 cases. The full `tools/snex_compiler/graph_tests/check_templates.py` suite passed after preserving all 32 `NodeColour` bits in Constants, GraphDemo and WetDry.

- Reconcile the remaining declaration, binding and projection checks against the pilot evidence. Verify C++ and SNEX independently; a declaration is not execution evidence. Rerun round trips after fixture fixes.
- Verify target access, lifecycle, typed translations, voice/mode consistency, exactly one injected unary child and container parameter policy prefix. Check `math.add`, `math.clear`, `math.tanh` voice declarations, `core.peak` scaling/wrapping, `core.gain` declared indices/ranges, `control.input_toggle`, `wrap.fix` channel count and `wrap.frame_x` child-only access.
- Check reversible network serialization against `TemplateNodeFactory::Builder::setProperty` vs `setNodeProperty`, including applicability in both directions. Check block size/index inversion as well as factor/exponent.
- Retain the B3/B4 structural fixture checks for typed slots, ranges, scaled targets, offline eligibility and graph-only cases. Supply missing structural facts from fixtures to the graph owner.

### Acceptance

- A -> B proof: reload wrapped chains, resolve named and positional arguments, and trace detector to parameter without node-specific translator branches. Include `container.chain`, `core.peak`, `core.gain`, template emission and synthetic `test.colour` ordered BeforePrepare enum mapping. Reject unsupported emission rather than dropping keys.
- Test differing or absent C++ and SNEX bindings, type defaults, explicit expansion vs omitted native defaults, binding order vs source key order, identity vs `Soft` -> `Mode::Soft`, and rejection of missing translations, inaccessible methods, interior gaps, conflicting indices and invalid layer payloads. Constructor and external-data timing are contracts, not pilot emission claims.
- Check `math.expr[Code:"Math.abs(input) * 2.0"]`, escapes, alias-local presentation, default omission, unknown keys, invalid enums and unchanged DSP bindings. Preserve or flag `Frozen` for `compileToSnob`. Check static-only, dynamic-only and dual alternatives, including dynamic choices without cables.
- Reload fixed/dynamic Table, SliderPack, AudioFile, FilterCoefficients and DisplayBuffer sizes. Check exact parameter IDs before unique whitespace-stripped forms, writing originals; link controls by exact `Value` or explicit ID. Retain ms_encode/decode, ramp, sig2mod, bipolar, pma, jlinkwitzriley, fixed blocks, modchain, branch and soft_bypass as graph checks, not SNEX eligibility claims.
- Verify deterministic v4 reload with and without help, rejection of v1/v2/v3 and diagnostics identifying path, field and offending ID for duplicates, unknown annotations, bad callbacks, symbols, defaults and layouts.

## C1 - End-to-end fx.reverb metadata and SNEX pilot

`fx.reverb` is the `Fx.cpp` pilot. In `hi_snex/`, `snex_docs/snex_docs_NodeLibrary.cpp` projects `snexInclude`, Class and Method; `snex_library/snex_jit_NodeLibrary.cpp` attaches metadata after registration via `StructType::setApiMetadata`. `reverb::setWidth` writes damping in `hi_dsp_library/dsp_nodes/FXNodes.cpp`, so Width prose is withheld. OpenAPI reverb needs both docs layers and structure (`hi_snex.cpp:128-138`). `test_stripped.py` checks a binary built without either docs layer; playground covers both overloads.

- accepted: Focused Debug validation passed: playground regression_fx_reverb_process_overloads_h, stripped CLI (3 tests), graph foundation (21 cases), and 16 graph/reverb/OpenAPI LSP checks. Pilot only; not frontend/DLL verification.

- Reconcile missing end-to-end evidence before bulk authoring, particularly execution with help disabled.
- Compare graph/native hover, completion and all ten native overloads with OpenAPI using `tools/snex_compiler/test_lsp.py`.
- Check wet-only mono/stereo `process`, Damping range/default, `test_stripped.py` and playground `regression/fx_reverb_process_overloads.h` for unchanged execution.

### Acceptance

- Distinct native signatures and exact ID/registered setter matching, not list positions. Preserve per-document imports, pointers and MIR labels; imported class tokens must not become session builtins.
- Both playground overloads and the stripped configuration retain execution behavior. Width remains structural with generic fallback pending DSP review.

## C2 - control.xfader choices and switch-slot pilot

`Control.cpp` is the `control.xfader` pilot. `ChoiceBindings.snex` checks `Type:LP` vs `Type:0` for verified zero-based unit steps.

- accepted: Debug graph_foundation, graph choices LSP, ChoiceBindings and switch recipe round trips and graph diagnostics passed. No native binding claim.

- Verify `faders::dynamic::getFaderModes()`, exact XML choices including `"Cosine Half"`, resolved `faders::switcher`, bounds and defaults.
- Verify inferred slot count, ordering, empty groups and exact then unique compact aliases. No native binding is implied.

### Acceptance

- Check `control.xfader[Mode:Linear, NumParameters:2]` against inferred count; count immediate slots including `_`. Enforce editor 2..8 despite DSP index 8. Reject conflicts, ineligible targets and out-of-bounds slots.
- Preserve numeric XML for verified choice bindings.

## C3 - envelope.ahdsr endpoint and placement pilot

`Envelope.cpp` is the `envelope.ahdsr` pilot, with `EnvelopeEndpoints.snex` covering the endpoint distinction.

- accepted: Debug graph_foundation and EnvelopeEndpoints structural round trip passed, including distinct Gate endpoints and placement checks.

- Verify ordered CV/Gate outputs and distinct Gate input help. Reload lifecycle, polyphony, placement, audio, events and control facts.
- Verify envelope base labels are shared with runtime registration while the catalogue owns a qualified copy, without reading the bare-ID registry.

### Acceptance

- Auto-place only confirmed outside-path controls processing neither audio nor events. Unknown is not false.
- Preserve endpoint ordering and input/output distinctions through reload.

## C4 - wrap.oversample reversible network pilot

`hi_dsp_library/dsl/dsl_Linker.cpp` and `dsl_NetworkReader.cpp` map fixed factor/exponent paths and dynamic `Oversampling` both ways.

- accepted: Focused Oversampling fixture and structural round trip passed for fixed and dynamic projections. No DSP parity claim.

- Verify fixed and dynamic round trips, `FilterType` and matched display labels in `Oversampling.snex`.

### Acceptance

- Preserve both projection directions and distinguish fixed factor/exponent from dynamic `Oversampling`. XML correspondence is not evidence of DSP equivalence.

## C6 - Project node catalogue and shared language metadata

Transferred from `snex-compiler-usability#M5`. `snex_GraphCompletion.cpp` currently creates a builtin catalogue. The intended extension is a project-scoped combined catalogue, not a second completion implementation. Document lifetime belongs to `snex-external-editor#L6`.

## C5 - Library-wide extraction, one-time migration and consumer coverage

### Implementation reflection

#### Friction

- HISE CI exposed a playground-only override in shared tests and a popup fixture compile error missed by standalone checks. REST include discovery and LSP fixture lifetime also needed fixes before the suite passed.

<!-- end implementation reflection -->

The initial `dsp_nodes` scan found 152 `SN_EMPTY_*` uses, 19 handwritten empties and five `handleModulation` false bodies; these are occurrences, not nodes.

Migration baselines are for review, not quotas:
- 194 paths including 15 templates; 392 parameters on 152 paths. Base/preliminary ID sets match but 21 orders differ. Initial scan: 347 short, 390 long, 392 combined.
- 11 base/preliminary poly differences (ten mono math operations and `core.snex_node`); 13 website vs preliminary.
- 23 output differences: seven switches lack `ModulationTargets`; 16 clone/pack/dynamics cases have that child but no preliminary output. `dynamics.updown_comp.RMS` is declared and base 1, preliminary 0. Historical 32-name totals are not the registration coverage criterion.


- accepted: Maintainer explicitly accepted C5 with frontend export and dedicated docs-off verification waived. Project description fallback was not separately verified in the UI.

- Consolidated Debug rerun passed: [inventory](reference/C5.1.md) 195 paths / 196 variants, 149 direct records, 69 matching JIT/native registrations, 180 help entries. Hizywizard `--check` and Javadoc 835/835 passed.
- [Extraction](reference/C5.2.md) and [consumer coverage](reference/C5.3.md): graph foundation 27/27, operator parity 252/252, native families and all 15 template recipes passed. Focused `test_lsp.py -k graph -k reverb -k openapi -k envelope -k oversampling -k javadoc` passed 27/27. These runs do not establish host build or DSP parity.

- Maintainer confirmed the HISE CI build and full unit suite passed after the playground guard, popup fixture, queued include discovery and REST test lifetime fixes. Live `spatial` search finds `fx.reverb`.
- Maintainer verified parameter tooltips and the project DLL. [Project node description fallback](reference/C5.4.md#backend-help-and-tag-search) has not been separately confirmed in the UI.
- Waived for C5 by the maintainer, not passed: frontend plugin export (currently broken) and the dedicated docs-off build and name search.
- Automate inventory comparisons for missing structural facts, registrations and documentation. Collect C5.1-C5.4 evidence and run the combined regression checks below.
- After acceptance, audit remaining `ValueTreeBuilder` consumers before proposing legacy retirement. Preserve DLL output and the independent C4.1 scope. Project-scoped catalogue integration follows the native work and is not an acceptance requirement.
- Keep model and migration tests in guarded unity `.cpp` includes. Use `tools/snex_compiler/README.md` Debug workflow for focused CLI/LSP regressions. Record maintainer-run HISE builds and unit tests, UI, export, frontend/DLL and docs-off checks.

### Acceptance

- Check mono fallback vs illegal poly (`math.abs` vs reverb), fixed stereo `fx.haas`, dynamic `math.table`, zero switch counts and both registration orders for `control.intensity`/`math.intensity` and `core.table`/`math.table`.
- Reject required missing/empty handlers and advertised events with empty handlers. Check inherited `pimpl::no_processing::prepare` against the `control::input_toggle` override and both unscaled inputs; `dynamics.envelope_follower` has no event work.
- Reject duplicate YAML keys, ambiguous matches and invalid escaped C++ strings. Confirm deterministic resource regeneration and compare resolved help without lost IDs.
- Cover malformed records, prototype isolation, determinism with/without help, effective overrides, qualified IDs, dispatch, channel limits and snapshot diffs. Preserve docs-off independence; a separate docs-off build is not required for C5 acceptance.
- Before merge require both registration paths, no unexplained differences, no missing required facts and no lost IDs. Verify per-family imports and processing and record the specified maintainer checks.

## C5.1 - Review the schema and inventory native factories

### Implementation reflection

#### Discoveries

- Both SNEX node paths have 34 macro registrations plus explicit core.global_mod. Voice and channel declarations match on all 35; only 11 also have direct catalogue records.

#### Follow-ups

- C5.2 should verify source ID mappings and effective wrapper policies against runtime registrations before bulk publication. A source scan cannot establish actual callback dispatch or standalone eligibility.

<!-- end implementation reflection -->

- accepted: Maintainer signed off the factory inventory and schema review. Source Javadoc and public alias placement recorded for C5.4.

- Reconcile C1 end-to-end evidence and the accepted Javadoc handover. Review the four pilots with `snex-api-catalogue#3.8` as a consumer. Keep optional help separate from structural facts.
- Build the inventory from native factories, not existing catalogue entries. Track qualified path, effective wrapper, guards, voice support, DSL, both SNEX registration paths and help coverage. Distinguish missing, unknown and explicitly unsupported with reasons. Include clone-related facts without designing clone syntax.

### Acceptance

- Reconcile factory totals by family with a reproducible inventory. Document missing fields, extraction sources, exceptions and a shared record example for the API projection before bulk edits.


## C5.2 - Extract structural traits and verify legacy property parity

### Implementation reflection

#### Discoveries

- Legacy property export can overwrite the output normalization flag with an array of unscaled input IDs, making the export unreliable as a parity reference.
- Seven control paths were compared directly to individual legacy queries. The raw global cable, conditional clone events and SN_EMPTY_MOD require separate treatment. Eight fixed target paths were identified; no direct native dynamic target flag writer was found.

#### Friction

- The first Debug playground build exposed unrelated unqualified Operations::as and nested lambda capture errors. Minimal parser and test fixes restored compilation; operator parity passed.

#### Follow-ups

- C5.3 should verify ambiguous or host-dependent callbacks per family. Preserve -1 for manually bound Kill Voice and withhold numeric access without dispatch evidence.

<!-- end implementation reflection -->

- implemented: Structural extraction and legacy parity implementation complete. Graph foundation passed 26 cases, operator parity 252, LSP/API 18, and graph template round trips passed. Factory inventory unchanged. Maintainer sign-off pending; full per-family verification remains with C5.3.

- accepted: Extract structural traits and verify legacy property parity

- Replace remaining pilot exceptions with declarative contracts. Compare every relevant `CustomNodeProperties` lookup against qualified records, including `IsCloneCableNode`. Report collisions and undocumented discrepancies rather than copying bare IDs.
- Apply the Phases 2/3 extraction audit starting at `hi_dsp_library/node_api/nodes/OpaqueNode.h::create<T>()`, `prototypes::check`, `nodes/Base.h` and `dsp_nodes/CableNodeBaseClasses.h`. Compare effective wrappers against `node_library/HiseNodeFactory.cpp`, `api/StaticNodeWrappers.h` and `NodeFactory::createNode` in `api/DspNetwork.cpp` under `hi_scripting/scripting/scriptnode/`. Reuse traits without creating OpaqueNode.
- Audit `Factory::node<T>()` safe `createParameters` copying, `T::getStaticId()`, guarded `T::getDescription()` and reviewed path snapshots for unconstructible templates. Check registration `wrap::fix` and `wrap::data`, raw `routing.global_cable` vs compiled DSP, optional `hasTail` and `suspendedOnSilence`, and optional event routing by `polyphonic_base`. Distinguish shared mono, separate poly and `wrap::illegal_poly` beyond `T<1>::isPolyphonic()`; `math.abs` still uses SNEX voice templates.
- Audit `pimpl::no_processing`, `parameter_node_base<T>`, `no_parameter`, `no_mod_normalisation` and `templated_mode` independently. Supply hidden constructor facts such as unscaled IDs and mode namespace explicitly. Check `control.xy` X/Y and dynamic `control.branch_cable`/`control.sliderbank` even at zero.
- Audit `node_api/helpers/ParameterData.h` (`parameter::data`, `parameter::pod`, page and subgroup), `node_api/nodes/OpaqueNode.cpp`, `OpaqueNode::fillParameterList` and remapping in `create<T>()`. Copy POD ranges, skew, inversion, step, declared default, converter, names and groups. Stable-sort by `info.index`, retaining declared index and dense vector offset through reload. Check sparse, reordered and modulation-remapped calls, exact IDs, real setters and sanitized collisions.
- Audit shared callback prototypes, `node_api/helpers/node_macros.h`, actual declaring classes, inherited implementations, hidden templates, wrappers, handwritten and out-of-line bodies. Include `initialise`, `prepare`, `reset`, `process`, `processFrame`, `handleHiseEvent`, `handleModulation`, `setExternalData`, `createParameters`, `createExternalModulationInfo` and setters. Check `SN_EMPTY_MOD` normalization effects. Annotate ambiguity and report unresolved cases separately.

### Acceptance

- Exercise collisions, voice policies, handler detection, scaling and dispatch using the regression cases under C5. Account for all legacy properties and show that extraction preserves qualified identity regardless of registration order.

- Progress: [Extraction audit](reference/C5.2.md) records qualified facts, both ambiguous IDs, direct legacy comparisons, remapped dispatch, verification and remaining per-family checks. Dynamic project flags are not builtin facts.


## C5.3 - Register native families for DSL and handwritten SNEX

### Implementation reflection

#### Discoveries

- Importing any JDSP type constructed all delay types before prepare, reading stale JUCE ProcessSpec dimensions. Constructor sizing now uses setMaximumDelayInSamples. Cold graph extraction also needed tempo names before MainController startup; names are now immutable.
- The headless tool lacks time_stretcher linkage, and timer_logic::ping cannot stand in for the backend custom parameter receiver. Reviewed declarations avoid constructing those host types. Template and container coverage is checked by emitted paths and recipes, not fabricated leaf records.

#### Friction

- The VS debugger locked the Debug compiler PDB. After release the incremental build reported success with an old executable. Timestamp and cdb stack checks identified the stale binary; a full Debug rebuild was needed before verifying the JDSP fix.
- Work paused at a family batch checkpoint despite authorization for the whole milestone. The maintainer had to prompt continuation; subsequent batches proceeded without intermediate sign-off.

#### Follow-ups

- C5.4 should retain the declared jdsp.jcompressor.Treshold spelling and distinguish mono and poly JDSP delay limits. Core table does not write processed samples; no waveshaper execution claim was added.

#### Dogfooding friction

- snex_compiler failed the JDSP processing probe without console diagnostics. An isolated jchorus fixture and a maintainer-run Visual Studio debugger session were needed to identify the allocation failure during jdelay registration.

<!-- end implementation reflection -->

### Project completion review - native DSP findings

Revisit these source observations at wrap-up. See the [C5.3 family review](reference/C5.3.md) for evidence and exclusions. Only JDSP constructor sizing and cold tempo-name lookup were fixed here.

- Check `core.table` with a known non-identity table. The block loop ignores the input sample; the frame loop transforms a local value without writing it back. Verify the intended audio and modulation outputs separately from `math.table`.
- Recheck C1's `fx.reverb::setWidth` writing damping instead of width. Keep Width prose withheld pending DSP review.
- Check block/frame support: `fx.pitch_shift` and `filters.convolution` assert on frame calls; `envelope.silent_killer` has an empty frame body despite block-level voice reset logic. Distinguish intentional block-only support from defects before changing DSP.
- Preserve the public `jdsp.jcompressor` ID `Treshold` for compatibility. JDSP delay limits are 1000 ms mono and 30 ms poly. Host fallback, SNEX template arguments and voice storage differ: `math.abs` accepts NV despite mono fallback; `core.fm` has internal polyphonic storage without an NV argument.
- Keep constructor safety, callback behavior and runtime eligibility separate from structural coverage. Consider a separate DSP correctness audit coordinated with `snex-network-to-snob#D.library-parity` for setter behavior, block/frame parity and cold construction. This is a follow-up suggestion, not a new dependency.

- accepted: Register native families for DSL and handwritten SNEX

- Diff eligible registrations against `snex_jit_NodeLibrary.cpp` and `node_api/helpers/NativeNodeFunctionMap.cpp` by path, voices, channels and guards. Review Faust and `math.neural` exclusions, separately assessing containers, templates, host-dependent and third-party types. Add every missing eligible builtin to both paths and prove imports and processing per family.

### Acceptance

- Deliver reviewed family batches against the inventory. Verify DSL compilation and actual handwritten SNEX instantiation and processing for applicable entries. Document context-specific exclusions, not silent omissions.


## C5.4 - Migrate native help and verify API projection

### Implementation reflection

#### Discoveries

- math.clip clamps samples in block mode but multiplies by the clamped sample in frame mode. The discrepancy was documented without changing DSP.
- The enrichment guide requests reset behavior, but the fx.reverb exploration stopped at r.reset() and the final website prose omitted reset entirely. Following the JUCE delegation exposed the actual delay-buffer behavior.
- dynamics.gate and dynamics.limiter ignore Ratio despite enrichment claims, and filters.allpass retains internal filter history on reset. Help records the observed implementation behavior without DSP changes.
- envelope.silent_killer ignores Threshold and core.recorder State labels are reversed relative to implementation. Both discrepancies were documented without DSP changes.
- Unlike the website prose, control.bang triggers on every high write rather than only rising edges, and control.midi_cc stores EnableMPE without using it.
- Fixed-block containers can end with a shorter chunk. Clone Parallel mode adds results to the original input, whereas Copy mode replaces the input with the summed results.
- The 15 template factories represent six network recipe families that expand into ordinary nodes and containers, without independent DSP implementations or handwritten SNEX types. Equivalent DSL recipes already have structural regression coverage.
- Qualified help covers more paths than the structural catalogue. Host-only descriptions and physical container variants do not imply standalone SNEX bindings.

#### Friction

- LSP tests could mistake a diagnostics notification for a completion reply. Explicitly waiting for document diagnostics resolved the race.
- The diagnostics race recurred in four hover tests during control migration. Synchronizing those checks restored all 24 focused LSP tests.

#### Follow-ups

- The maintainer verified spatial search. C5 retains tooltip, fallback and docs-off checks; see reference/C5.4.md.

<!-- end implementation reflection -->

- archive: Migrated the three help pilots and 24 math nodes to native Javadoc. Added qualified help lookup for node creation and parameter tooltips. Hizywizard regeneration passed.

- archive: Removed the empty fx.reverb handleHiseEvent description and documented reset clearing the comb and allpass delay buffers. Regenerated and verified help.

- archive: Migrated all 42 direct core, envelope and routing records to native Javadoc. Passed 212 Javadoc checks, 23 LSP/OpenAPI tests and 27 graph foundation tests. HISE backend remains unverified.

- archive: Migrated all 48 control nodes, completing native Javadoc for 147 direct DSP leaves with 364 parameter descriptions. Reverb Width remains withheld. Passed 575 Javadoc checks, 24 LSP/OpenAPI tests, 27 graph foundation tests and native family CLI probes.

- archive: Corrected control.delay_cable catalogue classification because its countdown requires processed samples. CLI verified explicit Graph placement succeeds and inline placement is rejected.

- archive: Migrated all 28 containers to native help, reconciled 12 parameter occurrences and two container properties, and removed 17 duplicate description overrides. Hizywizard checks, 670 Javadoc checks, 24 LSP/OpenAPI tests, 27 graph foundation tests and native family expansion passed. HISE editor verification remains outstanding.

- archive: Added deprecation descriptions and tags for the three core.snex_* factories and concise descriptions for core.faust and math.neural. Native help now covers all 180 non-template factory paths. Generation, inventory and 675 Javadoc checks passed. No compiler bindings or DSP changes.

- accepted: Maintainer requested closing C5.4 and moving to consolidated C5 verification with outstanding backend and docs-off checks retained.

- Author `/** @node factory.id ... */` at the public definition: above the concrete class or its template declaration, or above each public `using` alias for a shared implementation. For macro-generated aliases put the comment immediately before each invocation (e.g. `DEFINE_OP_NODE(mul);` and `DEFINE_MONO_OP_NODE(abs);` in `dsp_nodes/MathNodes.h`). Use the explicit qualified tag, not macro expansion or the generic class name. Move the three existing help pilots out of dedicated prose files too.
- Move reviewed `SN_DESCRIPTION` text into the source summary. Migrate dependent `getDescription()` readers, including the extraction fallback, before removing `SN_DESCRIPTION` from migrated builtins. Preserve project and third-party compatibility and docs-off builds. Keep website prose import one-time; regenerate downstream help from source. Update the C5.1 inventory help scan to cover the configured Hizywizard inputs, not just `node_docs/docs`.

- For Phases 4/5, join `base/scriptnodeList.json`, `preliminary/<factory>.<id>.json` and `output/<factory>/<id>.md` under `tools/api generator/scriptnode_enrichment/` by exact path/member. Parse frontmatter and embedded YAML. Report added, removed and unmatched IDs against live registrations.
- Draft ASCII `@node` comments per family from glossary short text, parameter tables, tags, links and reviewed mistakes. Use `glossary.parameters.<id>.desc` vs `parameter-table` groups for short vs extended text. Preserve exact endpoint kinds, convert reviewed mistakes to admonitions and consult `exploration/` for evidence. Review beside source, regenerate with Hizywizard and compare resolved help, preserving fluent exceptions.
- Reconcile the migration baselines against current C++ IDs and YAML. Review polyphony discrepancies, event routing for `dynamics.envelope_follower`, placement for `routing.global_cable`, output discrepancies and `dynamics.updown_comp.RMS`.
- Under `USE_BACKEND`, resolve path/member once for node creation and parameter hover, use short help without Markdown, retain project/missing fallback, index tags and validate related links. Verify the shared OpenAPI pilot. Further native projections belong to `snex-api-catalogue#3.8`; no separate website exporter. Keep the 15 templates as recipes.

### Acceptance

- Verify Hizywizard discovers class, template, alias and both math macro forms by path exactly once. Check regenerated pilot help, no duplicate builtin descriptions and no dependency on prose with docs disabled.
- Verify resolved help in HISE, LSP and the API projection against the inventory. Check the migration and regeneration cases under C5; retain reviewed exceptions such as reverb Width.

- Sync progress: Reconciled all three website sources against 195 live factory paths. Each covers 194 paths; only control.minmax2norm is missing.


- Sync progress: Native help now covers 59 factory paths, including completed analyse, dynamics, filters, fx and jdsp families plus math.expr. Passed 59 binding checks, 22 LSP/OpenAPI tests and 27 graph foundation tests. Remaining families, search tags, website projection and final verification are outstanding.

- Closeout: [C5.4 evidence](reference/C5.4.md) covers 180 non-template paths, classification reconciliation and maintainer-verified tag search. Remaining backend and docs-off checks carry into C5.


## C7 - Resolve logical wrappers through the shared catalogue

### Implementation reflection

#### Discoveries

- Container specialization inputs can come from factory constants, properties, compilation context or injected types. Runtime parameters are distinct from template arguments. Different physical factories can produce the same specialization, so the generated type alone cannot recover the original network representation.
- SNEX container::split uses the same serial member forwarding as container::chain, without signal duplication or accumulation. Source inspection found no equivalent native C++ defect. No execution probe was run.
- WrapBuilder has two parameter forwarding paths. One resolves the wrapped object through InnerData while createSetFunction assumes template argument zero. For wrap::mod the child is at index 1, so incorrect forwarding is suspected but execution remains unverified.
- Native fix_blockx property validation accepts powers of two beyond the processing switch. A manually supplied value of 1024 passes validation but skips child processing. Normal UI choices are unaffected. Factory sizes, editable choices and processing support differ.
- WrapBuilder::InnerData is used outside wrapper registration by parameter, compiled-node, template, complex-type and FFT code. Object exposure and traversal share an enum despite serving different purposes. FFT wrappers use separate registration machinery.
- SNEX wrapper and container registration repeat channel-independent callback signatures for each channel count. Only process and processFrame depend on width. wrap::node hardcodes stereo; whether this limits execution remains unverified.

<!-- end implementation reflection -->


## C7.1 - Shared wrapper descriptors and native cleanup

### Implementation reflection

#### Discoveries

- wrap::data allows an omitted native handler but SNEX requires an explicit one. The round-trip test caught an initially missing strict schema field; requiredOnTarget now survives reload.

<!-- end implementation reflection -->

- accepted: Maintainer signed off on shared wrapper descriptors and native cleanup. All 28 graph foundation tests passed.

- C7 design review covered native containers, SNEX registration and consumers. Preserve scriptnode compatibility and DLL ABI. Keep the public C++ signatures unless a change pays for itself. No clone work, runtime registration changes or exporter selection here.
- Include `bypass::smoothed` from `Bypass.h` alongside the 21 below. Share lightweight signatures between catalogue construction and later SNEX registration without depending on help or constructing the full catalogue in the compiler. Remove disabled duplicate definitions only.

- Extend C4's pilot to the active wrapper templates and aliases in `hi_dsp_library/node_api/nodes/processors.h`. Exclude all clone container work. Classify implementation helpers separately: no public wrapper records for static functions, base classes, default handlers, forwarding traits or disabled definitions.
- Processing: `fix`, `frame_x`, `frame`, `fix_blockx`, `fix_block`, `dynamic_blocksize`, `oversample`, `repitch`, `event`, `no_midi`, `control_rate`, `sidechain`, `offline`. Preserve alias composition (`frame<C,T>` is `fix<C,frame_x<T>>`) and distinguish implementation bases from factory mappings. Check `container.midichain` -> `wrap::event`, `container.no_midi` -> `wrap::no_midi` and `container.modchain` -> `wrap::control_rate` against the exporter. Preserve MIDI routing and suppression diagnostics in `dsl_CableTypes.cpp`.
- Functional: `mod`, `init`, `data`, `no_data`, `no_process`, `skip`. Infrastructure: `node`, `illegal_poly`. Describe target-only wrappers without inventing factories. For `wrap::mod<ParameterClass,T>` record the parameter class at 0 and wrapped node at 1; distinguish direct parameter binding from wrapping without implementing exporter selection here.

### Acceptance

- Verify all 22 structural signatures, argument order, child slots, constraints, defaults and target availability without help. Preserve native oversampling conventions and existing DLL output. Keep new target-only records out of DSL discovery. Update `guidelines/snex/graph-pipeline.md`.


## C7.2 - Ordinary container composition and reversible mappings

### Implementation reflection

#### Discoveries

- The existing inventory check caught missing voice policy on the 25 added records. All use raw mono factory fallback, independent of child polyphony.

#### Dogfooding friction

- Debug compiler conversion printed a missing fx::reverb::handleHiseEvent description assertion at snex_jit_FunctionData.cpp:200. Conversion succeeded and the reverse conversion preserved the graph; no workaround or reverb change.

<!-- end implementation reflection -->

- archive: Implemented reversible mappings for all 27 ordinary containers, preserving imported factory identity and canonical fixed-size authoring. Clone and exporter behavior unchanged. All 29 graph foundation tests and a DSL/XML round trip passed. Maintainer review pending.

- accepted: Maintainer signed off on ordinary container composition and reversible mappings.

- Describe 27 ordinary factories by composition and optional logical wrapper with constant, property or context arguments. Map MIDI, control rate and suppression as reviewed in C7.1. No conditional rules, clone or fallback to serial for missing composition. Keep live implementation internals private. Leave selection to C4.1 and recursive capabilities to `snex-node-capabilities#M2`.

### Acceptance

- Check forward and reverse lookup without the normalizer. Preserve source factory identity, canonical fixed-size authoring and dynamic alternatives. Reject ambiguity and unsupported specializations. Keep generated dynamic factor 0 distinct from runtime exponent 0 and live sentinel -1.


## C7.3 - Simplify SNEX wrapper and container registration

### Implementation reflection

#### Friction

- Local documentation regeneration initially lacked a macOS Hizywizard project and executable. The maintainer generated and built Debug; tools/hizywizard/Builds/MacOSX/build/Debug/hizywizard then regenerated the resource and passed --check.

<!-- end implementation reflection -->

- archive: Shared descriptors now drive registration and help for all eight SNEX wrappers. Removed legacy core::midi and serial-only container::split registrations, simplified callback registration and child resolution, and preserved native scriptnode behavior.

- archive: Documentation regenerated and verified locally. Passed 875 Javadoc checks, 196 SNEX complex tests, 29 graph foundation tests and 3 LSP/OpenAPI tests. Maintainer sign-off pending.

- accepted: Maintainer signed off on SNEX wrapper and container registration cleanup and regenerated documentation.

- Consume shared descriptors for signatures and documentation, not executable inliners. Retire legacy SNEX `core::midi` and its special handling, preserving native `control.midi`. Review serial-only `split`, child indexing, channel handling and duplicate forwarding before changing them. Do not silently advertise serial forwarding as parallel DSP.
- Cross-check `hi_snex/snex_library/snex_jit_WrapperTypeLibrary.cpp` and `hi_snex/snex_docs/snex_docs_Wrappers.cpp`. Direct SNEX registrations in this inventory: `init`, `data`, `event`, `fix`, `fix_block`, `frame`, `mod`, `node`. Reuse existing registration facts; documentation is not proof of binding. Do not infer support from a `wrap.` prefix or add DSL syntax, runtime registrations or a parallel registry.

### Acceptance

- Verify actual registrations and help agree on the eight direct signatures. Update compiler docs, examples and tests for intentional SNEX breaks. Do not infer execution proof from registration.


## C7.4 - Resolve DSL wrappers through the shared catalogue

### Implementation reflection

#### Discoveries

- XML returned integer container properties as strings. Restoring canonical integers from the record fixed SmoothingTime and BlockSize round trips. Dynamic oversampling must also retain its mode when the XML parameter row is absent.

#### Friction

- The known fx::reverb::handleHiseEvent missing description assertion blocked the template runner. Added a documentation fallback for the verified empty native callback, then reran the suite successfully.

#### Deviations

- Retained v4 oversampling factory lists for wire compatibility. Graph factory selection and reverse lookup now use physical composition rather than list order.

#### Dogfooding friction

- Delivery and refinement checkpoints staged only part of the changes. GraphQueries.cpp and GraphWrappers.snex remained untracked, so the index alone did not reproduce the verified working tree.
- The SNEX compiler expand command stopped at SNEX generation not implemented for the new wrapper example. Using convert instead verified DSL and XML conversion but not executable SNEX export.

<!-- end implementation reflection -->

- accepted: Maintainer signed off catalogue-driven DSL wrapper resolution, all 27 ordinary container mappings and the shared query naming refinement.

- Pending naming cleanup: make `wrap::midi` canonical in C++ and SNEX, with `template <class T> using event = midi<T>;` for C++ compatibility only. Map `container.midichain` to `wrap.midi` in the catalogue. Preserve the physical factory ID, XML, DSL syntax and DSP behavior. Other wrapper renames were suggestions, not decisions.
- Preserve existing grammar and spellings, not the pilot whitelist. Derive DSL coverage from all ordinary physical compositions representable in that grammar. Group specializations by logical wrapper. Keep target-only wrappers out and leave clone to `snex-graph-dsl#C4.5`.
- Preserve MIDI routing and suppression diagnostics in `dsl_CableTypes.cpp`. Check validation, cursor and completion alongside normalization.
- Replace wrapper ID lists and naming conventions in `dsl_Normalizer.cpp`, `NetworkHelpers.cpp` and `dsl_Linker.cpp` with shared lookups usable by other consumers without running the normalizer. Keep this independent of C5.4 help migration, C4.1 generator integration and C6 project discovery.

### Acceptance

- Account for every ordinary physical mapping with graph/XML coverage or a specific technical reason for exclusion. Check discovery against actual authoring support, including MIDI and suppression.
- Verify a non-normalizer consumer can resolve the same wrapper IDs, ordered arguments, wrapped object positions and supported projections from the catalogue alone, with help disabled. Check target availability against registrations, including `mod` argument order and the MIDI wrapper (`event` before the rename, `midi` afterwards) without numeric specialization. Reject ambiguous mappings, unknown wrappers and unsupported specializations. Verify target-only records do not become graph syntax or physical factories.
- Round-trip supported frame widths, fixed block sizes and fixed/dynamic oversampling through graph and network projections. Preserve existing DSL spellings, XML factory paths, factor/exponent conversions and diagnostics. Update `guidelines/snex/graph-pipeline.md` and applicable examples.

- C7 follows the completed `snex-javadoc-internal` milestones. Keep structural lookup independent of documentation visibility. Registration alone does not establish execution support: `wrap::init` is registered and internal, but failed the initializer probe on both backends (see [M2](../snex-network-to-snob/FUTURE.md#m2---d-verify-effective-wrapped-callbacks-and-properties)). This is not a C7 blocker.

- Interview context for C7.1-C7.4: the original review was read-only. SNEX prototypes are not compatibility references. Keep dedicated clone handling outside this work and preserve existing DSL syntax.


## C4.1 - Supply qualified headless metadata to ValueTreeBuilder after R

### Implementation reflection

#### Discoveries

- Of 148 leaves, 80 have some SNEX implementation but the exporter accepts only 17. XML probes confirmed rejection of 63 native nodes, including 40 without special resource or modulation requirements. Even math.mul is rejected in an ordinary network unless the control generation path is active.
- All 70 native registrations match catalogue records and channel configurations. All 51 resource-bearing nodes declare slot capacities, but 20 of 64 modulation sources lack known output scaling and leaf records lack SNEX voice argument placement.
- None of the 48 controls is registered as a standalone SNEX node type. Nine execute through generated code. The xfader cable result demonstrates generated forwarding through a Linear-only native helper, not a reusable control::xfader template or execution of the other eight declared modes.

#### Dead ends

- The proposed Linear-only xfader metadata would have encoded a prototype implementation gap as a permanent feature restriction. The review shifted to auditing the full catalogue rather than treating cable fixtures as the feature specification.

#### Friction

- Debug CLI documentation checks for analyse.cable_probe failed on missing summary tags and Value help. Both failures persisted after removing the temporary catalogue extraction hook and rebuilding; they did not block the audit.

<!-- end implementation reflection -->
