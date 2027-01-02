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

### Implementation reflection

#### Discoveries

- Eight of eleven registration sites had existing metadata coverage. Two needed validator overrides and Broadcaster needed realtime mode tracking. Deferred listener checks can see the final inferred mode; verify this and synchronous dialog arguments at M4.

#### Follow-ups

- Track prototype stubs in FOLLOW_UPS.md and consider folding the two callback overrides into generated metadata.

<!-- end implementation reflection -->

The investigation identified two parallel implementations. The legacy backend-only AST analyzer traverses compiled expressions, propagates warnings through inline function calls and stores per-function `RealtimeSafetyInfo` for registration-time checks. The shadow parser independently uses `ObjectTypeMap::ScopeStack`, `ObjectTypeMap::TypeScope`, `LightweightDiagnostics::checkCallScope()` and API-tree metadata from `LightweightDiagnostics::FunctionInfo`.

The user reported that static analysis worked well and avoided some false positives. The earlier suggestion to retain the legacy analyzer temporarily was superseded by the decision to remove it first.

`HiseJavascriptEngine.cpp:1047` maps an initial `#strict` directive in `onInit` to `SL::Strict`. The global `Scripting::CallScopeWarnings` setting defaults to `Unset` and can select `Strict`. In `ScriptingApi.cpp:1093`, `Message.setAllNotesOffCallback()` can report `Callback is not safe for audio-thread execution` through `RealtimeSafetyInfo::check()`. Independently, `ApiDiagnostics.cpp:439` selects `StrictnessLevel::Strict` when `checkRealtimeRequirementProperties()` identifies realtime requirements.

The existing shared enums are `CallScope : uint8` with `Unknown`, `Init`, `Unsafe`, `Warning`, `Safe`, and `StrictnessLevel` with `Unset`, `AllowInit`, `Unsafe`, `Warn`, `Strict`.

- implemented: Removed legacy callscope analysis, strictness directives and settings. Static checks passed; callback diagnostic behavior and runtime safety verification remain pending.

- accepted: Maintainer accepted M1 after review of the isolated staging snapshot.

- Remove the `CallScopeAnalyzer` optimization pass, its registration in `JavascriptEngineCustom.cpp:1995` and lazy analysis.
- Remove `RealtimeSafetyInfo`, `SafetyReport` and associated virtual methods, members and inheritance.
- Verify shadow parser coverage of the 11 legacy callback registration checks across Broadcaster, UserPresetHandler, Message, TransportHandler, ScriptMultipageDialog, MidiPlayer, FFT, GlobalCable and ComplexGroupManager, then remove those checks.
- Preserve structural `isRealtimeSafe()` checks and runtime audio-thread guards.
- Remove obsolete callscope metadata lookup infrastructure, including `ApiHelpers::getCallScope()` where unused.
- Remove the strictness directives, setting and override logic. Keep context-dependent static diagnostics without legacy registration rejection.
- Move `CallScope` and `StrictnessLevel` from `WeakCallbackHolder::CallableObject` in `ScriptingBaseObjects.h:268` into `DiagnosticBase`.

## M2 - Decouple runtime API classes from diagnostics

### Implementation reflection

#### Discoveries

- Only LightweightDiagnostics runs the diagnostic map. The old runtime Graphics, property and callback hooks had no active consumer; embedded metadata covers a subset of Graphics checks. Dormant warnings were not activated.

<!-- end implementation reflection -->

`DiagnosticBase` in `JavascriptApiClass.h:566` currently combines runtime API registration with shadow diagnostics. The inheritance relationship predates the separate lightweight representation. `LightweightDiagnostics::Factory::createInternal()` now builds shadow objects from the API tree and registered diagnostic implementations, and `LightweightDiagnostics::runTests()` performs checks on them. The investigation found no external callers of `createDiagnosticPrototype()`.

Separating the classes supersedes the earlier partial-dummy proposal for `DiagnosticBase` and is intended to remove diagnostic storage from runtime API objects even in backend builds.

- implemented: Decoupled ApiClass from DiagnosticBase and removed obsolete runtime diagnostic registrations and prototype machinery. Static checks passed; runtime verification remains pending.

- accepted: Maintainer accepted M2 after review of the isolated staging snapshot.

- Remove `DiagnosticBase` inheritance from `ApiClass`, making `ApiClass` and `DiagnosticBase` separate descendants of `ReferenceCountedObject`. Keep `LightweightDiagnostics` under `DiagnosticBase`.
- Move the runtime `call0` through `call5` function pointer typedefs and registration interfaces into `ApiClass`; reference them from `DiagnosticBase` if needed.
- Remove obsolete `override` specifiers from `addFunction()` through `addFunction5()` and `getIndexAndNumArgsForFunction()` in `ApiClass`.
- Replace diagnostic uses of `ApiClass::DiagnosticResult` with `DiagnosticBase::DiagnosticResult` and remove `ApiClass::addDiagnostic()`.
- Confirm the diagnostic prototype factory is obsolete, then remove its registration, storage and creation machinery, including `createDiagnosticPrototype()`.
- Audit runtime-object diagnostic registrations in `ScriptingGraphics.cpp`, `ScriptingApiContent.cpp`, `ScriptExpansion.cpp` and `ScriptModulationMatrix.cpp`. Determine which are dead and which still contribute to shadow parsing.
- Remove obsolete registrations and migrate relevant `DiagnosticBase` lambdas into `ApiDiagnostics.cpp`, including remaining Graphics state validations, property validations and callback validations.

## M3 - Exclude shadow parser infrastructure

### Implementation reflection

#### Discoveries

- JavascriptEvaluationParser.cpp also defines contextual autocomplete, so its provider override must be excluded with the parser. Other frontend leaks included property search and PopupIncludeEditor navigation.

#### Follow-ups

- FOLLOW_UPS.md records prototype paths, validator gaps, unsupported callable defaults and stale labels separately from the export work.

<!-- end implementation reflection -->

The spot check found that `HiseJavascriptEngine.cpp:749-875` guards `logDiagnostics()`, `logDiagnosticsOrThrow()` and `resolveTypeDefinitionInScopeTree()`, while `FunctionObject::invokeShadowParse()` calls them without a corresponding feature guard. A runtime `getShadowParser()` check cannot resolve references to declarations or definitions excluded at compile time.

The investigation also identified shadow machinery embedded in engine runtime classes and diagnostic implementation files included unconditionally. These findings were based on source inspection, not a compiler run.

- implemented: Guarded shadow parser infrastructure and diagnostic-only runtime state. Static checks passed; frontend compilation and runtime verification remain outstanding.


- accepted: Maintainer accepted M3 including the dependent IDE navigation and expression evaluation guards.

- Guard the entire `DiagnosticBase` hierarchy, including `DiagnosticResult`, `ShadowParseData`, `ShadowParserBase`, `currentShadowParser`, diagnostic storage and `performDiagnostic()`. Resolve existing partial `USE_BACKEND` guards and unguarded references such as `checkArgCount()`.
- Exclude `LightweightDiagnostics`, `LightweightDiagnostics::Factory` and `LightweightDiagnostics::ValidatorEvaluator` from disabled builds.
- Guard `RootObject::ObjectTypeMap`, its `TypeScope`, `ScopeStack`, `ScopedCallStack`, `ScopedLocationSetter` and associated shadow-only scope machinery. Check whether `ScopedStack` has shared runtime uses before excluding it.
- Separate shared runtime functionality from diagnostic-only implementation files. Audit the unconditional includes of `ApiValidator.cpp`, `LightweightParserHelpers.cpp`, `ValidatorEvaluator.cpp` and `ApiDiagnostics.cpp` in `hi_scripting_01.cpp` and guard diagnostic-only unity-build includes.
- Remove diagnostic-only state, allocations, inheritance, virtual methods and execution paths from `Scope`, `RootObject`, expression classes and function objects.
- Guard shadow-only declarations, definitions and call sites, including scope construction and accessors in `HiseJavascriptEngine.cpp:391-446`, `FunctionObject::invokeShadowParse()` in `JavascriptEngineCustom.cpp:5-73`, and `createShadowParseData()` and `shadowParseCallback()` in `JavascriptEngineAdditionalMethods.cpp:830` and `JavascriptEngineAdditionalMethods.cpp:848`.
- Preserve normal runtime error handling where diagnostics have replaced older implementations.
- Adapt public registration helpers in `ScriptingBaseObjects.h`, including `registerDiagnosticPrototype()` and `addCallbackDiagnostic()` where still needed. Provide no-op interfaces only where appropriate after the architectural cleanup.
- Extend the disabled-build macro pattern in `ScriptMacroDefinitions.h` to `PTR_API_METHOD_*_WITH_DIAGNOSTIC`, retaining actual method registration while eliminating diagnostic registration. Review `ADD_CALLBACK_DIAGNOSTIC`, `ADD_CALLBACK_DIAGNOSTIC_RAW` and `DIAGNOSTIC_MARK_DEPRECATED`.
- Remove obsolete `#if 0` blocks in affected code.

## M5 - Consolidate scripting debug guards and clean up callstacks

### Implementation reflection

#### Discoveries

- RootObject::attachCallstack() also assigns the processor ID to errors. Removing callstack collection must not remove that independent runtime behavior.
- ScriptingObject::reportScriptError() throws in the IDE, prints during command-line export, uses DBG in debug plugins and ignores the message in release plugins. Callers cannot assume termination, and message construction can survive a no-op logger.

<!-- end implementation reflection -->


## M6 - Replace the frontend JavascriptProcessor error provider with a dummy

### Implementation reflection

#### Discoveries

- UriErrorLogger is shared with SNEX and inherits UriLocation::Owner and AsyncUpdater. Replacing only the JavascriptProcessor member avoids changing shared infrastructure while a constructor-only dummy exposes remaining consumer dependencies at compile time.

#### Follow-ups

- Full UriBreakpoint exclusion was deferred because executor, thread runner and ownership interfaces couple it to the engine and shared SNEX tooling. The separate investigation is recorded in FOLLOW_UPS.md.

<!-- end implementation reflection -->


## M4 - Restore exported plugin compilation

### Implementation reflection

#### Discoveries

- The VST3 needed a project-owned SNEX callable factory definition even without SNEX objects. Emitting the fallback in Plugin.cpp keeps future generated registration independent of hi_frontend and the scriptnode factory.

<!-- end implementation reflection -->

- accepted: Maintainer confirmed the exported VST3 compiles and loads.

- The maintainer reported a successful backend build after M3. The first exported VST3 build failed on unavailable `SnexSession` and `WeakCallbackHolder::asyncCallstack` references. Recheck apparent inheritance errors after fixing those first errors.
- Limit edits to compile and link blockers. Use existing guards for IDE session ownership, backend switching and breakpoint-only state. Retain the runtime callable interfaces. Do not implement frontend SNOB loading.
- Iterate on maintainer-supplied export errors until clean. Keep existing flags and the real error provider for this baseline.

### Acceptance

- The maintainer confirms the exported VST3 compiles and links with `HISE_SHADOW_PARSER_ENABLED` disabled. Do not wait for M5 or M6 to establish this baseline.
