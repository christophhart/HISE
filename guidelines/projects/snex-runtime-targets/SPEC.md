# Standing requirements - snex-runtime-targets

## Established requirements

### Prepare error handling
Do not use static thread-local state. Stop and discuss any apparent need for it with the maintainer. Native target wrappers catch `scriptnode::Error` and call `PrepareSpecs::reportError(type, expected, actual)` rather than unwinding through generated MIR frames. A supplied `PolyHandler` reports the first error to the scoped C++ prepare caller even when polyphony is disabled. A null `voiceIndex` means no reporting. Nested synchronous preparations restore the previous destination. Preparations sharing a handler must be serialized.

### Existing runtime target protocol
The protocol is defined in `hi_tools/hi_tools/runtime_target.h` and `hi_tools/hi_tools/runtime_target.cpp`. The host offers connections to a network; nodes do not request resources from the host. A host-owned `source_base` provides a service, a `connection` borrows a live source pointer and supplies registration, unregistration and bidirectional communication functions, and a node-owned `indexable_target` matches target type and integer resource hash.

- `GlobalCable`: `routing.global_cable` exchanges values and binary data bidirectionally.
- `GlobalModulator`: `core.global_mod`, `envelope.global_mod_gate` and `matrix_mod` consume modulation signals.
- `ExternalModulatorChain`: `core.pitch_mod`, `core.extra_mod` and `envelope.extra_mod_gate` consume processor-local modulation.
- `NeuralNetwork`: `math.neural` accesses a host-owned neural model.

### Resource selection and ownership
- `indexers::fix_hash<H>` selects a compile-time resource with mandatory connection; `indexers::dynamic` selects a resource at runtime; `indexers::none` selects no resource. The dynamic indexer is not an equivalent substitute for a mandatory fixed indexer.
- Preserve `ValueTreeBuilder` identifiers: cable ID hash for global cables, `1` for global modulation, `modulation::config::CustomOffset` for extra modulation, `modulation::config::PitchModulation` for pitch modulation and model ID hash for neural networks.
- Native library nodes retain responsibility for target and hash matching, registration and unregistration, sending and receiving values or data, mandatory connections, recursion protection and resource-specific state. SNEX does not implement `source_base`, `typed_target`, native inheritance hierarchies or a parallel resource management system.

### Native callback and source compatibility
Runtime target support belongs to the ordinary `OpaqueNode` interface, not a dedicated DLL export. The callback is optional and uses the existing C++ signature:

```cpp
void connectToRuntimeTarget(
    bool addConnection,
    const runtime_target::connection& c)
```

Preserve C++ source compatibility and equivalent semantics wherever possible. Internal implementations need not be identical. Prefer safe non-breaking native API simplifications, then narrowly scoped shared macros, then compile-time descriptors and specialized native registration. Avoid extending the SNEX language merely to expose C++ implementation machinery.

Forward connections explicitly to interested nodes, including arbitrarily nested nodes. Exclude a variadic `SN_RUNTIME_TARGETS(...)` forwarding macro, implicit member scanning and recursive runtime discovery.

### Opaque connection ABI
SNEX transports the actual native `runtime_target::connection` by const reference only, preserving its address and native ABI, including size and alignment where required. It must not construct, copy, inspect members or function pointers, or persist the connection. Do not reproduce the internal layout, virtual methods or function pointer machinery in SNEX.

### Instance and artifact isolation
A SNOB describes how to connect to a runtime target, not an actual connection. Compiled artifacts may contain target types, resource identifiers, connection configuration and compiled forwarding callbacks. They must not contain live source addresses, process-local host function pointers, HISE-owned object references or connection state inherited from another instance. Each loaded instance receives fresh host connections. Existing SNOB validation against unbound process-local dependencies must remain intact.

### Lifecycle invariants
Reference ordering: create candidate instance, disconnect previous instance, connect new runtime targets, supply external data, prepare, process, disconnect, destroy.

- Required fixed connections precede preparation. Nodes must already be initialized when registration can deliver values.
- Explicitly disconnect before replacing a source with another source using the same hash.
- Recompilation and replacement must not leave stale subscribers. Failed replacement must not leave invalid connections.
- Sources outlive connected consumers. Independent instances never share connection state.
- Connection and disconnection are lifecycle operations, not audio processing operations.

### Standalone boundaries
Standalone simulation supplies modulation data rather than implementing modulation behaviour. Native nodes interpret the signals. Use `HISE_CONTROL_RATE_DOWNSAMPLING_FACTOR` directly for control-rate conversion; it defaults to `HISE_EVENT_RASTER`.

Neural network emulation is excluded from `snex_compiler`. The generic architecture accommodates neural targets, but model access, cloning and inference remain HISE-side responsibilities. Standalone RTNeural support is not required.

### Shared indexer declaration
Use `SN_RUNTIME_TARGET(hash)` as the agreed public spelling for a fixed indexer in handwritten and generated template declarations. It leaves parameter classes and container nesting unchanged. The C++ definition and usage are:

```cpp
#define SN_RUNTIME_TARGET(hash) \
    runtime_target::indexers::fix_hash<hash>

using VolumeCable = routing::global_cable<
    SN_RUNTIME_TARGET(123456),
    parameter::empty>;

using CutoffCable = routing::global_cable<
    SN_RUNTIME_TARGET(789012),
    parameter::plain<math::mul<1>, 0>>;
```

`SN_GLOBAL_CABLE(hash)` may remain a convenience for simple cables, but its hardcoded `parameter::empty` prevents general use.

## Proposed requirements (not approved)

### M3 - Native parameter dispatch (design direction, not yet executable proof)

- Preserve synchronous global cable delivery. Use an internal `parameter::snex` adapter for the native cable, not as the authored parameter type. Keep the actual SNEX parameter chain and its `connect<0>()` binding. The adapter can share `FunctionCollection::ParameterCall` dispatch with native node setters: explicit receiver or raw `void(double)` according to the live binding. This is not a generic runtime target ABI. Native modulation consumers keep `SignalSource` and expose modulation through their existing processing interfaces.
- At transformation time, identify marked parameter callers by placement in the resolved network. Generate an internal root callable per nonempty cable placement that invokes the SNEX parameter's `call(value)` via its cable path. Do not rediscover the destination, deduplicate by type or hash, require a cable count macro, or publish these as network parameters. This does not replace explicit `connectToRuntimeTarget` forwarding.
- Pair each callable with its own live adapter after construction and before registration can deliver a value. Keep the binding valid through disconnection, then invalidate it before releasing instance storage or code. Never serialize live bindings. Verify the same safety checks as public setters, including reentrancy and realtime safety.

### Native specialization strategy
A possible SNEX expansion is a registered compile-time hash descriptor. The enclosing registration would extract the hash and initialize a shared native implementation with an internal stored-hash indexer, avoiding arbitrary uncompiled native specializations. The representation and storage strategy remain undecided.

```cpp
struct stored_hash
{
    static constexpr bool mustBeConnected()
    {
        return true;
    }

    int getIndex() const
    {
        return currentHash;
    }

    int currentHash = -1;
};
```

### Explicit forwarding and metadata
Handwritten SNEX would implement the callback directly. Generated SNEX would reuse `ValueTreeBuilder` rather than introduce separate discovery. The headless metadata catalogue would expose equivalents of `PropertyIds::IsFixRuntimeTarget` and `PropertyIds::IsDynamicRuntimeTarget` independently of HISE node registration.

```cpp
void connectToRuntimeTarget(
    bool addConnection,
    const runtime_target::connection& c)
{
    auto& volume = this->get<0>();
    auto& cutoff = this->get<1>().get<2>();
    auto& pitch = this->get<2>().get<0>();

    volume.connectToRuntimeTarget(addConnection, c);
    cutoff.connectToRuntimeTarget(addConnection, c);
    pitch.connectToRuntimeTarget(addConnection, c);
}
```

## Approved standalone simulation contract (M5 and M6)

Extend `AudioCallbackSimulator` with lightweight synthetic providers, not HISE resource managers or dependencies on `hi_core` or `hi_scripting`. Provider declarations live under one optional `RuntimeTargets` object. All members are optional. Events remain separate root arrays.

```javascript
var RuntimeTargets = {
    GlobalCables: { Volume: 0.5 },
    GlobalModulators: [{ index: 0, signal: Signal.mod(Signal.sine(48000, 2, 0.5, 0, 48000)) }],
    ExtraModulators: [{ index: 0, signal: Signal.mod(myExtraMod) }],
    PitchModulation: Signal.mod(myPitchMod)
};
var GlobalCableEvents = [{ ID: "Volume", Timestamp: 4096, Value: 0.8 }];
```

### M5 - Global cables

- Create one provider per string ID in `RuntimeTargets.GlobalCables` or root `GlobalCableEvents`. Use the compiled cable ID hash. Dictionary values initialize providers, including send-only cables. Event-only IDs start at zero.
- Register before prepare and deliver the current value synchronously. A timestamp-zero event is not an initial value. Broadcast scheduled values and native send-back synchronously to subscribers; preserve native feedback suppression. Disconnect before destruction, including failures.
- Reuse the existing absolute sample scheduler, raster alignment and splitting. At a shared tick apply ParameterEvents, GlobalCableEvents, then HiseEvents, stable within each group. Send-back is never queued.

### M6 - Time-variant modulation only

- `GlobalModulators` and `ExtraModulators` are arrays of `{ index, signal }` slots. `PitchModulation` is a single signal. Supply native `modulation::SignalSource` using the existing target types and hashes. Native nodes own interpretation and interpolation.
- `Signal.mod(input)` samples the host timeline at positions `i * N / F`, starting at zero, with N = `HISE_CONTROL_RATE_DOWNSAMPLING_FACTOR` and F = CLI oversampling factor (default 1). Interpolate fractional positions linearly and hold the final input sample at the right edge. Direct control-rate buffers are equally valid, without implicit resampling. Require exactly `ceil(TestSignal length * F / N)` samples per buffer before rendering, including partial intervals and short renders. The provider rate is `hostSampleRate * F / N`.
- Use `SourceType::TimeVariant` only. No scalar constants, voice-start values, voice management, retriggering or envelope resets. Preserve absolute control-rate phase across variable blocks and event subdivisions. Verify direct and converted buffers, invalid lengths and partial intervals.

## Refinements - Contract updates

- M1: Register `runtime_target::connection` as a built-in alongside `ExternalData`. The protocol needs no separate include. Keep callback recognition (M2) and `SN_RUNTIME_TARGET(hash)` (M3) independent of optional consumer libraries. Consumer nodes stay in their respective libraries.

- M1: Enforce borrowed native connections with a reusable opt-in referenceOnly property. Allow only const-reference parameters and direct forwarding, excluding local aliases. This narrows the existing const-reference rule and rules out connection-specific compiler checks. M1 verifies misuse rejection and Interpreter/MIR pointer identity; M2 verifies complete callback dispatch and SNOB reload.

- M4: A breaking SNOB version bump is permitted if required for a clean implementation.

- M7: Cover interactive graph sessions, project SNOB placements and hardcoded SNOB modules. Exclude the legacy core.snex_node Workbench path.

- M7: The shared native cable provider must synchronously replay lastValue to each newly registered C++ or SNEX receiver before binary data. Duplicate registrations receive nothing. This supersedes adapter-only initial numeric delivery.

- M7: Fail closed on replacement compilation, SNOB loading or preparation failure. Report immediately, disconnect previous and candidate instances and stop affected network processing until a valid replacement is supplied. This supersedes retaining or restoring the previous working instance.

- M7: Treat Interpreter/MIR switching as a lifecycle transition under voice suspension. Disconnect the old backend before switching, refresh callables, rebind parameters, reconnect runtime targets and prepare before resuming. Inactive backends must retain no subscriptions. This supersedes switching before disconnection.
