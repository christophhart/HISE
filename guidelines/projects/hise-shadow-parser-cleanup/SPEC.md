# Standing requirements - hise-shadow-parser-cleanup

## Established requirements

- Retain the deliberate exclusion of shadow parser functionality and overhead from compiled frontend plugins.
- Through M4, use the existing `HISE_SHADOW_PARSER_ENABLED` flag (defaults to `USE_BACKEND`). From M5, use `HISE_INCLUDE_SCRIPTING_DEBUG_TOOLS` defined as `USE_BACKEND` for scripting development functionality, not as an independent build option. Keep actual IDE dependencies under `USE_BACKEND`.
- M6 replaces only the frontend `JavascriptProcessor::ErrorProvider`. Retain shared `UriErrorLogger`, `UriError` and the `UriBreakpoint` interfaces.

- Inside the Javascript engine, use explicit preprocessor guards on types, members and execution paths. Use visible `#if` / `#else` implementations where runtime and diagnostic behavior differ.
- Outside the engine, keep public consumer interfaces configuration-independent, following the `HISE_INCLUDE_PROFILING_TOOLKIT` precedent.
- Prefer complete exclusion of purely diagnostic types and implementation files. Dummy implementations are acceptable for public consumers only where they optimize away completely. Avoid residual argument evaluation, side effects, storage or object-size overhead.
- Use root-type exclusion and compiler errors to expose dependencies. Runtime conditionals are not substitutes for compile-time exclusion of unavailable types.
- Preserve actual runtime API function registration, runtime script error handling and safety mechanisms. Retain structural `isRealtimeSafe()` requirements, including inline-function requirements for realtime callbacks, and `WARN_IF_AUDIO_THREAD` and related runtime guards.
- Make the shadow parser the single source of truth for static callscope analysis. Distinguish static diagnostics from actual runtime safety enforcement.
- Unrelated feature work from `guidelines/development/SHADOW_PARSER_ROADMAP.md` is outside this cleanup.

## Proposed requirements (not approved)

- Where public registration expressions must disappear entirely, consider a `SHADOW_PARSER_ONLY(...)` macro modeled on `PROFILE_ONLY(x)` to eliminate argument construction and references to unavailable diagnostic types.
- Use the existing `EMIT_SHADOW_PARSER_WARNING` pattern in `hi_scripting.h:137` as a model for switching between diagnostic reporting and regular audio-thread warnings.
- Avoid introducing a dedicated `DummyDiagnostics.h` unless compiler-driven cleanup demonstrates a need for additional public compatibility types.


## Refinements - Contract updates

- M1: Retire #strict, #warn, #unsafe and Scripting::CallScopeWarnings completely. Context-dependent static findings are report-only, superseding strict-mode callback registration rejection and migration of legacy strictness controls.

- M2: Keep ApiClass independent of DiagnosticBase, superseding the partially stripped DiagnosticBase approach. Preserve active validations through lightweight diagnostics and remove dead registrations without activating dormant warnings.

- M5: Exclude synchronous and asynchronous callstack collection and storage from plugins while retaining the IDE runtime toggle, processor IDs and error locations. This supersedes relying on breakpoint guards and runtime settings alone.

- M4: When merging origin/develop, retain this branch's USE_BACKEND guards around the entire ScopedBackendDeactivator class and its call site, superseding guards limited to constructor and destructor bodies.

- M4: The exporter-generated Plugin.cpp must own the SNEX callable factory definition, superseding the hi_frontend implementation. Emit an empty factory fallback until generated hardcoded SNEX registration is available; functional frontend SNEX loading is not required for this cleanup.
