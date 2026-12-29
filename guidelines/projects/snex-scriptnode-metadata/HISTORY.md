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

## C5 - Library-wide extraction, one-time migration and consumer coverage

The initial `dsp_nodes` scan found 152 `SN_EMPTY_*` uses, 19 handwritten empties and five `handleModulation` false bodies; these are occurrences, not nodes.

Migration baselines are for review, not quotas:
- 194 paths including 15 templates; 392 parameters on 152 paths. Base/preliminary ID sets match but 21 orders differ. Initial scan: 347 short, 390 long, 392 combined.
- 11 base/preliminary poly differences (ten mono math operations and `core.snex_node`); 13 website vs preliminary.
- 23 output differences: seven switches lack `ModulationTargets`; 16 clone/pack/dynamics cases have that child but no preliminary output. `dynamics.updown_comp.RMS` is declared and base 1, preliminary 0. Historical 32-name totals are not the registration coverage criterion.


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
