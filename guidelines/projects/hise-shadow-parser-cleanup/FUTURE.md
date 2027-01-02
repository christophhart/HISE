# Outstanding work - hise-shadow-parser-cleanup

### Initialization review

- The disposition of `#strict`, `#warn`, `#unsafe` and `Scripting::CallScopeWarnings` remains unresolved. Removing registration-time `RealtimeSafetyInfo::check()` can change strict-mode behavior because static reporting does not itself reject callback registration. The discussion did not explicitly settle whether equivalent rejection must be preserved.
- The existing roadmap reports ApiValidator removal, while the initial spot check reports an unconditional `ApiValidator.cpp` include in `hi_scripting_01.cpp`. Reconcile the remaining implementation and shared runtime dependencies before excluding that unit.

### Outstanding notes

Other outstanding items in `guidelines/development/SHADOW_PARSER_ROADMAP.md` remain outside this project's execution sequence: predefined objects, `RuntimeIdCheck` classification and standalone warning demotion, folding `DiagnosticResult::Classification` into `DiagnosticResult::ErrorCode`, line-number-specific autocomplete scoping, anonymous captures including `=>` and `Array.sort()` call sites, and reviewing DiagnosticIdeas for additional input.

## M1 - Remove legacy callscope analysis

- Remove the `CallScopeAnalyzer` optimization pass, its registration in `JavascriptEngineCustom.cpp:1995` and lazy analysis.
- Remove `RealtimeSafetyInfo`, `SafetyReport` and associated virtual methods, members and inheritance.
- Verify shadow parser coverage of the 11 legacy callback registration checks across Broadcaster, UserPresetHandler, Message, TransportHandler, ScriptMultipageDialog, MidiPlayer, FFT, GlobalCable and ComplexGroupManager, then remove those checks.
- Preserve structural `isRealtimeSafe()` checks and runtime audio-thread guards.
- Remove obsolete callscope metadata lookup infrastructure, including `ApiHelpers::getCallScope()` where unused.
- Decide whether to retire or migrate `#strict`, `#warn`, `#unsafe` and `Scripting::CallScopeWarnings` to the shadow parser. Resolve the implications for strict-mode callback registration rejection.
- Move `CallScope` and `StrictnessLevel` from `WeakCallbackHolder::CallableObject` in `ScriptingBaseObjects.h:268` into `DiagnosticBase`.

## M2 - Decouple runtime API classes from diagnostics

- Remove `DiagnosticBase` inheritance from `ApiClass`, making `ApiClass` and `DiagnosticBase` separate descendants of `ReferenceCountedObject`. Keep `LightweightDiagnostics` under `DiagnosticBase`.
- Move the runtime `call0` through `call5` function pointer typedefs and registration interfaces into `ApiClass`; reference them from `DiagnosticBase` if needed.
- Remove obsolete `override` specifiers from `addFunction()` through `addFunction5()` and `getIndexAndNumArgsForFunction()` in `ApiClass`.
- Replace diagnostic uses of `ApiClass::DiagnosticResult` with `DiagnosticBase::DiagnosticResult` and remove `ApiClass::addDiagnostic()`.
- Confirm the diagnostic prototype factory is obsolete, then remove its registration, storage and creation machinery, including `createDiagnosticPrototype()`.
- Audit runtime-object diagnostic registrations in `ScriptingGraphics.cpp`, `ScriptingApiContent.cpp`, `ScriptExpansion.cpp` and `ScriptModulationMatrix.cpp`. Determine which are dead and which still contribute to shadow parsing.
- Remove obsolete registrations and migrate relevant `DiagnosticBase` lambdas into `ApiDiagnostics.cpp`, including remaining Graphics state validations, property validations and callback validations.

## M3 - Exclude shadow parser infrastructure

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

## M4 - Compiler-driven cleanup and verification

- Have the user compile an exported plugin with shadow parsing disabled and supply the resulting compiler errors.
- Resolve errors iteratively by excluding dependent diagnostic functionality or restoring the appropriate runtime implementation. Repeat the export and correction cycle until clean.
- Verify normal backend compilation and shadow parser functionality with diagnostics enabled.
- Audit residual diagnostic bookkeeping that does not depend on excluded types, including ordinary `String`, `Array` and `bool` members, argument construction, allocations and execution paths.
- Check that public no-op helpers introduce no residual object-size or execution overhead.
- Verify runtime script error handling and audio-thread safety mechanisms in the resulting configurations.
- Update `guidelines/development/SHADOW_PARSER_ROADMAP.md` to reflect the cleanup actually completed.

### Acceptance

- An exported frontend plugin compiles successfully with `HISE_SHADOW_PARSER_ENABLED` disabled.
- The normal backend compiles with `HISE_SHADOW_PARSER_ENABLED` enabled and shadow parsing remains functional.
- Frontend builds contain no shadow parser runtime overhead, including independent diagnostic bookkeeping that root-type exclusion alone would not reveal.
- Runtime script errors, structural realtime safety checks and audio-thread guards continue to behave correctly.
