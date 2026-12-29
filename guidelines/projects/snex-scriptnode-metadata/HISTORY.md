# History - snex-scriptnode-metadata

### Source-reported history

Source: `hi_snex/development_plans/migration/drafts/snex-scriptnode-metadata.md`. The controlling local roadmap is M:A and C1-C4 as implemented pilots, then C5 coverage. The old unchecked A and phase order are superseded. Phases 1/1a supply contract detail, 2/3 extraction and completion checks, and 4/5 bulk migration and release checks. Pilot evidence is not acceptance of every binding or interpreted/exported DSP.

Context only, not gates: [C source](../../../hi_snex/development_plans/migration_payload/SCRIPTNODE_METADATA_PLAN.md), [roadmap](../../../hi_snex/development_plans/migration/drafts/snex.md), [ownership](../../../hi_snex/development_plans/migration/ARCHITECTURE.md), [inventory C](../../../hi_snex/development_plans/migration/INVENTORY.md) and [Q1 evidence](../../../hi_snex/development_plans/migration/CLAIM_RESEARCH.md).

## A - Structural catalogue, configuration and network projection

Roadmap M:A is an implemented pilot. The structural and configuration contract comes from Phases 1/1a. Paired `node_docs/{metadata,docs}/` definitions and `hi_snex/unit_test/snex_GraphFoundationTests.cpp` support the pilot and v2 rejection claims. Q1 evidence: tests 1110-1153,1308-1319; `CatalogueJSON.cpp:215-221`, `Helpers.cpp:265,500,649-657`. `tools/snex_compiler/test_cli_additions.py:120-137` rejects `network Old`; `dsl/dsl_Parser.cpp:196-198,276` distinguishes placement from assembly. `graph_tests/check_templates.py:177,209` and `test_lsp.py:395,435,448` check structure and tooling, not B6 live editor or audio parity.

## C1 - End-to-end fx.reverb metadata and SNEX pilot

`fx.reverb` is the `Fx.cpp` pilot. In `hi_snex/`, `snex_docs/snex_docs_NodeLibrary.cpp` projects `snexInclude`, Class and Method; `snex_library/snex_jit_NodeLibrary.cpp` attaches metadata after registration via `StructType::setApiMetadata`. `reverb::setWidth` writes damping in `hi_dsp_library/dsp_nodes/FXNodes.cpp`, so Width prose is withheld. OpenAPI reverb needs both docs layers and structure (`hi_snex.cpp:128-138`). `test_stripped.py` checks a binary built without either docs layer; playground covers both overloads.

## C2 - control.xfader choices and switch-slot pilot

`Control.cpp` is the `control.xfader` pilot. `ChoiceBindings.snex` checks `Type:LP` vs `Type:0` for verified zero-based unit steps.

## C3 - envelope.ahdsr endpoint and placement pilot

`Envelope.cpp` is the `envelope.ahdsr` pilot, with `EnvelopeEndpoints.snex` covering the endpoint distinction.

## C4 - wrap.oversample reversible network pilot

`hi_dsp_library/dsl/dsl_Linker.cpp` and `dsl_NetworkReader.cpp` map fixed factor/exponent paths and dynamic `Oversampling` both ways.

## C6 - Project node catalogue and shared language metadata

Transferred from `snex-compiler-usability#M5`. `snex_GraphCompletion.cpp` currently creates a builtin catalogue. The intended extension is a project-scoped combined catalogue, not a second completion implementation. Document lifetime belongs to `snex-external-editor#L6`.

## C5 - Library-wide extraction, one-time migration and consumer coverage

The initial `dsp_nodes` scan found 152 `SN_EMPTY_*` uses, 19 handwritten empties and five `handleModulation` false bodies; these are occurrences, not nodes.

Migration baselines are for review, not quotas:
- 194 paths including 15 templates; 392 parameters on 152 paths. Base/preliminary ID sets match but 21 orders differ. Initial scan: 347 short, 390 long, 392 combined.
- 11 base/preliminary poly differences (ten mono math operations and `core.snex_node`); 13 website vs preliminary.
- 23 output differences: seven switches lack `ModulationTargets`; 16 clone/pack/dynamics cases have that child but no preliminary output. `dynamics.updown_comp.RMS` is declared and base 1, preliminary 0. Historical 32-name totals are not the registration coverage criterion.
