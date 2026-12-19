# SNEX editor support: LSP first, DAP second

## Goal and scope

Add two independent modes to the existing `snex_compiler` executable:

```text
snex_compiler --lsp    Standard Language Server Protocol 3.17 over stdio
snex_compiler --dap    Standard Debug Adapter Protocol over stdio
```

**Milestone 1 is a shippable standalone language server.** Finish it, verify it in Zed and stop for review
before starting the debugger. LSP must work without DAP, a simulator, HISE, a workspace project, `hise-cli`,
Node.js, a REST server or a custom editor protocol. The same binary should work with any standard LSP client.
Milestone 2 adds an interpreter debugger for offline SNEX programs. It must not depend on a running LSP process.

Status: `--lsp` supports full document sync, push diagnostics, completion, hover, definition and document
symbols. The maintainer verified diagnostics and completion in Zed. L5 is implemented; the remaining
Milestone 1 gate is maintainer verification in Zed. Do not start DAP before acceptance.

## Decisions already made

- Use one executable, two mutually exclusive entry points, separate processes and lifetimes. One LSP process
  per workspace, one DAP process per debug session. Preserve all existing CLI commands and exit codes.
- Keep `HISE_NO_GUI_TOOLS="1"` in `snex_compiler.jucer`. Add `HISE_INCLUDE_DIAGNOSTIC_TOOLS` as an
  independent `hi_tools` capability, default enabled for compatibility and explicitly enabled in the CLI.
  Do not change existing GUI, plugin or project DLL settings. Do not infer this capability from `USE_BACKEND`.
- Extract the shared completion logic from the editor, not a second implementation for the CLI. Keep the MCL
  editor, language managers, popup, async rebuilds and Markdown rendering behind `!HISE_NO_GUI_TOOLS`.
  The CLI must not require a visible editor or a running JUCE message loop.
- Keep analysis and query functions synchronous and deterministic. The protocol layer owns scheduling, document
  versions, cancellation and output. Execution must never be required for language intelligence.
- Use standard LSP and DAP messages. Share byte framing and source position conversion, not the message model:
  LSP uses JSON-RPC 2.0; DAP uses `seq`, `type`, `command`, `request_seq`, responses and events.
- No HTTP, TCP listener, HISE REST endpoints, extra daemon or proprietary protocol extensions for v1.

## Diagnostic tools boundary

- Leave `UriLocation`, `UriError`, `UriLocationTree`, `UriBreakpoint` and `UriErrorLogger` under their existing
  guards. Runtime code uses these types. Do not guard the whole `UriLocation` unit or add dummy replacements.
- Keep `Diagnostics::createReport()`, symbol resolution and the existing SNEX diagnostics parser under their
  current SNEX guards. The CLI already uses `buildDiagnosticTree()` in `snex_CommandLineRunner.cpp`. Session
  export, C++ conversion and external objects also consume diagnostics independently of the editor.
- Guard the extracted completion model, expression helper and SNEX providers with `HISE_INCLUDE_DIAGNOSTIC_TOOLS`.
  SNEX providers also require `HISE_INCLUDE_SNEX`. Keep declarations and unity implementation includes aligned.
  The existing GUI editor still includes its completion code unconditionally. The new flag controls headless
  inclusion; disabling it in GUI builds is not yet a plugin stripping mechanism.
- Separate follow-up, not a G1 prerequisite: audit and guard development-only consumers such as the HISEScript
  shadow parser and API diagnostics before disabling the flag in exported plugins. Do not change HISEScript
  or claim plugin stripping as part of this extraction.

## Source map for the next session

Paths are relative to the HISE modules repository unless stated otherwise. Read the actual code before changing it.

### CLI and build

- `tools/snex_compiler/README.md`, `snex_compiler.jucer`, `buildandtest.py`: allowed Debug build/test workflow.
  The script builds existing generated projects; it does not resave the `.jucer`. Coordinate regeneration with
  the maintainer if needed. Verify the effective flag in `JuceLibraryCode/AppConfig.h`, not just the project XML.
- `tools/snex_compiler/Source/Main.cpp`: unity includes, argument processing and `shutdownMessageLoop()`.
  The current CLI briefly pumps an existing message manager at exit. This is not a server event loop.
  Dispatch protocol modes before normal CLI parsing, banners or stdout logging. Follow existing unity includes.
- `Source/snex_CommandLineRunner.{h,cpp}`: existing actions, logging and `setEnableNotifications(false)`.
- `Source/snex_CommandLineHelpers.{h,cpp}`: `CommandLineSession`, `CommandLineCodeBuilder`, callable setup
  and `AudioCallbackSimulator`. Reuse these for DAP, not for executing code during LSP queries.

### Existing HISEScript reference implementation

- `D:/Development/Projekte/hise-cli/src/lsp/server.ts` and `server.test.ts`: real LSP client-facing behavior.
  Also see `lsp_specs/LSP_PROXY.md` and `lsp_specs/LSP_REST.md` in that repository.
- `hi_backend/backend/ai_tools/RestApiDefinitions.cpp` registers `/api/lsp/document/{open,change,save,close}`
  and `/api/lsp/{completion,hover,definition,references}`. `BackendProcessor.cpp` dispatches to `handleLsp()`.
- `hi_backend/backend/ai_tools/LspRest.cpp`: read `LspRestState::{readQuery,resolveLocation,locationObject,
  mapCompletionEdit,analyze}` and `RestHelpers::handleLsp()`. It already builds LSP-shaped objects in C++.
  `hi_backend/backend/ai_tools/tests/ServerUnitTests.cpp` has Unicode, version and document lifecycle examples.
- `hi_scripting/scripting/ScriptProcessor.cpp`: `MergedCallbackDocument::toCharacterIndex()` and
  `toLspPosition()` are generic UTF-16 conversions embedded in the HISEScript layer. `DapRest.cpp` also uses
  them. Reuse or extract the generic logic into `hi_tools` without linking `hi_backend` or `hi_scripting` into
  the compiler. Keep HISEScript-specific callback merging and file ownership in their existing layers.

The proxy uses full document updates, a 200 ms debounce, stale-result suppression, client capability negotiation
and diagnostic deduplication. HISE serializes REST requests, schedules work on the message thread, shadow-parses
all affected processors and maps callback-local positions into merged files. **Do not port** processor leases,
session IDs, REST epochs, project matching, callback merging, or the message-thread hop. SNEX owns its snapshots.
Do not repeat HISE's full analysis on every query when a current report is available.

### SNEX and shared editor APIs

- `hi_tools/hi_dev/UriLocation.{h,cpp}`: `UriLocation`, `UriError`, `UriLocationTree`, `UriErrorLogger` and
  breakpoint types. `getInnerTree()` finds the containing scope, `getTokenLocation()` returns the identifier
  location when available, and `closeLocation` describes the scope end. Source ranges are half-open.
- `hi_snex/snex_parser/snex_jit_DiagnosticsParser.{h,cpp}`: `snex::jit::Diagnostics::createReport()` parses
  editor snapshots with statement-boundary recovery. It registers included libraries, preprocesses, parses
  definitions and resolves `auto` types. `Report` retains source, `rootScope`, `typeList`, `errors` and status.
  `resolveDiagnosticSymbols()` handles unqualified names, simple receivers and `::` qualification. Do not assume
  arbitrary chained expressions, template instantiations or references are already supported.
- `hi_snex/snex_public/snex_UriLocationBuilder.cpp`: maps preprocessed positions back by line/column. This is
  not a full macro expansion source map. Test length-changing macros before promising exact navigation.
- `hi_snex/snex_components/snex_SnexSessionEditor.cpp`: live diagnostics callback, `session->checkRealtimeSafety()`
  and additional checks. Review which checks apply to standalone sources; do not blindly copy fixture-specific rules.
- `hi_snex/snex_components/snex_DebugTools.cpp`: `SnexLanguageManager::addTokenProviders()`,
  `DiagnosticTokenProvider` and `DiagnosticCompletionToken`. Include keyword, template, external type, Math and
  preprocessor providers as well as local symbols. The diagnostic provider only needs the manager's diagnostic
  tree. `SnexApi` documentation data is already available without the GUI.
- `hi_tools/mcl_editor/code_editor/Autocomplete.{h,cpp}` and `TextDocument.cpp`: `ExpressionParser`,
  `createAutocompleteData()`, `Token::getLspDiagnosticObject()` (despite its name, a completion item), and
  `ExpressionParser::addLspLocation()` (a replacement edit in CodeDocument coordinates).

### Zed and external repositories

```text
D:/Development/Projekte/hise-external-editor-extensions/
    zed-snex/          SNEX launcher, .snex association and built-in cpp grammar
    zed-hisescript/    Reference Rust adapter, Cargo.toml, extension.toml, src/lib.rs, debug_adapter_schemas/
    zed.md             Local dev install instructions for the existing HISEScript extension
```

SNEX highlighting is already confirmed working by the maintainer. Keep it independent of the executable.
Use the extension's private server copy, not PATH or the linker output. Do not modify HISEScript's
adapter. The Zed dev installation links to the source directory. Use `zed: install dev extension` on `zed-snex/`
and inspect `%LOCALAPPDATA%/Zed/logs/Zed.log` after a silent failure. Previous issue: `block_comment` needs
`prefix` and `tab_size` in the current config. Do not commit generated WASM, target directories or local paths.

## Milestone 1 - Standalone SNEX LSP

### L1. Build and reuse checks

- [x] Declare `HISE_INCLUDE_DIAGNOSTIC_TOOLS` in `hi_tools/hi_tools.h` and set it to `1` in the CLI `.jucer`.
  Verify both it and `HISE_NO_GUI_TOOLS` are `1` in the effective configuration. Build Debug and smoke-test
  existing commands before protocol work.
- [x] Keep `mcl::TokenCollection` and its nested `Token`, `Provider`, `TokenPtr` and `List` in headless builds.
  Share synchronous collection, matching, ranking, insertion, argument selections and completion serialization.
  Keep thread/AsyncUpdater machinery, listeners and `SimpleDocumentTokenProvider` in the GUI layer.
- [x] Retain `MarkdownLink` and `Token::getLink()` in both builds. Check `MarkdownLink::getHeaderFromFile()`
  and `MarkdownHeader::getHeaderForFile()` for `MarkdownParser` dependencies. Isolate parser-dependent code
  without pulling Markdown rendering into the CLI or changing editor behavior.
- [x] Extract subword/cppToken scanning from `TextDocument::createAutocompleteData()` into a shared helper
  taking one `const juce::String&` line and a code-point column. Return input, preceding expression, line-relative
  replacement range and comment status. Callers handle multiline lexical state, line numbers, absolute offsets
  and coordinate conversion. No document construction in the scanner. Check partial identifiers, `::`, template
  arguments, calls and indexing separately from the resolver's ability to understand those expressions.
- [x] Share all six providers via `snex::debug::addCompletionProviders()` in `snex_DebugTools.{h,cpp}`.
  Keep them in their existing unit with the language manager guarded out. Supply tree and source accessors.
  `rebuild()` populates the reusable list including macros; `getTokens()` adds cursor-dependent symbols.
  Use `mcl::CompletionContext::parse()` and `TokenCollection::filter()` for the same matching as the editor.
  L4 caches the snapshot list across queries and the fixed built-in providers across edits.
- [x] Prove a synchronous one-shot query works without a window or dispatch loop: create a report, extract the
  expression and request completion from the shared providers. Verify local and built-in results, replacement
  ranges and clean shutdown. Run the relevant playground regressions before adding protocol transport.
- [x] `mcl::TokenCollection` is synchronous in all builds. Only editor owners construct the GUI-only
  `mcl::ThreadedTokenCollection` subclass for background rebuilds, locking and listener notifications.
  Provider registration accepts the base class. The CLI probe exited without pumping the message loop.

Verified on Windows Debug/x64:

- `AppConfig.h` defines `HISE_NO_GUI_TOOLS=1`. The new flag is `1` via the module default until the maintainer
  resaves the updated `.jucer`. No generated files were edited to force either setting.
- A temporary Debug CLI probe guarded by both flags created a report and checked local `value`, `Math.sin`
  and replacement ranges. It exited with code 0 without a dispatch loop. The temporary entry point was removed.
- Final Debug CLI: `Timeline` passed 156 checks and `IdentityPlayer` (JIT O3) passed 4.
- After the collection split, `Timeline` passed 156 checks and the `snex_diagnostics` playground suite passed
  39 cases, including the synchronous base and an editor collection with background work disabled.
- The maintainer confirmed that HISE builds and completion works in the HISE code editor after the split.
  macOS has not been verified.

### L2. Transport and lifecycle

- [x] Implement byte-oriented `Content-Length: <UTF-8 byte count>\r\n\r\n<payload>` framing using existing
  C++/JUCE facilities. Handle split reads, back-to-back messages, optional headers, bounded sizes, EOF and
  malformed input. Use binary stdin/stdout on Windows. Serialize and flush writes. Reserve stdout exclusively
  for framed protocol messages, including in Debug; send logs to stderr. Do not mix normal CLI output into it.
- [x] Implement JSON-RPC requests, responses, notifications, string/integer IDs, error codes, cancellation,
  `initialize`, `initialized`, `shutdown` and `exit`. No replies to notifications. Advertise only working features.
  Keep framing reusable for DAP without making LSP depend on any debugger classes.
- [x] Start a Python subprocess test harness talking to the exact built binary over pipes. Exercise protocol
  startup and clean shutdown without Zed. Use timeouts and drain stderr to make deadlocks visible.

Implementation and verification (Windows Debug/x64):

- `Source/snex_ProtocolTransport.{h,cpp}` owns stdio framing. Headers are bounded at 8 KiB and incoming
  payloads at 16 MiB. Invalid framing terminates the stream. Invalid JSON returns -32700 and parsing continues.
- `Source/snex_LanguageServer.{h,cpp}` uses the repository's standalone nlohmann JSON header for strict wire
  parsing and serialization. Input queues work and marks cancellations; one worker dispatches in order.
  The active request stays in the queue until its response is committed. `initialized` is currently a no-op.
- `python tools/snex_compiler/test_lsp.py -v`: 8 tests passed, including queued cancellation under pipe
  backpressure, split writes, UTF-8 IDs, framing errors, lifecycle, mode exclusivity and no stray stdout.
  `Timeline` passed 156 checks and `IdentityPlayer` (JIT O3) passed 4. No Zed or macOS verification yet.

### L3. Documents, positions and diagnostics

- [x] Start with `TextDocumentSyncKind.Full`, `didOpen`, `didChange`, `didSave`, `didClose`. One document
  per URI. Preserve the client's exact URI spelling for responses, use a consistent internal base location and
  a normalized local path when needed. Unsaved text wins over disk. Support a standalone file without a project.
- [x] Track text, version, open generation, analysis configuration, pending work and `Diagnostics::Report::Ptr`.
  Reject or ignore stale changes. Invalidate on close/reopen even if version numbers repeat. Default to two
  channels like `Diagnostics::Source`, and include the channel count in the analysis cache key.
- [x] Convert zero-based LSP UTF-16 positions to JUCE code-point offsets and back. Prefer `charIndex` for
  `UriLocation`, respect one-based internal line/column fields and retain the same URI and processor ID as the
  report's base. Test CRLF, LF, EOF, non-BMP characters, invalid surrogate splits and URI escaping on Windows.
  Avoid rescanning the entire document per emitted symbol if profiling shows it matters.
- [x] Coalesce edits (start with 200 ms). Parse on a serialized worker or equivalent ordered scheduler.
  Never publish stale results. A query should see the newest snapshot, not an earlier tree or a disk reload.
  Avoid shared mutation of JUCE documents or compiler state across threads. No JUCE message loop dependency.
- [x] Call `Diagnostics::createReport({ text, baseLocation, numChannels })`. Retain the report, not only its
  tree. Keep logger notifications disabled and read `report->errors` directly.
  Publish `textDocument/publishDiagnostics` with URI, version, source `snex` and severity 1/2/3/4 for
  error/warning/info/hint. Use a valid token range where possible. Publish empty lists when fixed or closed.
  Handle a report with errors but no root. Add applicable realtime checks with the correct callable context.
  A recoverable diagnostics report is not equivalent to successful compilation or a complete compiler error list.

Implementation and verification (Windows Debug/x64):

- `Source/snex_LspDocument.{h,cpp}` owns a snapshot and its report. Object lifetime defines the generation;
  every accepted open/change replaces it. The exact client URI is both the document key and base location.
  The worker defers publishing if messages arrived during analysis. Save flushes pending work without disk I/O.
  Completion calls `analyse()` on the current snapshot, even during debounce, to reuse its report.
- `SourcePositions` indexes line ranges and supplementary characters. A temporary Debug probe checked both
  directions, adjacent surrogate pairs, invalid splits, CRLF and EOF. It was removed after passing. L4 added
  permanent reverse-position tests. CLI realtime checks use exported signatures, not fixture scripts.
- Fixed two shared parser issues found during protocol testing: storage-unit offsets in UTF-8 preprocessing
  and diagnostics, and a non-terminating argument loop at EOF during function call analysis.
- `test_lsp.py -v`: 14 passed. Playground `snex_diagnostics`: 41 passed. CLI `Timeline`: 156 checks passed;
  `IdentityPlayer` JIT O3: 4 passed. Recheck the shared parser changes in the HISE editor with the maintainer.

### L3 follow-up. Strict frontend diagnostics

- [x] `LspDocument::prepareDiagnostics()` runs the recoverable pass after 200 ms and, if there is no blocking
  error, the strict pass after 500 ms of inactivity. Save bypasses both delays. Publish one combined list.
  `analyse()` remains independent and never requests strict validation. Both stages use the serialized worker.
- [x] `Compiler::validateSyntax()` creates a fresh scope and compiler with stock runtime signatures. The new
  `ClassCompiler::Mode::ValidateFunctions` stops after function parsing, symbol resolution and type checking,
  before function compilation and root constructors. The first strict failure is cached outside the report.
  No JS is evaluated, so fixture-only runtime names such as `Probe` in `Timeline.snex` may be unresolved.
- Windows Debug: 15 protocol tests and 42 playground diagnostics cases passed, including completion symbol
  retention after a strict failure. `Timeline` passed 156 runtime checks and JIT O3 `IdentityPlayer` passed 4.
  The Zed highlighting example and IdentityPlayer also returned clean diagnostics over pipes.

### L4. Zed integration and completion

- [x] Added the Rust launcher and SNEX-only language server entry to `zed-snex`. It resolves `snex_compiler`
  from the extension work directory (`bin/` under `PWD`) and launches `--lsp`. The Debug build script
  deploys this copy when the SNEX extension is installed. `cargo fmt --check` and offline `cargo check` for
  `wasm32-wasip2` passed. No changes to the grammar, C++ association or HISEScript adapter.
- [x] Maintainer confirmed `#error` diagnostics in Zed before strict validation was added.
- [x] Maintainer confirmed strict function-body diagnostics in Zed.
- [x] Implement `textDocument/completion` for explicit requests and `.` / `:` triggers (the latter for `::`).
  Extract the input, receiver and replacement selection from the same snapshot used for the report. Suppress
  comments. Use the shared providers and matching/ranking rules from L1. Confirm that `::` and partial
  identifiers are preserved; the HISEScript-only symbol scanner is not appropriate for SNEX.
- [x] Reuse `getLspDiagnosticObject()` and `addLspLocation()` where applicable. Remap edit coordinates to
  UTF-16, preserve the receiver and replace only the intended token. Normalize unsupported completion kinds,
  deduplicate without losing overloads, and respect Markdown/snippet capabilities. Do not send placeholders
  as snippets unless supported. Eager documentation is sufficient initially; no resolve provider is required.
- [x] Protocol and playground coverage includes locals, shadowing, overloads, structs, `auto`, namespaces,
  built-in types, Math, macros and incomplete statements. A direct `wrap::fft_analyser<Meter>` receiver
  offers `setFFTSize`; `sample_analysis::processor<FFT> analyser; analyser.get<0>().setF` yielded no items.
  The scanner retains the chain but the shared resolver does not infer that return type.
- [x] Maintainer confirmed live completion in Zed.
- [ ] Compare insertion and ranking with the embedded editor, including snippet tab stops.

Windows Debug/x64: 22 protocol tests, 45 playground diagnostics cases, 156 Timeline checks and 4 JIT O3
IdentityPlayer checks passed. `Source/snex_LspCompletion.cpp` uses the shared snapshot token collection,
`getLspDiagnosticObject()` and UTF-16 `lspRange()` instead of the GUI-only `addLspLocation()`. Client
capabilities control Markdown and snippets. Cached built-ins are shared only within one server session.

### Native API documentation

- Phase 3 Batch 2 adds ProcessData, ProcessDataDyn, FrameProcessor and OscProcessData. The
  processing types expose `as<T>()` before first use through the shared diagnostics provider.
- Batch 3 adds `span`, `dyn` and `heap` in `hi_snex/snex_docs/snex_docs_ComplexTypeLibrary.cpp`.
  Bind the template in `BaseCompiler` and the methods on each `FunctionClass` in `snex_core`.
  Only `heap::setSize()` and `heap::makeCopyOf()` are realtime-unsafe among these array methods.
  See [the catalogue plan](api-catalogue-plan.md). `test_stripped.py` checks a separate docs-off CLI.
- Batch 4 adds ExternalData, MonoSample, StereoSample and FFTInfo alongside PrepareSpecs in
  `hi_snex/snex_docs/snex_docs_ExternalObjects.cpp`. The ten other external types live in
  `hi_snex/snex_docs/snex_docs_ExternalComplexTypeLibrary.cpp`.
- Batch 5a covers the 19 VectorMath methods in `hi_snex/snex_docs/snex_docs_ApiClasses.cpp`. The
  catalogue includes all backend hints; live completion uses native dispatch.
- Batch 5b completes the 121 Math overloads and all six `ranges::` functions. Match qualified completion
  against exported operations by signature, not just label.
- Batch 6 covers the eight `index::` templates in `hi_snex/snex_docs/snex_docs_IndexLibrary.cpp`.
  Field availability is prose, not a condition evaluator. Completion shows the actual instantiated
  members.
- Built-in closeout covers ChannelPtr, ExternalFunctionMap, ExternalFunction, ranges::Identity, Math
  constants, NumChannels and the five built-in array aliases. The catalogue's Globals group is not a
  receiver. Keep NumChannels symbolic: the standalone editor's channel count is not a target guarantee.
- Optional library documentation (data, parameters, containers, wrappers, FFT,
  sample analysis and native nodes) is deferred to a separate session. Check with the maintainer about
  the parallel node documentation system before changing those files.
  The corresponding `snex_library/` files attach them for completion with `SET_SNEX_DOCS`.
  `snex_docs/Helpers.cpp` collects them for `--export-api` without instantiating the compiler.
  For non-void SNEX wrappers, use `withReturnType()`; omit it for void.
  The wrapper signature, not the underlying object's C++ method, determines argument and return types.
- `FunctionData::setDocumentation()` validates `ValidatedJSON::MetadataItem` trees without evaluating JSON.
  Invalid metadata leaves the signature intact. Shared completion uses `getDocumentation(true)` to include
  optional examples, such as `ModValue::getChangedValue` in `handleModulation`. `getDocumentation()` omits
  examples for compact views. The shared `formatCompletionMarkdown()` in `snex_DebugTools.cpp` wraps the
  signature and body for Math, ranges and resolved members.
- Use `f.document(summary, { { "$returnType", result }, { "argument", description } }, example)` for
  an existing `FunctionData`. The shorthand creates the same metadata and uses the same validator. Supply
  the same names as existing default arguments; defaults are keyed by symbol identity. Do not document
  the implicit native object pointer. Keep compiler-only operators and lifecycle hooks out of member lists.
- Coverage includes Math overloads, range functions, native objects, audio and event methods, array views,
  indices, callback prototypes, wrapper controls, parameter connections and sample analysis readers/writers.
  Array methods come from `ComplexType::getFunctionClass()` even when the receiver is not a `StructType`.
  Template registration summaries take precedence over generated C++ docs. Macros still use preprocessor
  descriptions; user symbols and runtime-injected callables are not native API registrations.
- `test_builtin_documentation_coverage` checks the wire output, including 121 Math overloads, six range
  functions and representative instantiated receivers. It feeds fenced examples back to strict validation
  without executing them. This is not exhaustive coverage of every template instantiation or host library.
  Windows Debug: the broader `snex_complex_tests` run passed 173 cases after registering the fixture's
  nested span in `testExternalStructDefinition()` so the interpreter can look up its type by name.
- [ ] Maintainer: check shared popup formatting in the embedded editor and the expanded API in Zed.

### L5. Navigation and standalone release gate

- [x] Implement `textDocument/hover` and `textDocument/definition` using exact symbol resolution at the
  cursor, not the first prefix match. Use symbol type/detail, optional documentation and `getTokenLocation()`.
  Return null for unresolved or non-source targets. Do not invent file locations for built-ins.
- [x] Implement `textDocument/documentSymbol` from the declaration tree, including nested scopes, `range`
  and `selectionRange`. Omit synthetic nodes and ensure child/identifier ranges are valid.
- [x] Run protocol regressions with no HISE process: string and numeric IDs, malformed framing, full edits,
  incomplete code followed by valid declarations, error clearing, stale work, close/reopen, multiple documents,
  Unicode/CRLF, macro positions, edits, hover, definitions, symbols, cancellation and shutdown. Test no stray stdout.
- [x] Document CLI usage and client setup. `snex_LspNavigation.cpp` uses the completion snapshot, exact
  case-sensitive names and verified source tokens. Overloads can yield multiple locations. Clients without
  hierarchical symbol support receive flat SymbolInformation. A changed macro column can suppress a target.
- [x] Windows Debug: 35 protocol/export tests passed. Direct stdio checks against the deployed server
  using `zed-snex/examples/highlighting.snex` found Meter and Analysis, resolved scratch and ps, and
  returned setSize and blockSize help. This does not verify how Zed renders the responses.
- [ ] Verify in Zed with the maintainer: live errors, repair, completion
  insertion, hover, navigation and ordinary syntax highlighting when the executable is missing.
- [ ] **G1 - Stop for maintainer acceptance of LSP as a standalone feature.** No DAP work required to ship.

LSP follow-ups, not G1 blockers: signature help, lazy completion resolution, semantic tokens, inlay hints,
workspace support and references. HISEScript references use `JavascriptLocationTreeHelpers::getOccurrences()`;
SNEX function-call annotation alone is not a general occurrence index. Investigate before advertising references.

## Milestone 2 - Standalone SNEX debugger (after G1)

### D1. Adapter and debug session

- [ ] Inspect `hi_snex/snex_interpreter/snex_Engine.{h,cpp}`, `snex_public/snex_Session.cpp`,
  `snex_components/snex_SnexSessionEditor.cpp`, `hi_tools/hi_dev/UriLocation.{h,cpp}` and CLI simulator code.
  Existing hooks include breakpoint resolution, queued updates, call stacks and `StepInto`, `StepOver`,
  `StepOut`, `Resume`. Audit their actual behavior before adding new interpreter instrumentation.
- [ ] Implement `--dap` using the shared framing only. Implement `initialize`, `launch`, `initialized`,
  `setBreakpoints`, `configurationDone`, `threads`, `disconnect` and termination events. Respect client
  line/column bases and path format; DAP defaults differ from LSP. Map breakpoint verification to actual
  executable statements. Wait for configuration before running. Report compile failures without hanging.
- [ ] Launch a saved `.snex` program using the existing offline simulator and interpreter, initially O0.
  Define launch settings from actual CLI options: program, entry point if needed, sample rate, block size,
  channels, input/test signal and bounded duration. No JIT debugging, live HISE attach or realtime audio.
  Treat launch as explicit execution, never a consequence of opening a document.

### D2. Execution control and inspection

- [ ] Keep protocol input responsive on a separate thread from execution. Use interpreter statement checkpoints,
  not OS thread suspension. Implement `continue`, `pause`, `next`, `stepIn`, `stepOut`, `stopped` and `continued`.
  Document that native calls may delay pausing until control returns. Disconnect/EOF must wake a stopped worker,
  cancel processing, join threads and release all session state. Avoid callbacks into destroyed sessions.
- [ ] Implement `stackTrace`, `scopes`, `variables` and limited read-only `evaluate`. Expose arguments, locals
  and members with SNEX types. Give frames and variable handles a stopped-state lifetime; invalidate on resume.
  Page large `block`, `span`, `dyn` and `heap` values. Include useful `ProcessData` and `FFTInfo` summaries.
  Avoid arbitrary expression execution, mutation and unbounded buffer copying during inspection.
- [ ] Send simulator output via DAP `output` events or stderr, never raw stdout. Test with the subprocess harness:
  launch, breakpoint hit, stack, variable expansion, nested calls, stepping, continue, exit, invalid breakpoints,
  stale handles and disconnect while paused. Include a deterministic sample-by-sample DSP example.

### D3. Zed and acceptance

- [ ] Add the DAP registration, Rust launcher and launch schema following `zed-hisescript/src/lib.rs` and
  `debug_adapter_schemas/hise-cli.json`. Launch `snex_compiler --dap` directly, not the HISE CLI proxy.
  Provide a working `.zed/debug.json` example and document supported options and limitations.
- [ ] **G2 - Maintainer verifies Zed launch, stepping, inspection and clean disconnect.** Confirm LSP remains
  usable during a stopped session. Defer conditional breakpoints, watch mutation and attach until justified.

## Verification and repository rules

Follow the current repository instructions. Keep changes scoped; the Zed extension lives in a separate repository.
Do not build HISE or project DLLs. Release builds and live editor verification belong to the maintainer.
From the HISE modules root use the documented Debug workflow, for example:

```text
python tools/snex_compiler/buildandtest.py --build-only
python tools/snex_compiler/buildandtest.py --test:Timeline
python tools/snex_compiler/buildandtest.py --test:IdentityPlayer --backend:jit --optimizations:O3
```

Use the exact Debug executable for protocol tests, not an arbitrary PATH installation. If shared SNEX editor or
parser code changes, also use `tools/snex_playground/buildandtest.py` per its README for relevant regressions.
If extracting shared conversion code changes HISEScript behavior, request maintainer verification of the existing
HISE REST LSP/DAP tests. Keep this checklist current and record verified results separately from planned tests.

Protocol references: https://microsoft.github.io/language-server-protocol/specifications/lsp/3.17/specification/
and https://microsoft.github.io/debug-adapter-protocol/specification
