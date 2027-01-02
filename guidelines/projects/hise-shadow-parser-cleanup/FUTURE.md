# Outstanding work - hise-shadow-parser-cleanup

### Initialization review

- Retire `#strict`, `#warn`, `#unsafe` and `Scripting::CallScopeWarnings` completely. Static findings are report-only, not a reason to block registration. Preserve structural realtime safety checks.
- Preserve active validations through existing shadow mechanisms. Remove dead registrations and record coverage gaps. Pause if preserving active behavior requires new machinery.
- Target the standard frontend-off and backend-on pair. Work through M1-M3 autonomously, then hand off to the maintainer for M4 builds. Record unrelated prototype code and stubs in `FOLLOW_UPS.md`.
- The existing roadmap reports ApiValidator removal, while the initial spot check reports an unconditional `ApiValidator.cpp` include in `hi_scripting_01.cpp`. Reconcile the remaining implementation and shared runtime dependencies before excluding that unit.

### Outstanding notes

Other outstanding items in `guidelines/development/SHADOW_PARSER_ROADMAP.md` remain outside this project's execution sequence: predefined objects, `RuntimeIdCheck` classification and standalone warning demotion, folding `DiagnosticResult::Classification` into `DiagnosticResult::ErrorCode`, line-number-specific autocomplete scoping, anonymous captures including `=>` and `Array.sort()` call sites, and reviewing DiagnosticIdeas for additional input.

## M5 - Consolidate scripting debug guards and clean up callstacks

- After M4, define `HISE_INCLUDE_SCRIPTING_DEBUG_TOOLS` as `USE_BACKEND` in `hi_core.h`, not an independent configuration. Replace `HISE_SHADOW_PARSER_ENABLED`, `ENABLE_SCRIPTING_BREAKPOINTS`, `ENABLE_SCRIPTING_SAFE_CHECKS` and `HISE_WARN_UNDEFINED_PARAMETER_CALLS`. Review project and export configuration references without regenerating projects.
- Consolidate nested guards and migrate scripting-specific `USE_BACKEND` checks for error reporting, validation, timeouts, instrumentation, breakpoints and REPL work. Keep actual IDE dependencies, SNEX sessions, profiling and audio guards separate.
- Exclude synchronous and async callstack collection and storage from plugins. Keep the IDE runtime toggle, processor IDs and error locations. Retain `UriBreakpoint` ownership, executor and thread runner interfaces.
- Keep parser recovery independent of reporting. In particular restore progress on excess API arguments in `JavascriptEngineParser.cpp`: frontend `throwError()` can return without consuming a token.
- Audit residual shadow bookkeeping including ordinary `String`, `Array` and `bool` members, argument construction, allocations and execution paths.

### Acceptance

- Maintainer verifies frontend and backend builds, backend shadow parsing and callstack toggle, and frontend parser recovery. No residual shadow parser work or callstack collection in plugins.
- Runtime errors, structural realtime safety checks and audio-thread guards retain their intended behavior. Verify migrated callback diagnostics including deferred Broadcaster listeners and synchronous dialog callbacks.

## M6 - Replace the frontend JavascriptProcessor error provider with a dummy

- Keep `JavascriptProcessor::ErrorProvider` intact for scripting debug builds. Start the frontend replacement with only its constructor. Do not replace shared `UriErrorLogger` or runtime `UriError` results.
- Use maintainer compiler errors to classify consumers. Add inline no-ops only for cheap public calls; exclude diagnostic-only work and expensive arguments. Check scriptnode exception forwarding and `SnexDynamicExpression` logger pointers without dropping runtime processing or leaving null dereferences.
- Check public no-op helpers for residual object-size or execution overhead. Update `guidelines/development/SHADOW_PARSER_ROADMAP.md` to reflect only completed cleanup.

### Acceptance

- Maintainer verifies both builds, IDE diagnostic delivery, plugin runtime error handling and audio-thread safety. No frontend provider infrastructure, diagnostic-only allocations or argument construction remain; check actual object layout rather than assuming an empty member has zero size.
