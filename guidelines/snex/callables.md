# HiseScript and SNEX callable boundary

Developer-internal. This describes the implemented subset, not the proposed named types or general FFI in
the [interop working spec](../development/HiseScriptSnex.md). Its one-argument creation example is historical.

## Binding order

During `onInit`, create the object with [Engine.createSnexObject](../../hi_scripting/scripting/api/ScriptingApi.cpp)
using both the filename and an instance ID. The backend resolves the file under Scripts and uses a sanitized
ID for the child location. Keep IDs distinct even for a shared file.

```javascript
// Example assumes Meter.h exposes a compatible one-argument function named observe.
const var meter = Engine.createSnexObject("Meter.h", "leftMeter");
meter.finalise();
const var observe = meter.createCallback("observe", 1);
```

[ScriptSnexObject](../../hi_scripting/scripting/api/ScriptingApiObjects.cpp) distinguishes two directions:

- To call into HiseScript from SNEX, register the needed runtime functions before `finalise()` using
  `bindCallback`, `bindApiMethod`, `bindObjectMethod` or `autolinkApiMethods`. Matching requires an exposed
  callable signature; the presence of a method in the scripting API alone is insufficient.
- To call SNEX from a HiseScript callback consumer, finalize once, then use `createCallback(id, arity)`.
  The wrapper holds a weak parent reference. It checks argument count and resolves a stale function index
  again by ID, rejecting a missing function or changed arity. Keep the parent alive.

## Values and lifetime

[Callable](../../hi_dsp_library/snex_basics/snex_Callable.h) has three argument slots, not a general object
marshalling layer. The [signature parser](../../hi_dsp_library/snex_basics/snex_Callable.cpp) distinguishes
scalar values from borrowed blocks. Do not infer event, arbitrary reference or complex return support.

| Crossing | Representation | Lifetime |
| --- | --- | --- |
| Buffer into a SNEX `dyn<float>` argument | Temporary view over the supplied samples | Synchronous call only |
| SNEX block into a bound callback | Borrowed `VariantBuffer` | Invalidated on exit from `Callable::callStatic` |
| `Buffer.createPooled(int)` from SNEX | Factory-owned block | Bound to the factory, not the call |

[SnexSession::getCallables](../../hi_snex/snex_public/snex_Session.cpp) excludes ordinary block and complex
returns. `bindApiMethod("Buffer.createPooled")` is a
[special registration](../../hi_scripting/scripting/ScriptProcessor.cpp),
not an exception for arbitrary user functions. The [factory](../../hi_tools/hi_tools/VariantBuffer.cpp)
requires a positive integer and retains the allocation. Allocate during preparation, never during rendering.
Do not carry borrowed views or raw addresses across owner replacement or assume recompilation preserves them.

## Consumer checks

Validate the actual payload, arity, dispatch thread and receiver lifetime, not just `isRealtimeSafe()`.
A scalar callback does not automatically accept an event or component object. In particular, the synchronous
MidiPlayer playback registration performs its explicit safety analysis under `USE_BACKEND`; the realtime
[ScriptBroadcaster](../../hi_scripting/scripting/api/ScriptBroadcaster.cpp) check depends on a successful
callable cast. Neither is evidence of universal frontend parity. Test binding, invocation and rebinding
separately. For instance and backend changes see [runtime ownership](runtime.md).
