# Retrospectives - snex-dsl-libraries

## 2027-01-01 - Completed

### Closure assessment

**Complete through L6.4.** The project delivered the North Star's source-level reuse model for graph DSL constructs and handwritten SNEX. Consumers can share parameterized definitions, retain earlier installed implementations and keep helpers private without publishing separate processors. PLAN.md and HISTORY.md explicitly record acceptance through L6.4.

The original proposal's broader compatibility goal is only partly demonstrated. Structural relocation and version isolation have evidence; equivalent sound after asset transfer and source-free deployment remain integration questions. The former L7 was transferred, not accepted. `snex#Libraries.verify` and `snex#Libraries.examples` split that remaining proof and publication work (both projects' FUTURE.md).

### Minimal usage

From the repository root with the documented Debug `snex_compiler` on PATH, run the standalone mixed library fixture. No consuming processor is required.

```sh
snex_compiler test-library --input:tools/snex_compiler/fixtures/LibraryTests.snexlib
```

Expected: `Library tests passed: 3/3; assertions: 4/4`. The fixture interleaves a SNEX counter suite, a cable assertion and a final shared-state check. Failure returns nonzero.

Sources: `tools/snex_compiler/README.md:162-176`, `tools/snex_compiler/fixtures/LibraryTests.snexlib`, `test_project_context.py::test_library_runs`.

### Architecture and proposal outcomes

- **Source identity rather than artifact identity.** Project selection was reused, but the processor inventory could not represent private sources or failed lookups. A lazy project snapshot records resolved dependencies, candidate changes and source contents. This detects repaired imports, newly installed floating winners and same-version replacements without treating libraries as processors. Bare imports select the highest numeric release or sole unsuffixed entry; mixed families and partial pins are rejected. A pin selects installed source, not immutable historical sound. (`snex_SourceLibraries.cpp::select`, `isStale`; HISTORY L0-L1.)
- **Binding before compilation.** Existing graph analysis normalized too early for declaration indexing. L2 separated metadata-aware binding from DSP generation. L3 grants friendship on qualifying pinned family/block edges rather than changing a shared public namespace. L4 binds bodies in their defining scope, arguments in the caller and creates independent placements on use. This preserves declaration identity through aliases without eagerly expanding unused exports. (`dsl_LibraryBinder.cpp::Compiler::bind`; `snex_SourceLibraries.cpp::Traversal`; `snex_LibraryBlockTests.cpp::testLibraryComposition`, `testLibraryExpansion`.)
- **Handwritten reuse without a new include grammar.** L5 kept pins and aliases in DSL compatibility entries, exposing wrapped types through qualified SNEX names. L5.1 added native namespace exports with native identity rather than release-specific renaming. The final C++ refinement supports ordinary included namespaces without the initially required `#pragma snexclusive`; restrictions on user namespaces remain. Generating SNEX types from graph compositions was not delivered or required. (`SourceLibraries::prepareHandwritten`; `snex_ProjectExport.cpp`; `test_native_namespace_cpp_export`.)
- **Authoring became a deliverable in its own right.** L5.2 extended the production generator for scalar cable tests rather than introducing a simulator. L5.3 replaced `test` with `run` and abandoned an implicit test namespace in favor of conditional `#test` sections. This preserves ordinary lookup and isolates test-only code from imports. L6.3 connects standalone validation to one associated consumer, distinguishing compilation failure from assertion failure. (`snex_Session.cpp::runLibraryTests`; `SourceLibraries::compileLibraryTests`; `ScriptingPanelTypes.cpp`; HISTORY L5.2-L6.3.)

### Implementation obstacles and lessons

Block-local offsets were not unique across files, and repeated placements could fail at the same definition offset. Disjoint compilation ranges and per-diagnostic origin traces solved different problems: identifying the declaration and identifying the failing invocation. Preserving newlines during handwritten name rewriting avoided shifting subsequent diagnostics. (`dsl_Compiler.cpp`; HISTORY L4, L6; `test_linked_source_locations`.)

The library editor has no executor. L6.4 forwards commands to the running graph session and uses concrete placement IDs instead of maintaining another interpreter or expansion hierarchy. Probes publish the latest value through lock-free storage, leaving presentation off the audio thread. (`AnalyserNodes.h::cable_probe`; `dsl_Linker.cpp::placementId`; `DspNetwork.cpp::readLiveCableProbes`; `snex_Engine.cpp::resolveBreakpointTargets`.)

Saved-file refresh replaced the original cross-document overlay ambition. Separate per-root watch sets preserve library dependencies when ordinary HiseScript parsing fails. External saves refresh authoring information without executing tests or automatically replacing running DSP. This is a deliberate boundary, not evidence of full unsaved-buffer synchronization. (`ScriptProcessor.cpp::JavascriptProcessor::LibraryWatches::dependencyCallback`; SPEC L6; HISTORY L6.2.)

### HISE and tooling friction

HISE reused backend sessions whose directory could refer to Scripts or Networks rather than the project. Resolving the current file-handler root at analysis time avoided stale context. A dropdown-only graph could also lose a compilation failure during an empty script pass; propagating graph failure to root compilation enabled reliable retry. The maintainer confirmed the failure/retry path (HISTORY L1, L6.3).

CLI friction was distinct from library semantics: `compile` treated globs literally, a second JIT pass lost project context, and unfinished `expand` generation made `convert --stdout` the useful structural check. Debug parity traces timed out until comparisons accumulated mismatches instead of returning early. The L6 documentation sync failure required manual recovery; its resolution is not established (HISTORY L3-L6.1).

### Verification and limits

- `test_project_context.py::test_library_network_transfer` compares converted XML across file-to-directory refactoring and project relocation. `testLibraryExpansion` checks independent placements, unused definitions and diagnostic frames. These support the original structural proof, not rendered-audio equivalence.
- L5.2 records maintainer confirmation of four HISE probe checks and the cable fixture. L5.3 records 371 automated tests and the mixed fixture's 3/3 runs and 4/4 assertions. These are historical results, not fresh execution.
- `fixtures/native_parity/README.md` and `test_native_parity` cover selected observable transitions for six builtin families at JIT O0/O3. They establish neither ABI nor performance equivalence. Generated-header inspection and JIT, interpreter and SNOB execution do not establish a native build of the generated project (`test_native_namespace_cpp_export`; HISTORY L5.1).
- L6.4 acceptance explicitly includes confirmation of live probe nodes, not live original-source breakpoint filtering, stepping or resume. Automated mapped stops and probe identities do not validate editor presentation. `snex#Libraries.examples` retains these checks alongside clean-project transfer, DSP comparisons including an older pin and runnable examples. `snex#Libraries.verify` owns private-helper exclusion and source-free exported reload.

### Ownership and remaining proposal disposition

`snex-dsl-libraries` implemented library binding, expansion, authoring tests and placement debugging. `snex-graph-dsl` B6.5 supplied conversion semantics; `snex-interactive-graph` H5.3 supplied contextual completion. The compiler ownership review found no performance implementation to merge at the reviewed revision (SPEC, Compiler ownership review).

Library-aware external completion, hover, definitions and saved refresh exist, but `snex-external-editor` L6 retains broader per-document and simultaneous-project context work (`snex_LanguageServer.cpp::refreshLibraries`; `test_lsp.py`; external-editor FUTURE.md). Metadata C4.1 owns replacement of temporary JIT factory/scaling checks; network-to-SNOB M4.1 owns further modulation deployment and external table forwarding. Neither is unfinished local library work.

The original selector and layout questions were settled. General graph-to-type generation and source-backed builtin replacement remain exploratory. The reserved `hise::` spelling is not a shipped builtin library. L5/L5.1 also recorded local O3 range-loop, span-copy and generated-index discrepancies independently of libraries; their current status is unknown.

### Knowledge transfer

The handover to `snex#Libraries.verify` and `snex#Libraries.examples` is recorded. The source owner, `snex-dsl-libraries`, should carry its resolution, compatibility and verification boundaries into the parent's published examples and `guidelines/snex/graph-dsl.md`: especially installed-source pins, public versus friend access, conditional test isolation and the distinction between structural and audio proof. Preserve snapshot lifetime, per-diagnostic provenance and placement identity in `guidelines/snex/graph-pipeline.md` for downstream compiler and editor maintainers.

### Possible follow-ups

- Isolate the historical O3 repeated range-loop MIR failure in a local SNEX compiler regression independent of library linking.
- Compare interpreter and JIT behavior for the recorded templated span-copy discrepancy using the local-code reproducer.
- Exercise generated C++ index::clamped::getFrom::limit in a standalone templated-method regression without weakening export checks.
- Evaluate source-backed builtin replacements separately against explicit ABI, numerical and performance criteria before considering native registration changes.
- Explore graph-to-SNEX type generation for a fully applied native chain with a closed parameter interface, using existing exporter eligibility rather than assuming wrapped graph compositions qualify.
