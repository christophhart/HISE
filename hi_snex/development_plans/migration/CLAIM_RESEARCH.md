# SNEX claim research

Companion to [the inventory](INVENTORY.md). Q numbers, original source keys and section IDs follow that ledger.
Paths below are repository-relative; `CLI/` abbreviates `tools/snex_compiler/`. Line numbers are snapshot
locators, not stable IDs. Dispositions apply to migration knowledge, not approval of any product milestone.

This is a selective source review. A test location describes what is exercised, not a result. Historical pass
counts and live checks are attributed to their records. No tests, builds, editor sessions or external checkout
checks were performed here. An unresolved claim stays open rather than becoming an implementation task by default.

## Q1 - A and C pilots exist; implementation does not close B6 parity

**Claim.** M:3-11,59-61,93-103 leaves A unchecked despite its summary. C:191 uses `network`; earlier
catalogue references including CLI/README.md:433 say v2. B:386-466 and M separate implementation from parity.

**Inspection.** Under `hi_dsp_library/`, `node_docs/Helpers.cpp:265,500,649-657` validates and builds the
catalogue. `node_docs/CatalogueJSON.cpp:215-221` writes v3 and rejects non-v3 input. See the pilot and v2
rejection fixtures in `hi_snex/unit_test/snex_GraphFoundationTests.cpp:1110-1153,1308-1319`.
`dsl/dsl_Parser.cpp:196-198,276` distinguishes `define` placement from `export` assembly alongside `const`,
`using`, `template` and `import`; `CLI/test_cli_additions.py:120-137` rejects `network Old`.

- C1-C3: `node_docs/docs/Fx.cpp:5-6`, `node_docs/metadata/Control.cpp:6` and `node_docs/metadata/Envelope.cpp:6`.
  Preserve Width review hold: `dsp_nodes/FXNodes.cpp:93-96` assigns damping in `reverb::setWidth`.
- C4: `dsl/dsl_Linker.cpp:109-133` and `dsl/dsl_NetworkReader.cpp:16-18,125` map oversampling both ways.
- B6: `dsl/dsl_Evaluator.cpp:196` handles inverse ranges; `dsl/dsl_Compiler.cpp:168-185` diagnoses before
  writing. `CLI/graph_tests/check_templates.py:177,209` checks structure, `CLI/test_lsp.py:395,435,448`
  covers tooling. Neither compares interpreted and exported DSP.

**Disposition.** Treat A and C1-C4 as implemented pilots, not bulk C5 or accepted parity. Retire the obsolete
keyword and v2 instructions. Keep B6.5 live editor and scaling comparisons open. B:452-454 reports local
parser/capture checks only for the grammar; see Q6. M0's CDB assertion baseline remains unknown (M:54-58).

## Q2 - D0.1 is not D0 or E

**Claim.** N:1-71,143-168 supersedes early inheritance failures and reports an 'empty' chain, while requiring
standalone audio proof and generated repetition.

**Inspection.** `CLI/test_cli_additions.py:43-61` has an empty derived body and `parameter::empty` but one
real `math::add<NV>` child. It compiles both voice modes, deletes the source and validates only the final
polyphonic artifact's properties and callbacks. No audio comparison. `hi_snex/unit_test/` contains
`snex_jit_SnexComplexTests.cpp:3338-3376` for inherited stereo processing; the playground fixture
`tools/snex_playground/test_files/inheritance/template_parameter_list.h:17-49` uses handwritten add/mul/add
controls. `CLI/graph_tests/GraphDemo.snex:13-30` has a non-HQ gain/tanh/gain branch but fixed gains, not the
requested independent Drive/Volume reference.

`hi_dsp_library/dsl/dsl_Compiler.cpp:176-209` supports network output but explicitly fails SNEX generation.
`hi_snex/snex_cpp_builder/snex_jit_ValueTreeBuilder.cpp:237-259,288-309` retains JIT alias and DLL paths;
this is not evidence of E's inherited wrapped generator. Direct XML conversion need not use the DSL.

**Disposition.** Preserve handwritten progress and N's reported macOS Debug 989 playground, 9 focused CLI
and 50 LSP passes. Do not reopen every old probe or close the split discrepancy from serial fixtures.
Keep three distinct results outstanding: reference render, handwritten standalone reload, generated standalone
reload. Match channels, inputs, initial state, controls, automation, reset and tolerances without source files,
XML, DLL or live network at reload. E repeats the proof; do not make E a prerequisite of starting D0.

## Q3 - Portable transport retired, not MIR or network builders

**Claim.** M:107 names a prerequisite that N:3-6 and S9:320-379 report implemented. Heap H7, FFT and AN
retain portable results; `guidelines/development/HiseScriptSnex.md:64-72` suggests network-JIT cleanup.

**Inspection.** Under `hi_snex/`, `hi_snex_62.cpp:9-14` includes MIR and `hi_snex.cpp:112-121` retains the
interpreter. `snex_snob/SnobExporter.cpp:40-104` writes prepared source. `snex_snob/SnobArtifact.h:52-54`
and `snex_snob/SnobArtifact.cpp:463` specify and enforce v9. `snex_snob/SnobRuntime.cpp:203-219` restores
parameter enums, recompiles locally and compares interfaces. `snex_snob/SnobRuntimeTests.cpp:487-491`
contains raw-MIR rejection coverage. Source-free reload means no original files, not absence of embedded code.

`snex_components/snex_WorkbenchData.cpp:302` still uses the builder in Q2. Under `snex_library/`, see
`snex_jit_ContainerTypeLibrary.cpp:119,222-229`, `snex_jit_ParameterTypeLibrary.cpp:379,436` and
`snex_jit_WrapperTypeLibrary.cpp:337,664,817` for chain/split, parameter and wrapper registrations/inliners.

**Disposition.** Archive transport retirement as implemented. Preserve native MIR, interpreter and shared
builders. Historical portable tests and v8 exchange are not current v9 evidence. S9:7-20 reports initial
maintainer loading smoke and 960 playground/41 CLI checks; keep S9:350-351 configuration, headless, Release,
fixture and cross-platform checks open. No exhaustive old-name or catalogue-remnant audit. Reusable MIR
programs (I) are a different proposal; S9's local priority vs M's D0 remains a roadmap decision.

## Q4 - Three execution contexts, different completion states

**Claim.** W:140-157,465-510 reports live migration pending. H:1-13,138-181 reports experimental live
success. The compiler README:55-56 limits imports/execution and the playground README:170-172 denies stepping.

**Inspection and disposition.** Host paths here start at `hi_scripting/scripting/`.

- **Legacy nodes still active.** `scriptnode/snex_nodes/SnexSource.h:688-724` attaches WorkbenchData;
  `scriptnode/api/DspNetwork.cpp:2554-2573,2733-2754` caches and triggers legacy compilation.
  `scriptnode/node_library/HiseNodeFactory.cpp:1143-1149,1532-1534` registers timer, oscillator and node
  consumers. `ScriptProcessor.cpp:924-943,979-982` separately attaches graph sessions to the shared pool.
  Keep W's remaining cutover and channel, isolation, external data, paused recompilation and target checks;
  do not schedule shared-pool infrastructure from scratch or infer that every live consumer has migrated.
- **CLI vs host.** `hi_snex/snex_cli/snex_CommandLineRunner.cpp:696-756` expands authoring source, not a
  running network. `hi_dsp_library/dsl/dsl_Compiler.cpp:125-166` validates local imports. Guarded host
  `scriptnode/api/DspNetwork.cpp:1909-2018,2124-2164` creates local SNOBs or placement sessions for an
  interpreted network. Neither graph-to-graph execution nor E follows. Preserve H's live report without
  inferring individual factory, Trimmer breakpoint, modulation and repeated switch results from it.
- **Standalone worker.** `tools/snex_playground/Source/PlaygroundTaskRunner.cpp:123-153,198-258` forwards
  debugger actions. `hi_snex/snex_components/snex_SnexSessionEditor.cpp:316-333` wires steps;
  `hi_tools/mcl_editor/code_editor/Gutter.cpp:1254-1269` routes pointer moves. `hi_snex/snex_interpreter/`
  `snex_Engine.cpp:314-393,491-529,569-661` implements frame checks, stepping and snapshots. Retire blanket
  absence claims. Actual shortcut/drag behavior, conditional/blink support and the 'Pause next test' control
  remain unconfirmed. Keep native interruption limits and host restrictions (`ScriptProcessor.cpp:2828-2859`).

## Q5 - API catalogue: partial checklist, real preview

**Claim.** A:296-353 leaves collection, CLI dispatch and validation unchecked despite the builtin closeout
at A:1-17. CLI/README.md:398-439 describes a preview, limited stripping and catalogue v2.

**Inspection.** `hi_snex/snex_docs/Helpers.cpp:311-356` builds 33 base records, including Globals, Math,
ranges, index types and heap, plus conditional reverb (`hi_snex/hi_snex.cpp:128-138` requires API docs,
scriptnode docs and either metadata or graph preprocessing). `CLI/Source/Main.cpp:86-89` guards dispatch with
`HISE_INCLUDE_SNEX_API_DOCS`. `CLI/Source/snex_ApiExport.cpp:8-24` requires exactly command and output path,
then writes an OpenAPI preview. `CLI/test_lsp.py:809-846` compares two exports byte-for-byte, checks signatures
and examples and expects the base schemas plus `fx.reverb`. Lines 741-807 also check selected wrapper
completions and send examples for diagnostics without execution. This is partial optional-library coverage,
not all-library export or a strict CLI mode. `CLI/test_stripped.py:31-68` checks command
rejection and selected binary strings, not every possible prose source.

**Disposition.** Retire the two-class limit and blanket 'add CLI' instruction. Preserve registration identity,
determinism and completion parity. The 33 count is not a fixed total across build flags. `--strict` would be
rejected, not silently enabled. Keep strict validation, optional libraries, broader schema and viewer review
separate. Scriptnode catalogue numbering (Q1) is not OpenAPI 3.0.3. A reports Windows Debug 28 protocol/export,
53 diagnostics and three stripped checks, validator success and maintainer viewing of two classes only. No
full publication, exhaustive stripping or optional-library acceptance follows.

## Q6 - LSP: implementation is not G1

**Claim.** LSP:239-265,316-340 reports Zed diagnostics and completion confirmed, L5 implemented, G1 pending.
CLI/README.md:441-479 describes navigation and an external grammar handover.

**Inspection.** `CLI/Source/Main.cpp:75-84` requires `--lsp` alone. `CLI/Source/snex_LanguageServer.cpp:89-117`
advertises UTF-16 full sync and routes hover, definition, symbols, completion and references.
`CLI/Source/snex_LspNavigation.cpp:8-15,38-65` checks source tokens and restricts references to graph symbols
in the document. `CLI/test_lsp.py:571-659` exercises unsaved snapshots, edits, positions, close, receivers,
symbols and macros via server requests, not a running editor.

**Disposition.** Keep L5 as implemented; graph references do not imply general workspace references. The
handoff reports 35 Windows Debug protocol/export passes and direct deployed-server responses. Those are not
additional live Zed checks. Retain the maintainer's earlier confirmations only for their stated scope. Confirm
repair, insertion/ranking vs embedded editor, hover, navigation and highlighting without a server in Zed.
Grammar publication, revision pin and reinstall are external, unverified here. Keep explicit maintainer G1
acceptance before standalone DAP D1-D3; graph debugger progress cannot satisfy it.

## Q7 - Sequential reset exists; v9 does not carry authoring policy

**Claim.** E7:9-35 distinguishes sequential isolation, the hardcoded callable test and a compatibility gap.

**Inspection.** Under `hi_snex/`, `snex_public/snex_Session.cpp:285,308` passes creation context and records
exclusivity. `snex_public/snex_jit_JitCompiler.cpp:197-200,448` applies context checks and handles the pragma;
`snex_cpp_builder/snex_jit_SnexSessionExporter.cpp:199-200` rejects exclusive C++ exports. The exporter and
runtime in Q3 do not persist and reapply that context; `snex_public/snex_jit_JitCompiler.h:122,194` defaults
raw checks off. Rechecking the artifact interface is a different guarantee.

`snex_cli/snex_Scenarios.cpp:15-53,61-71` handles callback rebinding and adapter lifetimes;
`snex_core/snex_jit_JitCompiledFunctionClass.cpp:63-71` restores bytes with inactive roots and reconstructs
them. `CLI/test_cli_additions.py:978` checks fresh globals. `unit_test/snex_jit_SnexComplexTests.h:88` and
its `.cpp:90-169` register and define `testHardcodedCallableReset` for binding reset and nested dispatch.

**Disposition.** Keep the v9 policy decision open. Sequential reset is more than DSP reset, not simultaneous
instance isolation. Preserve E7's reported Windows maintainer smoke and 18 sweep renders separately; no
recorded result established here for the hardcoded callable test.

## Q8 - Implemented binding subset, not a general FFI

**Claim.** `guidelines/development/HiseScriptSnex.md:3-53` describes a design and one-argument creation;
FFI:109-end describes buffers alongside a three-scalar limit.

**Inspection.** Under `hi_scripting/scripting/`, `api/ScriptingApi.cpp:3497` uses onInit-only
`createSnexObject(fileName, instanceId)`. `api/ScriptingApiObjects.cpp:8097-8131,8287-8342` registers bindings
and checks callback arity. `hi_dsp_library/snex_basics/snex_Callable.h:44,110-122,193-200` limits argument
count to three and clears borrowed views. Its `.cpp:139-150` permits block arguments but rejects ordinary
block returns and events. `hi_snex/snex_public/snex_Session.cpp:482-565` filters callable types;
`hi_scripting/scripting/ScriptProcessor.cpp:1447-1459` specially registers `Buffer.createPooled`.

**Disposition.** Replace the blanket design-only and scalar-only descriptions with the scoped binding contract.
Do not generalize a factory exception to returned views. Keep the consumer audit: `api/ScriptingApiObjects.cpp`
lines 7109-7128 show backend-only synchronous safety checking there; `api/ScriptBroadcaster.cpp:3430-3451`
checks safety inside a successful callable cast. These sites do not prove end-to-end frontend safety or payload
compatibility. Pooled lifetime across recompiles and frontend parity remain unverified. Reported layout fixtures
do not establish named schemas, general reference transfer or cross-language stepping.

## Q9 - Nested inline regression: current outcome unknown

**Claim.** `tools/snex_playground/README.md:186` reports an interpreter null receiver vs JIT result 4 under
`--O:Inlining`. `tools/snex_playground/test_files/regression/nested_inline.h:3-23` expects 4 through relay/set.

**Inspection.** Under `hi_snex/snex_interpreter/`, `snex_InterpreterDataExpressions.cpp:612-645` skips the
callee scope for inline argument initialization before resolving `this`; `snex_InterpreterInlineStatements.cpp`
lines 715-736 also use caller scope. This addresses the suspected mechanism. `hi_snex/unit_test/`
`snex_jit_UnitTests.cpp:584-625` discovers fixtures, but `hi_snex/hi_snex.h:190-199` does not enable Inlining
by default. `tools/snex_playground/Source/Main.cpp:679-689` selects it for O2/O3, not O1.

**Disposition.** Keep the historical reproducer, not a confirmed current defect or verified fix. A paired
interpreter/JIT result with input 4 and explicit Inlining is still needed to settle it; aggregate suite counts
do not identify that combination.
