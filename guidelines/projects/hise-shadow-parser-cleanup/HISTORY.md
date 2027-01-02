# History - hise-shadow-parser-cleanup

### Source-reported history

The branch was reported to have lost plugin export capability after backend-only HiseScript shadow parser code was added. The initial investigation on `snex_fft` identified the actual feature flag as `HISE_SHADOW_PARSER_ENABLED`, rather than the initially recalled `HISE_INCLUDE_SHADOW_PARSER`. No files were modified or builds performed during the reported investigation.

The initial four-pass proposal (Phase 1 restore frontend compilation, Phase 2 remove runtime overhead, Phase 3 exclude diagnostics, Phase 4 verify both configurations) and the interim A/B split between export restoration and later callscope retirement were superseded by the final four-phase recap. The current sequence removes legacy callscope analysis and separates runtime API classes before excluding the diagnostic hierarchy and chasing compilation errors.

### Profiling toolkit precedent

`hi_tools/hi_tools.h:302-318` selects real profiling headers or `hi_tools/hi_dev/DummyDebugSession.h` using `HISE_INCLUDE_PROFILING_TOOLKIT`; implementation files are excluded in `hi_tools_03.cpp`. The dummy header retains required enums and nested types in `DebugSession`, ordinary `repaint()` behavior in `DummyProfiledComponent`, empty RAII profiling and hooks in `DummyProfiledProcessor`, an empty `DummyProfiledLookAndFeel`, null-returning or no-op `DummyProfileRecordingSession` methods and empty profiling scopes in `DummyProfileCollection`.

Public macro aliases map `ProfileCollection`, `ProfiledComponent`, `ProfiledProcessor` and `ProfiledLookAndFeel` to dummy implementations and `ProfiledSampleThreadPool` to `SampleThreadPool`. This permits configuration-independent usage such as `ProfiledProcessor::Profiler p(*mfx, 0);` in `EffectProcessorChain.cpp:265`.

`DebugProfileTools.h:234` defines `PROFILE_ONLY(x)` as `x;` when enabled, while `DummyDebugSession.h` defines it as empty when disabled. This removes whole registration expressions, including argument evaluation. Some existing profiling dummies retain virtual methods, reference-counted pointers or weak-reference machinery, so the precedent does not itself guarantee zero overhead.

### Existing roadmap context

`guidelines/development/SHADOW_PARSER_ROADMAP.md` already identifies hiding diagnostics behind `HISE_SHADOW_PARSER_ENABLED`, removing callscope machinery and `RealtimeSafetyInfo`, moving enums into `DiagnosticBase`, migrating diagnostic lambdas and Graphics validations, and separating `ApiClass` from `DiagnosticBase` as outstanding work.

The roadmap reports prior work on warning/error numbers with CLI lookup, type detection from return and parameter types, recoverable `location.throwError()` handling through `logDiagnostics()`, cross-file include resolution, control-structure checking without loop execution, removal of namespace data structure swapping, `Expression::hasSideEffects()` and `getObjectTypeInformat()`, removal of custom expression handling and ApiValidator, making `RootObject::ObjectTypeMap` standalone, and cleanup of ObjectTypeMap structures using `ScopedStack`. These reports do not establish completion of the current cleanup phases.

## M1 - Remove legacy callscope analysis

The investigation identified two parallel implementations. The legacy backend-only AST analyzer traverses compiled expressions, propagates warnings through inline function calls and stores per-function `RealtimeSafetyInfo` for registration-time checks. The shadow parser independently uses `ObjectTypeMap::ScopeStack`, `ObjectTypeMap::TypeScope`, `LightweightDiagnostics::checkCallScope()` and API-tree metadata from `LightweightDiagnostics::FunctionInfo`.

The user reported that static analysis worked well and avoided some false positives. The earlier suggestion to retain the legacy analyzer temporarily was superseded by the decision to remove it first.

`HiseJavascriptEngine.cpp:1047` maps an initial `#strict` directive in `onInit` to `SL::Strict`. The global `Scripting::CallScopeWarnings` setting defaults to `Unset` and can select `Strict`. In `ScriptingApi.cpp:1093`, `Message.setAllNotesOffCallback()` can report `Callback is not safe for audio-thread execution` through `RealtimeSafetyInfo::check()`. Independently, `ApiDiagnostics.cpp:439` selects `StrictnessLevel::Strict` when `checkRealtimeRequirementProperties()` identifies realtime requirements.

The existing shared enums are `CallScope : uint8` with `Unknown`, `Init`, `Unsafe`, `Warning`, `Safe`, and `StrictnessLevel` with `Unset`, `AllowInit`, `Unsafe`, `Warn`, `Strict`.

## M2 - Decouple runtime API classes from diagnostics

`DiagnosticBase` in `JavascriptApiClass.h:566` currently combines runtime API registration with shadow diagnostics. The inheritance relationship predates the separate lightweight representation. `LightweightDiagnostics::Factory::createInternal()` now builds shadow objects from the API tree and registered diagnostic implementations, and `LightweightDiagnostics::runTests()` performs checks on them. The investigation found no external callers of `createDiagnosticPrototype()`.

Separating the classes supersedes the earlier partial-dummy proposal for `DiagnosticBase` and is intended to remove diagnostic storage from runtime API objects even in backend builds.

## M3 - Exclude shadow parser infrastructure

The spot check found that `HiseJavascriptEngine.cpp:749-875` guards `logDiagnostics()`, `logDiagnosticsOrThrow()` and `resolveTypeDefinitionInScopeTree()`, while `FunctionObject::invokeShadowParse()` calls them without a corresponding feature guard. A runtime `getShadowParser()` check cannot resolve references to declarations or definitions excluded at compile time.

The investigation also identified shadow machinery embedded in engine runtime classes and diagnostic implementation files included unconditionally. These findings were based on source inspection, not a compiler run.
