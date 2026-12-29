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
