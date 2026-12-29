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

## L2 - Protocol framing and LSP lifecycle

`snex_ProtocolTransport.{h,cpp}` and `snex_LanguageServer.cpp` implement framed transport and ordered server work. Eight Windows Debug/x64 protocol tests covered split writes, UTF-8 IDs, framing errors, mode exclusivity, queued cancellation under pipe backpressure, no stray stdout and clean shutdown.

## L3 - Versioned snapshots and recoverable and strict diagnostics

`snex_LspDocument.cpp` implements full synchronization and two-stage diagnostics using `Diagnostics::createReport()` from `hi_snex/snex_parser/snex_jit_DiagnosticsParser.cpp`. L3 recorded 14 protocol and 41 playground cases, then 15 and 42 with strict validation. IdentityPlayer and `zed-snex/examples/highlighting.snex` returned clean diagnostics over pipes. The temporary position probe was removed; L4 added permanent reverse tests. The maintainer confirmed `#error` and strict function-body diagnostics.

## L4 - Completion, insertion and shared documentation

`snex_LspCompletion.cpp` uses shared parsing and filtering with UTF-16 edits. L4 recorded 22 protocol and 45 playground cases plus Timeline's 156 and JIT O3 IdentityPlayer's 4 runtime checks. Documentation coverage was not exhaustive. `test_stripped.py` uses a separate docs-off CLI, not the Zed server. The maintainer confirmed live completion, but not insertion parity.

The failing chain fixture uses `sample_analysis::processor<FFT> analyser;`. Scanning `analyser.get<0>().setF` did not establish inference of that chain.

## L5 - Hover, definitions, document symbols and graph queries

`snex_LspNavigation.cpp` implements navigation and document symbols. Windows Debug/x64 reported 35 protocol/export passes at L5. Direct stdio queries to the deployed server using `zed-snex/examples/highlighting.snex` found Meter and Analysis, resolved scratch and ps and returned setSize and blockSize help. These are expectations for live review, not observations of Zed's rendering.

## G1 - Maintainer acceptance of standalone LSP in live Zed

The maintainer confirmed highlighting, `#error`, strict function-body diagnostics and live completion. The earlier embedded-editor check and Windows pipe results do not establish live insertion parity, popup rendering or macOS results.

- accepted: The maintainer signed off standalone LSP in Zed, reporting that it works great. This opens DAP work. No new platform, server or grammar revision, or case-by-case results were reported.

## L6 - Project-aware document context and language services

Transferred from `snex-compiler-usability#M5`. G1 covered standalone use, not project association. The existing diagnostic token provider and graph completion use different paths; both should consume project facts supplied through `snex-scriptnode-metadata#C6`.
