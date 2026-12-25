# Standing requirements - snex-external-editor

## Established requirements

### Ownership and execution boundaries
- Ship the language server independently. Milestone 1 comprises L1-L5 and G1; Milestone 2 comprises D1-D3 and G2. Explicit maintainer acceptance at G1 gates every DAP deliverable. LSP:G1 is not an analyzer milestone; DAP D1-D3 are distinct from the graph interpreter's D2-D4 and converter phases.
- `hise-external-editor-extensions` owns `zed-snex` extension changes. Do not change the HISEScript adapter. `snex-api-catalogue` owns native registration coverage. Optional library help and publication do not block G1.
- The embedded editor is a comparison surface, not a second language implementation. Keep the diagnostic snapshot separate from the executing debugger's `scopeTree`.

### Executable and protocol isolation
- Use one `snex_compiler` executable with mutually exclusive modes, separate processes and lifetimes. `--lsp` alone starts one LSP 3.17 JSON-RPC 2.0 server per workspace; `--dap` starts one adapter per debug session. Share stdio byte framing and position conversion, not message models. DAP must not require LSP.
- Preserve existing CLI actions and exit codes. No HTTP, TCP, REST proxy, Node.js, `hise-cli`, daemon or proprietary extensions. LSP requires no simulator, project, debugger, visible editor, JUCE dispatch loop or code execution.
- CLI source paths are relative to `tools/snex_compiler/Source/`. `Main.cpp` dispatches before banners and normal parsing; retain mode exclusivity at `Main.cpp:75-84` and unity includes there. `shutdownMessageLoop()` is not a server loop. `snex_CommandLineRunner.cpp` disables notifications.
- Do not link `hi_backend` or `hi_scripting` into the CLI or import callback merging, processor leases, REST epochs or message-thread work. Keep queries deterministic and synchronous. Only the protocol layer schedules work, tracks versions, handles cancellation and writes responses.
- DAP launches saved source explicitly at interpreter O0, never on open. No JIT debugging, live attach or realtime audio. Never suspend OS threads. Inspection is read-only, with no arbitrary execution, mutation or unbounded buffer copying.

### Headless capability and completion ownership
- Keep `HISE_NO_GUI_TOOLS=1` and independent `HISE_INCLUDE_DIAGNOSTIC_TOOLS=1` in `snex_compiler.jucer`. `hi_tools/hi_tools.h` defaults the capability on independently of `USE_BACKEND`; it gates headless completion, not existing GUI inclusion. Align declaration and unity guards; SNEX providers also require `HISE_INCLUDE_SNEX`.
- Preserve runtime `UriLocation`, errors, trees, breakpoints and loggers in `hi_tools/hi_dev/UriLocation.{h,cpp}` and existing SNEX report guards. Headless support is not plugin stripping. Do not change GUI, plugin or DLL settings or stub runtime types. CLI `buildDiagnosticTree()`, session export, C++ conversion and external objects consume diagnostics separately.
- `buildandtest.py` does not resave projects. Coordinate regeneration with the maintainer rather than editing generated files.
- Share synchronous `mcl::TokenCollection`, matching, ranking and edits in `hi_tools/mcl_editor/code_editor/Autocomplete.{h,cpp}`. Register against the base collection. Only GUI owners construct `mcl::ThreadedTokenCollection` for async rebuilds and listeners. Keep locking, AsyncUpdater, `SimpleDocumentTokenProvider`, popup, managers and Markdown rendering in the GUI.
- Retain `MarkdownLink` and `Token::getLink()` headlessly; isolate `MarkdownParser` dependencies in `MarkdownLink::getHeaderFromFile()` and `MarkdownHeader::getHeaderForFile()`.
- `CompletionContext::parse()` scans one `juce::String` line at a code-point column without constructing a document. Return input, preceding expression, line-relative replacement range and comment status. Callers handle multiline state, absolute offsets and coordinate conversion.
- `SnexLanguageManager::addTokenProviders()` and `snex::debug::addCompletionProviders()` share diagnostic, keyword, template, external type, Math and preprocessor providers with source and tree accessors. `rebuild()` collects reusable tokens including macros; `getTokens()` adds cursor-dependent symbols. Do not cache locals across edits.

### Framing and lifecycle
- `snex_ProtocolTransport.{h,cpp}` uses UTF-8 byte `Content-Length`, binary Windows streams, 8 KiB headers and 16 MiB payloads. Use `Content-Length: <bytes>\r\n\r\n<payload>`, tolerate optional headers, split reads and adjacent frames. Serialize and flush framed stdout only; logs go to stderr.
- Keep strict nlohmann JSON wire parsing separate from framing. Broken framing terminates; malformed JSON returns -32700 and parsing continues.
- `snex_LanguageServer.cpp` queues ordered work on one worker. Input marks cancellations and the active request remains queued until response commit. Preserve string and numeric IDs and do not reply to notifications.
- Support `initialize`, no-op `initialized`, `shutdown` with a null result before `exit`. Unexpected EOF, bad framing or exit without shutdown return 1.

### Snapshots, positions and diagnostics
- `snex_LspDocument.cpp` uses full open/change/save/close sync. Open/change replaces the snapshot object. Exact client URI, version, open generation and analysis configuration identify current unsaved text. Use the exact URI as key and base, preserve base processor ID and include channel count in the cache key.
- Ignore stale changes and results, including reopen with reused versions. Defer publication if input arrived during analysis. Never share mutable documents or compilers across threads. Save flushes pending analysis without disk reload; clear published diagnostics on fix or close.
- `SourcePositions` indexes lines and supplementary characters, mapping zero-based UTF-16 to JUCE code points and half-open ranges. Preserve CRLF, EOF, escaped URIs and non-BMP characters, rejecting split surrogates. Prefer `charIndex` over one-based internal fields.
- `Diagnostics::createReport({ text, baseLocation, numChannels })` registers libraries, preprocesses, recovers at statement boundaries and resolves `auto`. Retain `Report::Ptr` with source, `rootScope`, `typeList`, errors and status, not just the tree. Read `report->errors` even without a root and use `setEnableNotifications(false)`.
- `LspDocument::prepareDiagnostics()` publishes recoverable diagnostics after 200 ms. After 500 ms idle without blocking errors, `Compiler::validateSyntax()` uses a fresh scope and `ClassCompiler::Mode::ValidateFunctions`. Save bypasses both delays. Cache the first strict failure outside the report and combine it with report diagnostics without discarding symbols.
- Publish one `textDocument/publishDiagnostics` list with URI, version, source `snex`, valid token ranges where available and severity 1/2/3/4 for error/warning/info/hint. A clean report does not prove compilation.
- `analyse()` obtains or reuses the latest recoverable report even during debounce, never requests strict validation and must not reparse on each query. No function-body compilation, root construction or fixture JS execution. Realtime checks use exported signatures, not all `session->checkRealtimeSafety()` context from `snex_SnexSessionEditor.cpp`. Stock signatures and two default channels can leave fixture names such as Timeline's `Probe` unresolved.

### Shared scanner and completion semantics
- In `hi_snex/snex_parser/snex_jit_DiagnosticsParser.cpp`, use registration scaffolding and owned `typeInfo` metadata, not a live session, repaired source prefix or popup-time compilation. Keep the registration context alive through the query. Finish pending debounce before opening a popup; do not replace its tree while open. Reset on document changes, not just successful F5.
- Preserve lexical visibility, declaration order, public accessibility, static-member filtering and source-order inference without executing expressions. Ambiguous calls and cycles remain unknown. Document-word fallback must not override typed receiver results.
- `snex_LspCompletion.cpp` uses `mcl::CompletionContext::parse()`, `TokenCollection::filter()` and UTF-16 edits. Cache fixed providers per server and tokens per snapshot. Support explicit requests, `.` and `:` for `::`; suppress comments, preserve overloads and negotiate snippets and Markdown.
- `Token::getLspDiagnosticObject()` serializes a completion item, not an error. Use `lspRange()` rather than GUI `ExpressionParser::addLspLocation()` with CodeDocument coordinates. Replace only the intended token, normalize unsupported kinds and deduplicate by signature, not label. Use eager help and plain insertion without snippet support. `getDocumentation(true)` includes examples, unlike the compact default. Invalid metadata must not hide signatures.
- `resolveDiagnosticSymbols()` handles unqualified names, simple receivers and `::`, not arbitrary template or call inference. Catalogue Globals is not a receiver.

### Navigation limits
- `snex_LspNavigation.cpp` uses exact case-sensitive tokens and `getTokenLocation()`, not prefix matches. Hover shows signatures and available help. Definitions can return multiple overload declarations in the open snapshot, never invented built-in locations. Return null for unresolved targets.
- `hi_snex/snex_public/snex_UriLocationBuilder.cpp` projects by line/column, not a macro expansion map. Suppress mismatched tokens when expansion shifts columns.
- Build nested symbols from declarations, omit synthetic nodes, contain child ranges and identifier `selectionRange` within `range`, and fall back to flat `SymbolInformation` without hierarchy support.
- References are limited to graph symbols in the open document. Function-call annotations are not a general occurrence index. Conversion completion uses catalogue signatures, not speculative template instantiation or numerical interval propagation.

### Regression workflow
- From the repository root, use the existing Debug workflow for CLI changes (`python3` on macOS):

```text
python tools/snex_compiler/buildandtest.py --build-only
python tools/snex_compiler/test_lsp.py -v
python tools/snex_compiler/buildandtest.py --test:Timeline
python tools/snex_compiler/buildandtest.py --test:IdentityPlayer --backend:jit --optimizations:O3
```

- The harness neither builds nor searches PATH. Test the exact Debug output over pipes without HISE or an editor, with timeouts and stderr draining. For shared parser/editor changes also run `snex_diagnostics` following `tools/snex_playground/README.md`. Leave HISE, project DLLs, Release builds and live checks to the maintainer.
- If shared conversions affect HISEScript, request maintainer verification of HISE REST LSP/DAP tests.
