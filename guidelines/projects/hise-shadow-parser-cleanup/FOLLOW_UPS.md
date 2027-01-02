# Cleanup observations for follow-up

These are inspection findings, not new requirements for plugin export. Paths below are relative to the repository root unless noted.

## Production stubs and prototype code

- `hi_scripting/scripting/engine/LightweightParserHelpers.cpp`, `FileFetcher`: the disabled `USE_JSON_FOR_VALIDATORS` path reads hard-coded developer paths on Windows and macOS. Decide whether to remove this prototype or make it a supported development tool.
- `hi_scripting/scripting/api/ApiDiagnostics.cpp`, `ScriptBroadcaster::Diagnostics`, and `hi_scripting/scripting/engine/ValidatorEvaluator.cpp`, `performStringValidation()` and `evaluate()`: explicit unimplemented error paths remain. Check generated metadata against handled categories before deciding which are genuine unsupported checks rather than defensive fallbacks.
- `hi_scripting/scripting/api/ScriptingBaseObjects.h`, `WeakCallbackHolder::CallableObject`: default `createCallable()` throws an unimplemented conversion error; default `getReturnType()` asserts. Audit concrete subclasses for reachable fallbacks rather than treating every subclass as convertible.
- `hi_scripting/scripting/api/ScriptingApi.cpp`, `TransportHandler::setOnBypass()`: constructs a callback labelled `onGridChange`. Check diagnostic and profiling labels.
- `hi_scripting/scripting/engine/JavascriptEngineAdditionalMethods.cpp`, `HiseSpecialData::shadowParseCallback()`: callback argument placeholders are all `var(1)`. Check whether typed callback data should replace them.

## Deferred breakpoint investigation

- Investigate full frontend exclusion of `UriBreakpoint` separately. Trace `JavascriptProcessor` ownership, `HiseJavascriptEngine` executor, `JavascriptThreadPool` thread runner and shared SNEX consumers before changing inheritance. Preserve URI resolution and runtime error locations.

## Coverage and cleanup

- `hi_scripting/scripting/api/ApiDiagnostics.cpp`: move the UserPresetHandler and ScriptMultipageDialog callback overrides to generated metadata if supported. Check the dialog's generic two-argument signature and Broadcaster listeners when realtime mode changes after registration.
- `hi_scripting/scripting/api/XmlApi.cpp`: the old runtime Graphics registrations were not consumed. Embedded `GraphicsCheck` metadata covers `fillRect` and both aligned text calls; `drawMultiLineText` has a point check, not colour/font checks. No `GraphicsCheck` was found for `drawRect`, `drawRoundedRectangle`, `fillRoundedRectangle`, `drawEllipse`, `fillEllipse` or `drawTriangle`. Review desired coverage in the generator rather than editing the binary array.
- `hi_scripting/scripting/engine/JavascriptEngineExpressions.cpp`, `FunctionObject::parameterLocations`: populated by the parser but no reader found. `HiseJavascriptEngine.h`, `OptimizationPass::processChildrenBeforeSiblings()`: no callers found. Confirm whether these are still intended extension points.

- `hi_scripting/scripting/api/ScriptingApiObjects.cpp`, `ScriptingObjects::ScriptBuffer::ScriptBuffer(ProcessorWithScriptingContent*, int)`: the backend constructor only asserts after constructing its base. Check reachability and whether this overload should be deleted or implemented. Do not assume it creates a buffer in release builds.
- `hi_scripting/scripting/engine/JavascriptEngineStatements.cpp`, `ScopedSuppress`: after removal of the AST warning pass the syntax is retained for compatibility. Check whether existing scripts still need it before removing the parser branch.
- `hi_snex/development_plans/SNEX_CALLABLE_SIGNATURE_INVENTORY.md` and `guidelines/projects/snex-hisescript-interop/FUTURE.md`: the callback audit describes the old `RealtimeSafetyInfo` path. Recheck the GlobalCable and MidiPlayer rows when that audit resumes.
