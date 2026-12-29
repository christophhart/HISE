# History - snex-external-editor

### Source-reported history

### Roadmap and sources
The controlling discussion is `hi_snex/development_plans/migration/drafts/snex-external-editor.md`. It reports L1-L5 implemented and identifies live Zed review as the next work, not new protocol implementation. The numbered Milestone 1 and Milestone 2 headings are umbrellas for the named language-server and debugger deliverables.

Sources: [LSP handoff](../../../hi_snex/development_plans/migration_payload/editor-protocols-handoff.md), [inventory](../../../hi_snex/development_plans/migration/INVENTORY.md), [Q6](../../../hi_snex/development_plans/migration/CLAIM_RESEARCH.md), [landscape](../../../hi_snex/development_plans/migration/ARCHITECTURE.md), [roadmap](../../../hi_snex/development_plans/migration/drafts/snex.md).

### External extension handover
In the separate `hise-external-editor-extensions` checkout, `zed-snex` associates `.snex` and launches the private `bin/` copy under the extension work directory, not PATH or linker output. The CLI Debug workflow refreshes that copy when installed. The Rust launcher resolves `bin/` under `PWD` and passes `--lsp` alone. The dev extension links to the source checkout.

A past `block_comment` configuration failure required both `prefix` and `tab_size`. `cargo fmt --check` and offline `cargo check` for `wasm32-wasip2` passed for the launcher, not as verification of the later grammar handover. Parser/capture checks do not establish live highlighting.

### Comparison references
HISEScript `lsp_specs/LSP_PROXY.md`, `lsp_specs/LSP_REST.md` and `hi_backend/backend/ai_tools/LspRest.cpp` are comparisons only. For parity issues compare `hise-cli/src/lsp/server.ts` and `server.test.ts` with `LspRestState::readQuery`, `resolveLocation`, `locationObject`, `mapCompletionEdit` and `analyze` in `LspRest.cpp`. See sibling `tests/ServerUnitTests.cpp` for lifecycle and Unicode cases. `MergedCallbackDocument::toCharacterIndex()` and `toLspPosition()` in `hi_scripting/scripting/ScriptProcessor.cpp` also serve `DapRest.cpp`.

## L1 - Shared headless language queries

`hi_tools/mcl_editor/code_editor/Autocomplete.{h,cpp}` was split into shared synchronous queries and GUI-owned threaded behavior. `hi_snex/snex_components/snex_DebugTools.cpp` supplies six providers through `snex::debug::addCompletionProviders()`. A removed one-shot probe found local `value`, `Math.sin` and replacement ranges without a window or dispatch loop.

L1-L2 Windows Debug/x64 evidence included 39 playground diagnostics cases after the split, Timeline with 156 checks and JIT O3 IdentityPlayer with 4. An earlier embedded-editor completion check after extraction did not establish insertion parity or macOS results.

- accepted: Maintainer sign-off on recorded headless, playground and runtime checks. Generated AppConfig.h now explicitly enables both HISE_NO_GUI_TOOLS and HISE_INCLUDE_DIAGNOSTIC_TOOLS.

- Verify effective `JuceLibraryCode/AppConfig.h` after maintainer-coordinated project regeneration. Early evidence used the module default.
- Recheck declaration and unity guards, shared provider registration and headless versus GUI ownership.
- Compare `TextDocument.cpp` (`createAutocompleteData()`) with `CompletionContext::parse()`, including template arguments, calls and indexing independently of type resolution.
- Recheck shared parser fixes in the embedded editor with the maintainer.

### Acceptance

- Exercise synchronous and GUI collections with background work disabled using `snex_diagnostics` as described in `tools/snex_playground/README.md`.
- Confirm source-dependent completion remains available without a window or dispatch loop and that locals are not reused across edits.
- Preserve Timeline and JIT O3 IdentityPlayer runtime behavior.

## L2 - Protocol framing and LSP lifecycle

`snex_ProtocolTransport.{h,cpp}` and `snex_LanguageServer.cpp` implement framed transport and ordered server work. Eight Windows Debug/x64 protocol tests covered split writes, UTF-8 IDs, framing errors, mode exclusivity, queued cancellation under pipe backpressure, no stray stdout and clean shutdown.

- accepted: Maintainer sign-off on recorded Windows Debug/x64 protocol and lifecycle coverage. No macOS result claimed.

- Check advertised capabilities against dispatch in `snex_LanguageServer.cpp:89-117`.
- Retain framing, lifecycle and cancellation regression coverage when changing the CLI.

### Acceptance

- Exercise split writes, adjacent frames, UTF-8 IDs, framing errors, mode exclusivity and queued cancellation under pipe backpressure.
- Verify no stray stdout, no notification replies and clean shutdown after the null result.
- Confirm malformed JSON returns -32700 without terminating parsing; broken framing, unexpected EOF and exit without shutdown return 1.

## L3 - Versioned snapshots and recoverable and strict diagnostics

`snex_LspDocument.cpp` implements full synchronization and two-stage diagnostics using `Diagnostics::createReport()` from `hi_snex/snex_parser/snex_jit_DiagnosticsParser.cpp`. L3 recorded 14 protocol and 41 playground cases, then 15 and 42 with strict validation. IdentityPlayer and `zed-snex/examples/highlighting.snex` returned clean diagnostics over pipes. The temporary position probe was removed; L4 added permanent reverse tests. The maintainer confirmed `#error` and strict function-body diagnostics.

- accepted: Maintainer sign-off on recorded protocol, playground and live diagnostic checks.

- Recheck UTF-8 storage-unit offsets in preprocessing and diagnostics, and the fix for a non-terminating argument loop at call EOF.
- Verify position conversion in both directions and snapshot invalidation across edits, closes and reopens.
- Recheck shared scanner resolution and diagnostic recovery in `hi_snex/unit_test/snex_jit_DiagnosticsParserTest.cpp`.

### Acceptance

- Exercise LF/CRLF, adjacent surrogate pairs, invalid surrogate splits, EOF and escaped Windows URIs in both conversion directions.
- Check multiple documents, stale work, error clearing and close/reopen with reused versions. Save must flush pending analysis without reloading disk content.
- Retain symbols and responsive queries after strict failure. Publish combined report and strict diagnostics and clear them on fix or close.
- End an incomplete function at `e.` for `HiseEvent& e`; retain earlier declarations, close scopes at EOF, distinguish assignment from declaration and honor nearest visible definitions and declaration order.
- Verify a clean diagnostic report does not trigger code execution or imply successful compilation.

## L4 - Completion, insertion and shared documentation

`snex_LspCompletion.cpp` uses shared parsing and filtering with UTF-16 edits. L4 recorded 22 protocol and 45 playground cases plus Timeline's 156 and JIT O3 IdentityPlayer's 4 runtime checks. Documentation coverage was not exhaustive. `test_stripped.py` uses a separate docs-off CLI, not the Zed server. The maintainer confirmed live completion, but not insertion parity.

The failing chain fixture uses `sample_analysis::processor<FFT> analyser;`. Scanning `analyser.get<0>().setF` did not establish inference of that chain.

- accepted: Maintainer sign-off on recorded completion and edit tests and G1. Not a separate live insertion parity or chained inference confirmation.

- Recheck actual resolution and insertion against `hi_snex/unit_test/snex_jit_DiagnosticsParserTest.cpp` and compare `DiagnosticTokenProvider`, `DiagnosticCompletionToken` and `formatCompletionMarkdown()` in `snex_DebugTools.cpp`.
- Check `ModValue::getChangedValue` in `handleModulation`, actual instantiated index members, array methods on non-struct `ComplexType::getFunctionClass()` receivers and symbolic `NumChannels`.
- Preserve documented resolver limits when assessing completion gaps. Distinguish scanner recognition from type inference.

### Acceptance

- Cover locals, shadowing, overloads, structs, `auto`, namespaces, built-ins, Math, macros and incomplete statements followed by valid declarations.
- `Other::va` offers static members only. Keep private/protected members in the tree but out of public suggestions. Include public bases, not implicit outer struct members. Do not insert `index::` twice.
- For `auto fd = data.toFrameData();` from `ProcessData<2>`, offer `fd.next()`. Follow earlier inferred locals, fields and subscripts in source order without execution. Ambiguous calls and cycles stay unknown; argument count alone is not inference. A named local is not a temporary receiver. Keep unrelated symbols available.
- Ensure document-word fallback cannot displace typed `.` or `::` results. A `wrap::fft_analyser<Meter>` receiver offers `setFFTSize`.
- Check UTF-16 replacement ranges, receiver preservation, overloads, comment suppression, negotiated snippets and plain insertion, Markdown and examples. Invalid metadata must not hide signatures.
- Retain `test_builtin_documentation_coverage` checks for 121 Math overloads, six range functions and representative receivers, feeding fenced examples to strict validation without execution.

## L5 - Hover, definitions, document symbols and graph queries

`snex_LspNavigation.cpp` implements navigation and document symbols. Windows Debug/x64 reported 35 protocol/export passes at L5. Direct stdio queries to the deployed server using `zed-snex/examples/highlighting.snex` found Meter and Analysis, resolved scratch and ps and returned setSize and blockSize help. These are expectations for live review, not observations of Zed's rendering.

- accepted: Maintainer sign-off on recorded protocol/export and deployed stdio evidence plus G1. No fresh working-tree or per-popup verification claimed.

- Recheck unsaved text, edits, positions, close, receivers, symbols and macros against `tools/snex_compiler/test_lsp.py:571-659`.
- Check `getInnerTree()` and `closeLocation` for scope containment and verify graph-specific query limits in `snex_LspNavigation.cpp:8-15,38-65`.
- Keep protocol/export results distinct from live Zed rendering and acceptance.

### Acceptance

- Verify exact case-sensitive identifiers and ranges, overload declaration targets, null unresolved targets and absent invented built-in locations. Suppress mismatched tokens after macro expansion shifts columns.
- Verify declaration-based nested document symbols omit synthetic nodes, contain child ranges and identifier `selectionRange` within `range`, and fall back to flat `SymbolInformation` without hierarchy support.
- Hover concrete `=>`, `<=>` and `|=>` for units, scaling, known ranges, provenance and fan-out. Check graph references only within the open document.
- Exercise multiple documents, stale work, error clearing and close/reopen with reused versions.

## G1 - Maintainer acceptance of standalone LSP in live Zed

The maintainer confirmed highlighting, `#error`, strict function-body diagnostics and live completion. The earlier embedded-editor check and Windows pipe results do not establish live insertion parity, popup rendering or macOS results.

- accepted: The maintainer signed off standalone LSP in Zed, reporting that it works great. This opens DAP work. No new platform, server or grammar revision, or case-by-case results were reported.

## L6 - Project-aware document context and language services

Transferred from `snex-compiler-usability#M5`. G1 covered standalone use, not project association. The existing diagnostic token provider and graph completion use different paths; both should consume project facts supplied through `snex-scriptnode-metadata#C6`.
