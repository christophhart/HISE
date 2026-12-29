# Outstanding work - snex-external-editor

### Outstanding notes

### External deployment and grammar handover
- The external maintainer must publish regenerated `tree-sitter-snex/src`, pin that revision in `zed-snex/extension.toml` and reinstall `zed-snex/` via `zed: install dev extension`. Publication, pin and reinstall remain unverified. Keep generated WASM, target directories and local paths out of commits.
- Restart the language server after deployment. Check `extensions/work/snex/bin/` under `%LOCALAPPDATA%/Zed` or `~/Library/Application Support/Zed`. Consult `zed.md` and `%LOCALAPPDATA%/Zed/logs/Zed.log` for silent failures.
- External DAP registration, Rust launcher and schema implementation belong to `zed-snex`, using `zed-hisescript/src/lib.rs` and `debug_adapter_schemas/hise-cli.json` as references only.

### Deferred scope
- Defer plugin-stripping consumer audit and HiseScript changes.
- General references, workspace search, signature help, lazy resolve, semantic tokens and inlay hints are follow-ups, not G1 requirements.
- Conditional breakpoints, watch mutation and attach are deferred.
- Native registration coverage remains with `snex-api-catalogue`; optional library help and publication are not standalone LSP acceptance gates.

### Future document relationships
- `maintains` [tools/snex_compiler/README.md](../../../tools/snex_compiler/README.md): LSP and future DAP setup.
- `references` [guidelines/snex/runtime.md](../../snex/runtime.md) for session boundaries.
- `references` [guidelines/snex/graph-pipeline.md](../../snex/graph-pipeline.md) for shared analysis.
- `references` [guidelines/snex/graph-dsl.md](../../snex/graph-dsl.md) for graph queries.
- `references` [guidelines/style/snex-api-documentation.md](../../style/snex-api-documentation.md) for shared popup content.

## L1 - Shared headless language queries

- Verify effective `JuceLibraryCode/AppConfig.h` after maintainer-coordinated project regeneration. Early evidence used the module default.
- Recheck declaration and unity guards, shared provider registration and headless versus GUI ownership.
- Compare `TextDocument.cpp` (`createAutocompleteData()`) with `CompletionContext::parse()`, including template arguments, calls and indexing independently of type resolution.
- Recheck shared parser fixes in the embedded editor with the maintainer.

### Acceptance

- Exercise synchronous and GUI collections with background work disabled using `snex_diagnostics` as described in `tools/snex_playground/README.md`.
- Confirm source-dependent completion remains available without a window or dispatch loop and that locals are not reused across edits.
- Preserve Timeline and JIT O3 IdentityPlayer runtime behavior.

## L2 - Protocol framing and LSP lifecycle

- Check advertised capabilities against dispatch in `snex_LanguageServer.cpp:89-117`.
- Retain framing, lifecycle and cancellation regression coverage when changing the CLI.

### Acceptance

- Exercise split writes, adjacent frames, UTF-8 IDs, framing errors, mode exclusivity and queued cancellation under pipe backpressure.
- Verify no stray stdout, no notification replies and clean shutdown after the null result.
- Confirm malformed JSON returns -32700 without terminating parsing; broken framing, unexpected EOF and exit without shutdown return 1.

## L3 - Versioned snapshots and recoverable and strict diagnostics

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

- Recheck unsaved text, edits, positions, close, receivers, symbols and macros against `tools/snex_compiler/test_lsp.py:571-659`.
- Check `getInnerTree()` and `closeLocation` for scope containment and verify graph-specific query limits in `snex_LspNavigation.cpp:8-15,38-65`.
- Keep protocol/export results distinct from live Zed rendering and acceptance.

### Acceptance

- Verify exact case-sensitive identifiers and ranges, overload declaration targets, null unresolved targets and absent invented built-in locations. Suppress mismatched tokens after macro expansion shifts columns.
- Verify declaration-based nested document symbols omit synthetic nodes, contain child ranges and identifier `selectionRange` within `range`, and fall back to flat `SymbolInformation` without hierarchy support.
- Hover concrete `=>`, `<=>` and `|=>` for units, scaling, known ranges, provenance and fan-out. Check graph references only within the open document.
- Exercise multiple documents, stale work, error clearing and close/reopen with reused versions.

## G1 - Maintainer acceptance of standalone LSP in live Zed

- Confirm the extension's private server revision, restart it and open a standalone `.snex` file. Review the deployed server, not PATH or linker output.
- Compare the live Zed experience with the embedded editor, including shared parser fixes, actual insertion, documentation rendering and navigation on unsaved text.
- Record client, platform, binary, grammar revision, cases, gaps and the maintainer's explicit standalone LSP decision.
- Stop here before any DAP work until the maintainer explicitly accepts G1.

### Acceptance

- Introduce a live error, repair it without saving and verify stale diagnostics disappear. Confirm completion still works after a strict failure.
- Compare ranking, actual insertion, snippets and argument/template tab stops for a partial identifier, `Math.`, `::`, overloads and a native receiver. Keep the receiver intact.
- Review Markdown, examples, warning order and popup formatting in both clients, not just response labels.
- Inspect hover, go-to-definition and nested document symbols on unsaved text, including `zed-snex/examples/highlighting.snex`. Check Meter, Analysis, scratch, ps, setSize and blockSize, exact identifiers and ranges, overload targets and missing built-in locations. Repeat after edits.
- Verify ordinary syntax highlighting with the executable missing. Restore the private copy and verify recovery.
- Obtain explicit maintainer acceptance. Graph debugger checks, catalogue publication and protocol passes cannot supply it.

## L6 - Project-aware document context and language services

- [CLI handoff](../../snex/runtime.md#cli-project-nodes): keep the inventory scoped to its project. Inspect metadata via C6, not the build traversal or opaque factory. The CLI's ancestor suggestion is diagnostic only.

- Take over the editor portion of former `snex-compiler-usability#M5`. Reuse the compiler's host-side project context and resource resolution and consume `snex-scriptnode-metadata#C6` records. Do not parse SNOBs in editor adapters.
- Select context per document: explicit project configuration, then nearest enclosing HISE project, then standalone. Never use HISE's last-opened project or change CLI working-directory semantics. Decide how the embedded host supplies equivalent context.
- Associate the correct catalogue and resource paths with each snapshot. Refresh on relevant project, artifact and document changes; invalidate stale completions and diagnostics without mutating unrelated sessions.

### Acceptance

- Verify simultaneous projects with overlapping IDs, project switches, standalone documents, project-relative resources and artifact changes without restarting the server.
- Exercise graph `project.*` and handwritten `project::` completion, parameter and callback information and hover through shared language intelligence. Check the diagnostic token/type path separately from graph catalogue enumeration.
- Report missing dependencies and stale artifacts and clear resolved diagnostics. Verify embedded and external consumers share the same semantics without DSP execution, automatic builds or native DLL loading.

## D1 - Standalone DAP adapter and interpreter launch

- Audit `hi_snex/snex_interpreter/snex_Engine.{h,cpp}`, `hi_snex/snex_public/snex_Session.cpp`, `hi_snex/snex_components/snex_SnexSessionEditor.cpp` and `hi_tools/hi_dev/UriLocation.{h,cpp}` before adding instrumentation.
- Verify existing breakpoint resolution, queued updates, stacks, `StepInto`, `StepOver`, `StepOut` and `Resume`.
- Reuse `CommandLineSession`, `CommandLineCodeBuilder` and `AudioCallbackSimulator` in `snex_CommandLineHelpers.cpp`.
- Implement DAP `seq`, `type`, `command`, `request_seq`, responses and events. Respect client path and position bases rather than assuming LSP defaults.
- Support `initialize`, `launch`, `initialized`, `setBreakpoints`, `configurationDone`, `threads`, `disconnect` and termination.
- Launch saved `.snex` explicitly at interpreter O0 with program, optional entry, rate, block size, channels, signal and bounded duration.

### Acceptance

- Verify breakpoints against executable statements and wait for configuration before execution.
- Report compile errors without hanging.
- Verify explicit launch only, with no execution on open.

## D2 - Debugger execution control and read-only inspection

- Separate input and execution threads and use statement checkpoints for `continue`, `pause`, `next`, `stepIn`, `stepOut`, `stopped` and `continued`. Native calls can delay pause.
- Provide `stackTrace`, `scopes`, `variables` and limited read-only `evaluate`. Show typed arguments, locals and members, page block/span/dyn/heap and summarize ProcessData and FFTInfo.
- Invalidate frame and variable handles on resume. Route simulator output through `output` events or stderr.
- On disconnect or EOF, wake paused workers, cancel, join and release sessions without late callbacks.

### Acceptance

- Over pipes, launch deterministic sample-by-sample DSP, hit a breakpoint, inspect the stack and expand variables, step through nested calls, continue and exit.
- Exercise invalid breakpoints, stale handles and paused disconnect separately.
- Verify cleanup without suspended OS threads, arbitrary execution, mutation or unbounded buffer copying.

## D3 - Standalone debugger integration handover and launch example

- Supply a `.zed/debug.json` example and document limitations for direct `snex_compiler --dap` launch.
- Hand off external registration, the Rust launcher and schema to `zed-snex`. Use `zed-hisescript/src/lib.rs` and `debug_adapter_schemas/hise-cli.json` as references only; extension implementation belongs to the external checkout.

## G2 - Maintainer verification of standalone debugging

- Obtain maintainer verification of the standalone debugger in the external editor.

### Acceptance

- Verify launch, stepping, inspection and clean disconnect.
- Verify LSP remains usable while the debugger is stopped.
