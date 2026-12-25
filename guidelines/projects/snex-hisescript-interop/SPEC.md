# Standing requirements - snex-hisescript-interop

## Established requirements

### Ownership and dispatch
- This project owns the callable boundary in both directions. Establish safety per consumer and target before expanding coverage or advertising support. Registration, callable dispatch, layout parity and realtime suitability are distinct claims. Real host and frontend verification stays with the maintainer.
- Paths under `api/` are relative to `hi_scripting/scripting/`. During `onInit`, `Engine.createSnexObject(fileName, instanceId)` creates a `ScriptSnexObject` through the processor's factory (`api/ScriptingApi.cpp`, `api/ScriptingApiObjects.cpp`). Both arguments are required. Shared source documents must not share mutable instance state. Active host receivers must not be shared or retained by a cache.
- For SNEX calls into HiseScript, register runtime bindings before `finalise()` using `bindCallback`, `bindApiMethod`, `bindObjectMethod` or `autolinkApiMethods` as appropriate. `ADD_CALLABLE_SIGNATURE` is a runtime ABI opt-in, not `ADD_API_METHOD` or a diagnostic annotation.
- For HiseScript consumers of SNEX functions, use `createCallback(id, expectedArity)` after finalization. `CallbackWrapper::call` checks its weak parent, argument count and stale index, resolving by ID again and rejecting missing or changed-arity functions. `isRealtimeSafe()` alone cannot certify a receiver.
- Preserve the distinction between IDE session and native factory dispatch. Do not introduce a compiler dependency into a frontend for parity.

### ABI and lifetime
- `hi_dsp_library/snex_basics/snex_Callable.{h,cpp}` limits arguments to three. Use numeric scalars, integer representations for boolean signatures and supported borrowed float blocks only. Never hide four event arguments in an allocation. `hi_snex/snex_public/snex_Session.cpp::getCallables` filters exposed functions and converts buffers.
- No general strings, JSON, arrays, events, API objects, arbitrary pointer transfers or ordinary block returns, including `dyn<float>` / `span`. Layout compatibility does not authorize pointer-bearing types or general references.
- Pin the incoming `VariantBuffer` only for synchronous dispatch. The outgoing single-channel `Block` uses a preallocated `VariantBuffer` invalidated on exit from `Callable::callStatic`. Neither side may retain borrowed samples or dereference views after owner teardown.
- `Buffer.createPooled(int)` is explicitly non-realtime in `hi_scripting/scripting/ScriptProcessor.cpp`; use `bindApiMethod("Buffer.createPooled")` through its special adapter, not a general `ApiClass`. `hi_tools/hi_tools/VariantBuffer.cpp` requires a positive size and retains the allocation in the factory. Allocate during preparation only.
- Preserve thread and callback-context restrictions even when initialization-time calls are allowed. Synchronous rendering safety must account for allocation, locks, I/O, string conversion, heavy operations and error paths.

### Exclusions and compatibility
- Exclude settings, file/network, logging, background and project management, including scalar-looking getters on `Settings`, `File`, `Download`, `Server`, `Console`, `BackgroundTask`, `Builder`, `NKSManager`, `Expansion` and `UserPresetHandler`. Keep panels, drawing, web views, layout and GUI timers on the message thread.
- Exclude `DspNetwork` graph construction, factories and complex processing, including `ScriptFFT` / `ScriptNeuralNetwork` processing methods. Callback payloads are a separate question. Tables, slider packs, waveforms and file data remain under `ExternalData` ownership for read-only access and display-index messages, not script data-management bindings.
- Historical observations only, not implementation or acceptance gates: packed `FixLayoutObject` lacks double and native alignment. The existing contextual spelling `reg type = 90; type = 10;` matters for compatibility. No implicit Console rule follows. `UriBreakpoint::Owner` ancestry alone does not establish a live invocation, synchronous frames, interpreter reentry or cross-language stepping.
- Legacy node editor retirement is independent. Do not wait for a `SnexSource` session cutover or delete shared network builders. Obsolete `ValueTreeBuilder` network-JIT execution is distinct from shared `wrap`, `container` and `parameter` registrations.

## Proposed requirements (not approved)

### Project-level document relationships to register after initialization
- `maintains` [guidelines/snex/callables.md](../../snex/callables.md) for verified bindings, consumer restrictions and ownership changes.
- `references` [guidelines/snex/runtime.md](../../snex/runtime.md) for instance and backend changes.
- `references` [guidelines/development/HiseScriptSnex.md](../../development/HiseScriptSnex.md) for design rationale only, not current API availability.
- `references` [guidelines/development/threading-system.md](../../development/threading-system.md) for realtime and teardown constraints.
