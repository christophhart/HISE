# Standing requirements - hise-shadow-parser-cleanup

## Established requirements

- Retain the deliberate exclusion of shadow parser functionality and overhead from compiled frontend plugins.
- Use the existing `HISE_SHADOW_PARSER_ENABLED` feature flag rather than introducing additional `USE_BACKEND` checks for shadow parser functionality. Its default in `hi_scripting/hi_scripting.h:133` is:

```cpp
#ifndef HISE_SHADOW_PARSER_ENABLED
#define HISE_SHADOW_PARSER_ENABLED USE_BACKEND
#endif
```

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
