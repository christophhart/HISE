# History - snex-graph-dsl

### Source-reported history

The controlling local roadmap in `hi_snex/development_plans/migration/drafts/snex-graph-dsl.md` owns M0/M1, B, deferred C4.5 and optional offline B:X. M0/M1 and B2 through B6.6 have implementation evidence, not blanket language coverage or DSP acceptance. B6 scaling verification is the current starting point.

Source references: [B](../../../hi_snex/development_plans/migration_payload/GRAPH_DSL_PLAN.md), [M](../../../hi_snex/development_plans/migration_payload/SNEX_META_PLAN.md), [architecture](../../../hi_snex/development_plans/migration/ARCHITECTURE.md), [inventory](../../../hi_snex/development_plans/migration/INVENTORY.md), [Q1](../../../hi_snex/development_plans/migration/CLAIM_RESEARCH.md).

## M0 - Shared vocabulary-driven token cursor

Implementation evidence covers `hi_tools/hi_dev/TokenIterator.h`, `hise::TokenIterator<Vocabulary>` and the SNEX `ParserHelpers::TokenIterator` adapter. The reported Debug check excluded CDB.

## M1 - Graph embedding, preprocessing and source-preserving expansion

Implementation evidence covers SNEX graph preprocessing, source mapping and expansion. Graph generation can still stop at `SNEX generation not implemented`.

## B2 - Declarations, audio composition and identity-preserving expansion

Implementation evidence includes declaration and contextual-property parsing in `dsl_Parser.cpp:196-198,276`. `tools/snex_compiler/test_cli_additions.py:120-137` covers rejection of `network Old`.

## B3 - Scoped cables, public parameters and external data

Implementation evidence covers the source-owned edge model, scoped linking, parameter records and external-data mapping.

## B4 - Components, graph templates and nested parameter interfaces

The 28 containers were an inventory snapshot. The 15 `graph_tests/templates/` comparisons against `StaticNodeWrappers.cpp` cover mid_side, dry_wet, feedback_delay, bipolar_mod, freq_split2-5 and softbypass_switch2-8. See `graph_tests/check_templates.py:177,209`. `NodeContainer.cpp` registers factories; `NodeContainerTypes.h` distinguishes the three `ParallelNode` types.

## B5 - Incomplete-source completion and hover

Implementation evidence is reported for B5 without blanket language coverage.

## B6.1 - Graph-local immediate constants

Implementation evidence is reported for the B6 scaling sequence. Starting points are `tools/snex_compiler/graph_tests/` and `hi_snex/unit_test/snex_GraphFoundationTests.cpp`.

## B6.2 - Parameterized range constants and shorthand

Implementation evidence is reported for range constants and shorthand.

## B6.3 - Inline expressions and endpoint-driven operator scaling

Implementation evidence is reported for occurrence-specific expression lowering and operator scaling.

## B6.4 - Range matching and connected oversampling specialization

Implementation evidence includes matching and connectivity-dependent specialization. Oversampling references are `dsl_Linker.cpp:109-133` and `dsl_NetworkReader.cpp:16-18,125`.

## B6.5 - Raw cables, typed conversions, unit diagnostics and scaling proof

The maintainer confirmed the `control.minmax2norm` editor behaves as expected. macOS Debug: 21 `graph_foundation` cases and 12 graph LSP tests passed. The structural checker was run in memory with direct Debug CLI output instead of Windows CDB. All 15 recipes and 20 graph fixtures including `RawCables` and `Conversions` passed round trips, along with warning and rejection checks, after excluding `clone.snex` (unexpected `@` at 248:23 in the unfiltered run). This checks graph structure, not DSP equivalence. Interpreted versus exported DLL sweeps remain outstanding.

## B6.6 - Template endpoint bindings and editor scaling intelligence

Implementation evidence includes local C++-derived Tree-sitter parses and capture queries. These do not verify external grammar publication, Zed revision pin, reinstall or live behavior.
