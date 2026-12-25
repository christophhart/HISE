# snex-external-editor - standalone language server and debugger

North Star: Bring HISE's SNEX language tools and debugging experience to external editors through LSP and DAP.

Using an external code editor like Zed or VS-Code should provide feature parity with the internal HISE editor.
Use the LSP and DAP protocols for standardised communication.

Ship the language server independently. L1-L5 are implemented; the next work is a live Zed review, not a
new protocol implementation. **Stop at G1 for explicit maintainer acceptance before starting any DAP work.**
LSP:G1 is not an analyzer milestone. DAP D1-D3 are not the graph interpreter's D2-D4 or converter phases.

## Milestone 1 - what still needs to happen in Zed

The maintainer confirmed highlighting, `#error`, strict function-body diagnostics and live completion.
Windows Debug/x64 reports 35 protocol/export passes at L5. Direct stdio queries to the deployed server using
`zed-snex/examples/highlighting.snex` found Meter and Analysis, resolved scratch and ps and returned setSize
and blockSize help. These are useful expectations for the live review, not observations of Zed's rendering.
The earlier embedded editor completion check after extraction does not establish insertion parity or macOS results.

1. Confirm the extension's private server revision, restart it and open a standalone `.snex` file. Introduce
   a live error, repair it without saving and verify stale diagnostics disappear. Check completion still works
   after a strict failure. Recheck shared parser fixes in the embedded editor with the maintainer.
2. Compare ranking, actual insertion, snippets and argument/template tab stops with the embedded editor.
   Try a partial identifier, `Math.`, `::`, overloads and a native receiver. Keep the receiver intact. Review
   Markdown, examples, warning order and popup formatting in both clients, not just response labels.
3. Inspect hover, go-to-definition and nested document symbols on unsaved text, including the example above.
   Check exact identifiers and ranges, overload targets and missing locations for built-ins. Repeat after edits.
4. Check ordinary syntax highlighting with the executable missing. Restore the private copy and verify recovery.
5. **G1:** record client, platform, binary, grammar revision, cases, gaps and the maintainer's explicit decision
   on standalone LSP. Graph debugger checks, catalogue publication and protocol passes cannot supply acceptance.

### External handover, not local extension work

In the separate `hise-external-editor-extensions` checkout, `zed-snex` associates `.snex` and launches the
private `bin/` copy under the extension work directory, not PATH or linker output. The CLI Debug workflow
refreshes that copy when installed. Restart the language server after deployment. For grammar updates the
external maintainer must publish regenerated `tree-sitter-snex/src`, pin that revision in
`zed-snex/extension.toml` and reinstall `zed-snex/` via `zed: install dev extension`. Parser/capture checks
are not live highlighting evidence. Publication, pin and reinstall remain unverified. Consult `zed.md` and
`%LOCALAPPDATA%/Zed/logs/Zed.log` for silent failures. Do not change the HISEScript adapter.

The Rust launcher resolves `bin/` under `PWD` and passes `--lsp` alone. Check `extensions/work/snex/bin/`
under `%LOCALAPPDATA%/Zed` or `~/Library/Application Support/Zed`. The dev extension links to the source
checkout. A past `block_comment` config failure required both `prefix` and `tab_size`. Keep generated WASM,
target directories and local paths out of commits. `cargo fmt --check` and offline `cargo check` for
`wasm32-wasip2` passed for the launcher, not as verification of the later grammar handover.

## Protocol boundaries and implementation evidence

Use one `snex_compiler` executable with mutually exclusive modes, separate processes and lifetimes. `--lsp`
alone starts one LSP 3.17 JSON-RPC 2.0 server per workspace. Future `--dap` starts one adapter per debug
session. Share stdio byte framing and position conversion, not message models. Preserve existing CLI actions
and exit codes. No HTTP, TCP, REST proxy, Node.js, `hise-cli`, daemon or proprietary extensions. LSP requires
no simulator, project, debugger, visible editor, JUCE dispatch loop or code execution. DAP must not require LSP.

Paths below use `tools/snex_compiler/Source/` for CLI files. `Main.cpp` dispatches before banners and normal
parsing. `shutdownMessageLoop()` is not a server loop. `snex_CommandLineRunner.cpp` disables notifications.
HISEScript `lsp_specs/LSP_PROXY.md`, `lsp_specs/LSP_REST.md` and `hi_backend/backend/ai_tools/LspRest.cpp`
are comparisons only. Do not import callback merging, processor leases, REST epochs or message-thread work.
Keep queries deterministic and synchronous. Only the protocol layer schedules work, tracks versions, handles
cancellation and writes responses. `Main.cpp:75-84` checks mode exclusivity; keep the unity includes there.

For parity issues compare `hise-cli/src/lsp/server.ts` and `server.test.ts` with `LspRestState::readQuery`,
`resolveLocation`, `locationObject`, `mapCompletionEdit` and `analyze` in `LspRest.cpp`. See sibling
`tests/ServerUnitTests.cpp` for lifecycle and Unicode cases. `MergedCallbackDocument::toCharacterIndex()`
and `toLspPosition()` in `hi_scripting/scripting/ScriptProcessor.cpp` also serve `DapRest.cpp`. Do not link
`hi_backend` or `hi_scripting` into the CLI. If shared conversions affect HISEScript, request maintainer
verification of HISE REST LSP/DAP tests.

### L1 - shared headless queries

Keep `HISE_NO_GUI_TOOLS=1` and independent `HISE_INCLUDE_DIAGNOSTIC_TOOLS=1` in `snex_compiler.jucer`.
Verify effective `JuceLibraryCode/AppConfig.h`; early evidence used the module default before regeneration.
Align declaration and unity guards; SNEX providers also require `HISE_INCLUDE_SNEX`. Preserve runtime
`UriLocation`, errors, trees, breakpoints and loggers in `hi_tools/hi_dev/UriLocation.{h,cpp}` and existing
SNEX report guards. Headless support is not plugin stripping. Defer that consumer audit and HiseScript changes.
`hi_tools/hi_tools.h` defaults the capability on independently of `USE_BACKEND`. It gates headless completion,
not existing GUI inclusion. Do not change GUI, plugin or DLL settings or stub out runtime types. CLI
`buildDiagnosticTree()`, session export, C++ conversion and external objects consume diagnostics separately.
`buildandtest.py` does not resave projects. Coordinate regeneration with the maintainer, not generated edits.

`hi_tools/mcl_editor/code_editor/Autocomplete.{h,cpp}` shares synchronous `mcl::TokenCollection`, matching,
ranking and edits. Only GUI owners construct `mcl::ThreadedTokenCollection` for async rebuilds and listeners.
Keep popup, managers and Markdown rendering GUI-only. `hi_snex/snex_components/snex_DebugTools.cpp` supplies
six providers through `snex::debug::addCompletionProviders()`. The removed one-shot probe found local `value`,
`Math.sin` and replacement ranges without a window or dispatch loop. Timeline and JIT O3 IdentityPlayer passed.

- Register against the base collection. Keep locking, AsyncUpdater and `SimpleDocumentTokenProvider` in the
  GUI. Retain `MarkdownLink` and `Token::getLink()` headlessly; isolate `MarkdownParser` dependencies in
  `MarkdownLink::getHeaderFromFile()` and `MarkdownHeader::getHeaderForFile()`.
- Compare `TextDocument.cpp` (`createAutocompleteData()`) with `CompletionContext::parse()`. Scan one
  `juce::String` line at a code-point column without constructing a document. Return input, preceding expression,
  line-relative replacement range and comment status. Callers handle multiline state, absolute offsets and
  coordinate conversion. Check template arguments, calls and indexing independently of type resolution.
- `SnexLanguageManager::addTokenProviders()` shares diagnostic, keyword, template, external type, Math and
  preprocessor providers. Supply source and tree accessors to the shared path. `rebuild()` collects reusable
  tokens including macros; `getTokens()` adds cursor-dependent symbols. Do not cache locals across edits.

### L2 - framing and lifecycle

`snex_ProtocolTransport.{h,cpp}` uses UTF-8 byte `Content-Length`, binary Windows streams, bounded headers
(8 KiB) and payloads (16 MiB). Serialize and flush framed stdout only; logs go to stderr. Handle split reads
and adjacent frames. Broken framing terminates; malformed JSON returns -32700 and parsing continues.
`snex_LanguageServer.cpp` queues ordered work on one worker; cancellation remains possible until response
commit. Preserve string and numeric IDs, no notification replies, `initialize`, `initialized`, `shutdown`
(wait for null result) then `exit`. Unexpected EOF, bad framing or exit without shutdown return 1.
Use `Content-Length: <bytes>\r\n\r\n<payload>` and tolerate optional headers. Keep strict nlohmann JSON wire
parsing separate from framing. Input marks cancellations while the active request remains queued until commit.
`initialized` is a no-op. Check advertised capabilities against dispatch in `snex_LanguageServer.cpp:89-117`.

### L3 - snapshots and two kinds of diagnostics

`snex_LspDocument.cpp` uses full open/change/save/close sync. Exact client URI, version, open generation and
analysis configuration identify current unsaved text. Ignore stale changes and results, including reopen with
reused versions. Save flushes pending analysis without disk reload. Clear published diagnostics on fix or close.
`SourcePositions` maps zero-based UTF-16 to JUCE code points and half-open ranges. Preserve CRLF, EOF, escaped
URIs and non-BMP characters, rejecting split surrogates. Prefer `charIndex` over one-based internal fields.

`hi_snex/snex_parser/snex_jit_DiagnosticsParser.cpp` supplies `Diagnostics::createReport()`. Retain the report,
not just the tree. After 200 ms publish recoverable diagnostics; after 500 ms idle without blocking errors,
`Compiler::validateSyntax()` uses a fresh scope and `ClassCompiler::Mode::ValidateFunctions`. Combine the first
strict failure with report diagnostics without discarding symbols. Queries use the latest recoverable snapshot
without waiting for strict checks. No compilation of function bodies, root construction or fixture JS execution.
Stock signatures and two default channels can leave fixture names like Timeline's `Probe` unresolved.

- Open/change replaces the snapshot object. Use the exact URI as key and base, preserve the base processor ID
  and include channel count in the cache key. `SourcePositions` indexes lines and supplementary characters.
  Defer publication if input arrived during analysis. Never share mutable documents or compilers across threads.
- `Diagnostics::createReport({ text, baseLocation, numChannels })` registers libraries, preprocesses, recovers
  at statement boundaries and resolves `auto`. Keep `Report::Ptr` with source, `rootScope`, `typeList`, errors
  and status. Read `report->errors` even without a root; use `setEnableNotifications(false)`. Realtime checks
  use exported signatures, not all `session->checkRealtimeSafety()` context from `snex_SnexSessionEditor.cpp`.
- `LspDocument::prepareDiagnostics()` owns the two delays; save bypasses both. Cache the first strict failure
  outside the report. Publish one combined `textDocument/publishDiagnostics` list with URI, version, source
  `snex`, valid token ranges where available and severity 1/2/3/4 for error/warning/info/hint. A clean report
  does not prove compilation. `analyse()` obtains or reuses the current report even during debounce, never
  requests strict validation and must not reparse on each query.

### Shared scanner regression contract

The embedded editor is a comparison surface, not a second language implementation. Keep the diagnostic
snapshot separate from the executing debugger's `scopeTree`. In `hi_snex/snex_parser/snex_jit_DiagnosticsParser.cpp`
use registration scaffolding and owned `typeInfo` metadata, not a live session, repaired source prefix or
popup-time compilation. Finish pending debounce before opening a popup; do not replace its tree while open.
Keep the registration context alive through the query. Reset on document changes, not just successful F5.

Use `hi_snex/unit_test/snex_jit_DiagnosticsParserTest.cpp` to compare actual resolution and insertion:

- End an incomplete function at `e.` for `HiseEvent& e`. Retain earlier declarations, close scopes at EOF,
  distinguish assignment from declaration, and honor nearest visible definitions and declaration order.
- `Other::va` offers static members only. Keep private/protected members in the tree but out of public
  suggestions. Include public bases, not implicit outer struct members. `index::` must not be inserted twice.
- `auto fd = data.toFrameData();` from `ProcessData<2>` should offer `fd.next()`. Follow earlier inferred
  locals, fields and subscripts in source order without executing expressions. Argument count is not type
  inference: ambiguous calls and cycles stay unknown. A named local is not a temporary receiver. Keep
  unrelated symbols available. Test that document-word fallback cannot displace typed `.` or `::` results.

### L4-L5 - completion and navigation limits

`snex_LspCompletion.cpp` uses `mcl::CompletionContext::parse()`, `TokenCollection::filter()` and UTF-16 edits.
Cache fixed providers per server and tokens per snapshot. Support explicit requests, `.` and `:` for `::`;
suppress comments, preserve overloads and negotiate snippets and Markdown. A `wrap::fft_analyser<Meter>`
receiver offers `setFFTSize`; scanning `analyser.get<0>().setF` does not mean the resolver infers that chain.
The failing chain fixture uses `sample_analysis::processor<FFT> analyser;`. `resolveDiagnosticSymbols()`
handles unqualified names, simple receivers and `::`, not arbitrary template or call inference.

`Token::getLspDiagnosticObject()` serializes a completion item, not an error. Use `lspRange()` rather than
GUI `ExpressionParser::addLspLocation()` (CodeDocument coordinates). Replace only the intended token, normalize
unsupported kinds and deduplicate by signature, not label. Use eager help and plain insertion without snippet
support. Compare `DiagnosticTokenProvider`, `DiagnosticCompletionToken` and `formatCompletionMarkdown()` in
`snex_DebugTools.cpp`. `getDocumentation(true)` includes examples, unlike the compact default. Invalid metadata
must not hide signatures. Check `ModValue::getChangedValue` in `handleModulation`, actual instantiated index
members, array methods on non-struct `ComplexType::getFunctionClass()` receivers and symbolic `NumChannels`.
Catalogue Globals is not a receiver. `snex-api-catalogue` owns native registration coverage. Optional library
help and publishing do not block G1.

`snex_LspNavigation.cpp` uses exact case-sensitive tokens and `getTokenLocation()`, not prefix matches.
Hover shows signatures and available help. Definitions can return multiple overload declarations in the open
snapshot, never invented built-in locations. Return null for unresolved targets. `hi_snex/snex_public/` file
`snex_UriLocationBuilder.cpp` projects by line/column, not a macro expansion map. Suppress mismatched tokens
when expansion shifts columns. Check `getInnerTree()` and `closeLocation` for scope containment. Build nested
symbols from declarations, omit synthetic nodes, contain child ranges and identifier `selectionRange` within
`range` and fall back to flat `SymbolInformation` without hierarchy support.

`snex_LspNavigation.cpp:8-15,38-65` limits references to graph symbols in the open document. Function-call
annotations are not a general occurrence index. For graph checks hover concrete `=>`, `<=>` and `|=>` for
units, scaling, known ranges, provenance and fan-out. Conversion completion uses catalogue signatures, not
speculative template instantiation or numerical interval propagation. General references, workspace search,
signature help, lazy resolve, semantic tokens and inlay hints are follow-ups, not G1 requirements.

### Regression checklist and recorded evidence

From the repository root (`python3` on macOS), use the existing Debug workflow for CLI changes:

```text
python tools/snex_compiler/buildandtest.py --build-only
python tools/snex_compiler/test_lsp.py -v
python tools/snex_compiler/buildandtest.py --test:Timeline
python tools/snex_compiler/buildandtest.py --test:IdentityPlayer --backend:jit --optimizations:O3
```

The harness neither builds nor searches PATH. Test the exact Debug output over pipes without HISE or an editor,
with timeouts and stderr draining. For shared parser/editor changes also run `snex_diagnostics` following
`tools/snex_playground/README.md`. Leave HISE, project DLLs, Release builds and live checks to the maintainer.

- L1-L2 Windows Debug/x64: 39 playground diagnostics cases after the split covered the synchronous base and
  GUI collection with background work disabled. Timeline passed 156 checks and JIT O3 IdentityPlayer 4.
  Eight protocol tests included split writes, UTF-8 IDs, framing errors, mode exclusivity, queued cancellation
  under pipe backpressure, no stray stdout and clean shutdown.
- L3: 14 protocol and 41 playground cases, then 15 and 42 with strict validation. Recheck the two shared fixes:
  UTF-8 storage-unit offsets in preprocessing/diagnostics and a non-terminating argument loop at call EOF.
  Exercise LF/CRLF, adjacent surrogate pairs, invalid splits, EOF and escaped Windows URIs both ways. The
  temporary position probe was removed; L4 added permanent reverse tests. Keep symbols after strict failure.
  IdentityPlayer and the Zed highlighting example returned clean diagnostics over pipes.
- L4: 22 protocol and 45 playground cases plus the same 156/4 runtime checks. Cover locals, shadowing,
  overloads, structs, `auto`, namespaces, built-ins, Math, macros and incomplete statements followed by valid
  declarations. `test_builtin_documentation_coverage` checks 121 Math overloads, six range functions and
  representative receivers, feeding fenced examples to strict validation without execution. This is not
  exhaustive. `test_stripped.py` uses a separate docs-off CLI, not the Zed server.
- L5: the 35 passes above include protocol/export coverage. See `tools/snex_compiler/test_lsp.py:571-659`
  for unsaved text, edits, positions, close, receivers, symbols and macros. Also check multiple documents,
  stale work, error clearing and close/reopen with reused versions. Keep pipe results separate from G1.

## Milestone 2 - standalone interpreter debugger, only after G1

**D1 - adapter and launch.** Audit `hi_snex/snex_interpreter/snex_Engine.{h,cpp}`, `snex_public/snex_Session.cpp`
and `snex_components/snex_SnexSessionEditor.cpp` under `hi_snex/` alongside `UriLocation.{h,cpp}`. Verify
breakpoint resolution, queued updates, stacks, `StepInto`, `StepOver`, `StepOut` and `Resume` before adding
instrumentation. Do not assume LSP defaults for DAP lines, columns or paths.
Reuse `CommandLineSession`, `CommandLineCodeBuilder` and `AudioCallbackSimulator` in `snex_CommandLineHelpers.cpp`.
Use DAP `seq`, `type`, `command`, `request_seq`, responses and events. Respect client path and position bases.
Support `initialize`, `launch`, `initialized`, `setBreakpoints`, `configurationDone`, `threads`, `disconnect`
and termination. Verify executable statements, wait for configuration and report compile errors without hanging.
Launch saved `.snex` explicitly at interpreter O0 with program, optional entry, rate, block size, channels,
signal and bounded duration. Never run on open. No JIT debugging, live attach or realtime audio.

**D2 - control and inspection.** Separate input and execution threads. Never suspend OS threads. Use
statement checkpoints for
`continue`, `pause`, `next`, `stepIn`, `stepOut`, `stopped` and `continued`; native calls can delay pause.
Provide `stackTrace`, `scopes`, `variables` and limited read-only `evaluate`. Show typed arguments, locals and
members, page block/span/dyn/heap and summarize ProcessData and FFTInfo. Invalidate frame and variable handles
on resume. No arbitrary execution, mutation or unbounded buffer copying. Route simulator output via `output`
events or stderr. Disconnect or EOF must wake paused workers, cancel, join and release sessions without late
callbacks. Over pipes launch deterministic sample-by-sample DSP, hit a breakpoint, inspect the stack and expand
variables, step through nested calls, continue and exit. Exercise invalid breakpoints, stale handles and
paused disconnect separately.

**D3 and G2.** Hand external registration, Rust launcher and schema to `zed-snex` using `zed-hisescript/src/lib.rs`
and `debug_adapter_schemas/hise-cli.json` as references only. Launch `snex_compiler --dap` directly. Supply a
`.zed/debug.json` example and limitations. G2 requires maintainer verification of launch, stepping, inspection,
clean disconnect and usable LSP while stopped. Defer conditional breakpoints, watch mutation and attach.

## Future document relationships

- `maintains` [tools/snex_compiler/README.md](../../../../tools/snex_compiler/README.md): LSP and future DAP setup.
- `references` [guidelines/snex/runtime.md](../../../../guidelines/snex/runtime.md) for session boundaries.
- `references` [guidelines/snex/graph-pipeline.md](../../../../guidelines/snex/graph-pipeline.md) for shared analysis.
- `references` [guidelines/snex/graph-dsl.md](../../../../guidelines/snex/graph-dsl.md) for graph queries.
- `references` [guidelines/style/snex-api-documentation.md](../../../../guidelines/style/snex-api-documentation.md)
  for shared popup content.

Sources: [LSP handoff](../../migration_payload/editor-protocols-handoff.md), [inventory](../INVENTORY.md),
[Q6](../CLAIM_RESEARCH.md), [landscape](../ARCHITECTURE.md), [roadmap](snex.md).
