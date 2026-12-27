# SNEX Runtime Targets

Integrate SNEX with the existing scriptnode runtime target system so that handwritten and generated SNEX networks can connect to HISE-owned resources using the same contract as compiled C++ networks.

## Motivation

Runtime targets are a fundamental part of scriptnode's integration with HISE. They allow nodes to interact with resources whose ownership and lifetime are managed outside the DSP network.

As SNEX becomes a non-interpreted backend for scriptnode, it needs to support these connections without introducing a parallel resource management system or requiring knowledge of HISE internals.

The existing DLL architecture already provides most of the necessary decoupling. SNEX should become another implementation of that native node contract.

## Existing runtime target system

The core protocol is defined in `hi_tools/hi_tools/runtime_target.h` and `runtime_target.cpp`.

| Component | Responsibility |
|---|---|
| `source_base` | Host-owned resource providing a service. |
| `connection` | Describes how to connect to and communicate with a source. |
| `indexable_target` | Node-owned endpoint that accepts matching connections. |

The host offers connections to a network rather than requiring nodes to request resources from the host. Each interested node matches incoming connections using a target type and an integer resource hash.

```text
HISE-owned resources
    |
    +-- Global cable
    +-- Global modulator
    +-- External modulation chain
    +-- Neural network
    |
    v
connectToRuntimeTarget()
    |
    v
Matching native library nodes
```

The connection borrows a live source pointer and provides functions for registration, unregistration and bidirectional communication.

### Existing consumers

| Target | Consumers | Data contract |
|---|---|---|
| `GlobalCable` | `routing.global_cable` | Bidirectional values and binary data |
| `GlobalModulator` | `core.global_mod`, `envelope.global_mod_gate`, `matrix_mod` | Modulation signal provider |
| `ExternalModulatorChain` | `core.pitch_mod`, `core.extra_mod`, `envelope.extra_mod_gate` | Processor-local modulation provider |
| `NeuralNetwork` | `math.neural` | Access to a host-owned neural model |

A `Macro` target enum entry also exists, but no active consumer has been identified.

### Resource selection

The existing indexer policies distinguish three connection strategies:

| Indexer | Semantics |
|---|---|
| `indexers::fix_hash<H>` | Compile-time resource selection with mandatory connection |
| `indexers::dynamic` | Runtime-selectable resource |
| `indexers::none` | No resource selected |

`ValueTreeBuilder` already resolves the appropriate resource identifiers.

| Resource | Identifier |
|---|---|
| Global cable | Cable ID hash |
| Global modulation | `1` |
| Extra modulation | `modulation::config::CustomOffset` |
| Pitch modulation | `modulation::config::PitchModulation` |
| Neural network | Model ID hash |

These identifiers and their existing semantics should be reused.

## DLL architecture as precedent

Runtime target support does not require a dedicated DLL export. It is part of the ordinary `OpaqueNode` interface.

```text
HISE
  |
  v
OpaqueNode::connectToRuntimeTarget()
  |
  v
wrap::node
  |
  v
Generated network callback
  |
  v
Native library nodes
```

The C++ generator identifies interested nodes through `IsFixRuntimeTarget` and `IsDynamicRuntimeTarget`, then generates explicit forwarding calls.

`OpaqueNode` conditionally binds the callback when the concrete node provides it.

The SNEX-backed implementation currently leaves this callback unbound:

```cpp
connectRuntimeFunc = nullptr;
```

The missing integration is therefore primarily in SNEX callback discovery, forwarding, native registration and instance lifecycle management.

## Architectural decisions

### Preserve C++ source compatibility

SNEX should remain a subset of C++ wherever possible. Supported declarations should remain valid C++ with equivalent semantics.

This does not require identical internal implementations.

Prefer, in order of suitability:

- Safe, non-breaking simplifications of the native C++ API.
- Narrowly scoped macros that provide equivalent declarations in both languages.
- Compile-time descriptors and specialized native registration behaviour.

Avoid extending the SNEX language merely to reproduce C++ implementation machinery that authored SNEX never needs to access.

Existing macros such as `SNEX_NODE()` and `SNEX_ANALYSER_NODE()` establish a precedent for this approach.

### Abstract the indexer with `SN_RUNTIME_TARGET`

Introduce a shared macro that can participate in ordinary template declarations.

The C++ definition is:

```cpp
#define SN_RUNTIME_TARGET(hash) \
    runtime_target::indexers::fix_hash<hash>
```

Example declarations:

```cpp
using VolumeCable = routing::global_cable<
    SN_RUNTIME_TARGET(123456),
    parameter::empty>;

using CutoffCable = routing::global_cable<
    SN_RUNTIME_TARGET(789012),
    parameter::plain<math::mul<1>, 0>>;
```

In SNEX, the macro can expand to a compile-time representation understood by the native registration layer.

The macro abstracts only the indexer. Parameter classes, container nesting and surrounding template declarations remain unaffected.

The existing `SN_GLOBAL_CABLE(hash)` macro can remain a convenience for simple cables, but its hardcoded `parameter::empty` makes it insufficient as the general solution.

### Explicit connection forwarding

Use the existing C++ callback signature:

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

Handwritten SNEX implements this callback directly. Generated SNEX should reuse the existing `ValueTreeBuilder` forwarding logic.

Explicit forwarding supports arbitrary container nesting and keeps the generated source inspectable.

A variadic `SN_RUNTIME_TARGETS(...)` forwarding macro, implicit member scanning and recursive runtime discovery are deliberately excluded.

### Opaque native connection type

Register `runtime_target::connection` as an opaque native complex type with the same ABI as its C++ counterpart.

SNEX only transports a reference to the actual connection object.

```text
Native runtime_target::connection
              |
              | const reference
              v
SNEX connectToRuntimeTarget()
              |
              | same address
              v
Native library node
              |
              v
Existing indexable_target implementation
```

| Operation | Supported |
|---|---|
| Receive as const reference | Yes |
| Forward as const reference | Yes |
| Construct | No |
| Copy | No |
| Access members | No |
| Inspect function pointers | No |
| Store persistently | No |

The registration must preserve native size and alignment where required by the type system.

There is no need to reproduce the connection's internal layout, virtual methods or function pointer machinery in SNEX.

This follows the architectural precedent of `ExternalData`, with an even narrower public interface.

### Reuse native implementations

The native library nodes remain responsible for:

- Matching target types and resource hashes.
- Registering and unregistering consumers.
- Receiving and sending values or data.
- Enforcing mandatory connection semantics.
- Handling recursion protection.
- Managing native resource-specific state.

SNEX does not implement `source_base`, `typed_target`, native inheritance hierarchies or resource management.

### Instance-local connections

A runtime connection belongs to a live network instance, never to the reusable compiled program.

**A SNOB describes how to connect to a runtime target, not an actual connection.**

A compiled artifact may contain:

- Target types and resource identifiers.
- Connection configuration.
- Compiled forwarding callbacks.

It must not contain:

- Live source addresses.
- Process-local host function pointers.
- References to HISE-owned objects.
- Connection state inherited from another instance.

Each loaded instance receives fresh connections from its host. Existing SNOB validation against unbound process-local dependencies must remain intact.

## SNEX integration

The intended callback path is:

```text
HISE or standalone simulator
           |
           v
       OpaqueNode
           |
           v
  SnexCallableObjectNode
           |
           v
    FunctionCollection
           |
           +-- Interpreter
           +-- MIR
           +-- Reloaded SNOB
           |
           v
  connectToRuntimeTarget()
           |
           v
  Native library nodes
```

The callback is optional, following the existing native node convention.

The current implementation lacks runtime target support across several layers:

| Layer | Missing capability |
|---|---|
| Type registration | Opaque connection type |
| Callback discovery | `connectToRuntimeTarget` recognition |
| `FunctionCollection` | Callback slot |
| Interpreter | Callback binding |
| MIR | Callback binding |
| SNOB | Callback discovery after loading |
| `wrap::node` | SNEX forwarding |
| `OpaqueNode` | Callable runtime target dispatch |
| Native library | Registration of relevant consumers |
| Network generator | Runtime target support in SNEX output |

The existing `setExternalData` callback infrastructure provides a useful implementation reference.

## Native template registration

### The specialization problem

C++ can instantiate an arbitrary native specialization such as:

```cpp
routing::global_cable<
    runtime_target::indexers::fix_hash<123456>,
    parameter::empty>
```

SNEX cannot instantiate previously uncompiled native C++ specializations for every possible resource hash.

However, the indexer itself only communicates two pieces of information:

- The integer resource hash.
- Whether a connection is mandatory.

SNEX does not need general-purpose C++ template instantiation to represent this information.

### Possible implementation

The SNEX expansion of `SN_RUNTIME_TARGET(hash)` could produce a registered compile-time descriptor containing the integer hash.

The enclosing native node registration extracts that constant and initializes a shared native implementation with an internal stored-hash indexer.

Conceptually:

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

```text
SN_RUNTIME_TARGET(123456)
          |
          v
Compile-time hash descriptor
          |
          v
Native instance initialization
          |
          v
stored_hash { 123456 }
          |
          v
Existing indexable_target
```

Different logical template declarations can share the same precompiled native implementation while retaining distinct resource identities.

The existing dynamic indexer is not a direct substitute because it does not preserve mandatory connection semantics.

The precise descriptor representation and native storage strategy remain open.

## Metadata-driven code generation

`ValueTreeBuilder` already understands runtime target classification, resource hash resolution, nested node access paths and explicit callback generation.

SNEX generation should reuse this knowledge rather than introduce a separate discovery mechanism.

The headless metadata catalogue must expose equivalents of:

```cpp
PropertyIds::IsFixRuntimeTarget
PropertyIds::IsDynamicRuntimeTarget
```

This allows generated SNEX networks to support runtime targets without depending on HISE's node registration machinery.

The relationship with `snex-scriptnode-metadata#C4.1` needs clarification because runtime target classification may be needed before the broader headless metadata work is available.

## Standalone simulation

`snex_compiler` already includes `hi_tools`, `hi_dsp_library` and `hi_snex`. The runtime target protocol does not inherently require `hi_core` or `hi_scripting`.

The existing `AudioCallbackSimulator` provides preparation, polyphonic context, MIDI events, external data, parameter automation and scenario execution.

Runtime target simulation should extend this infrastructure with lightweight synthetic providers rather than reproduce HISE's resource managers.

### Global cables

A synthetic cable provider can implement the existing `source_base` contract with:

- A cable ID hash.
- A connected target list.
- A current value.
- Value broadcasting.
- Send-back handling.

Optional extensions include binary payloads, automation and outgoing value capture.

This supports testing bidirectional communication, recursion protection, fan-out and disconnection without running HISE.

### Signal-based modulation

The simulator should supply modulation data, not simulate modulation behaviour.

Existing test signals can serve as modulation sources without implementing LFOs, envelopes or modulation chains.

Illustrative configuration:

```javascript
var RuntimeTargets =
{
    GlobalModulators:
    [
        {
            index: 0,
            signal: Signal.sine(48000, 0.9, 0.8, 0, 48000)
        }
    ],

    ExtraModulators:
    [
        {
            index: 0,
            signal: Signal.fromArray(myCustomEnvelope)
        }
    ]
};
```

The configuration syntax is provisional.

```text
Audio-rate test signal
          |
          v
Control-rate downsampling
          |
          v
Successive control-rate buffers
          |
          v
modulation::SignalSource
          |
          v
Native modulation node
```

The control rate is:

```text
sampleRate / HISE_CONTROL_RATE_DOWNSAMPLING_FACTOR
```

This macro defaults to `HISE_EVENT_RASTER` and should be used directly.

A simple initial implementation could select every Nth sample on the absolute signal timeline. Buffer positions must remain aligned with audio processing across variable block sizes and event subdivisions.

The native modulation node remains responsible for interpreting and applying the supplied signal.

Global modulation and external modulation chains can share this synthetic provider infrastructure with different target hashes and slot configurations.

### Neural networks

Neural network emulation is explicitly excluded from `snex_compiler`.

The generic connection architecture should accommodate neural network targets, but actual model access, cloning and inference remain HISE-side concerns.

There is no requirement to enable RTNeural in the standalone compiler.

## Connection lifecycle

The existing hardcoded module lifecycle provides the reference ordering:

```text
Create candidate instance
          |
Disconnect previous instance
          |
Connect new runtime targets
          |
Supply external data
          |
Prepare
          |
Process
          |
Disconnect
          |
Destroy
```

The following invariants apply:

- Fixed targets must receive their required connections before preparation.
- A provider may deliver values during registration, so the receiving node must already be initialized.
- Replacing a source with another source using the same hash requires explicit disconnection first.
- Recompilation and replacement must not leave stale subscribers.
- Failed replacement must not leave invalid connections.
- Sources must outlive their connected consumers.
- Independent instances must not share connection state.
- Connection and disconnection are lifecycle operations, not audio processing operations.

## Verification scope

Runtime target integration has significant implications for HISE deployment and should be understood before the SNEX prototype review and experimental guard retirement (`R`).

A representative architectural proof would cover:

- A handwritten SNEX network containing a global cable.
- An equivalent generated network with nested target nodes.
- A synthetic cable provider in `snex_compiler`.
- Interpreter, MIR and reloaded SNOB execution.
- A real HISE connection with clean replacement and teardown.
- A minimal signal-based modulation provider.

Existing XML/DSL conversion infrastructure can supply equivalent network fixtures, while offline replay can verify behavioural equivalence.

Comprehensive modulation coverage, polyphonic lifecycle behaviour and real neural network integration are possible extensions beyond this architectural proof.

## Open questions

- What should `SN_RUNTIME_TARGET(hash)` expand to in SNEX?
- Can the existing template registration machinery extract the hash without additional compiler functionality?
- Can a shared native stored-hash indexer preserve all fixed-indexer semantics?
- How should a native global cable dispatch incoming values into a SNEX-owned parameter chain?
- Can the registered connection type enforce reference-only usage across all execution backends?
- Can pointer identity be preserved throughout the complete callback path?
- Can SNOB discover the callback through existing callable metadata without an artifact format change?
- How should failed instance replacement preserve or restore existing connections?
- What subset of headless runtime target metadata is required independently of C4.1?
- How should modulation fixtures represent per-event values, polyphonic voice state and envelope resets?

## Implementation references

| Area | Source |
|---|---|
| Runtime target protocol | `hi_tools/hi_tools/runtime_target.h` |
| Runtime target implementation | `hi_tools/hi_tools/runtime_target.cpp` |
| Global cable and existing macro | `hi_dsp_library/dsp_nodes/RoutingNodes.h` |
| Modulation signal provider | `hi_dsp_library/node_api/helpers/modulation.h` |
| Neural network consumer | `hi_dsp_library/dsp_nodes/MathNodes.h` |
| Native callback binding | `hi_dsp_library/node_api/nodes/OpaqueNode.h` |
| SNEX opaque node integration | `hi_dsp_library/node_api/nodes/OpaqueNode.cpp` |
| Network generation | `hi_snex/snex_cpp_builder/snex_jit_ValueTreeBuilder.cpp` |
| SNEX macro definitions | `hi_snex/snex_public/snex_jit_GlobalScope.cpp` |
| External type registration | `hi_snex/snex_library/snex_ExternalObjects.cpp` |
| Template argument extraction | `hi_snex/snex_library/snex_jit_ParameterTypeLibrary.cpp` |
| Callable infrastructure | `hi_dsp_library/snex_basics/snex_Callable.h` |
| Standalone simulation | `hi_snex/snex_cli/snex_CommandLineRunner.cpp` |
| Host resource enumeration | `hi_core/hi_core/MainController.cpp` |
| Host connection lifecycle | `hi_core/hi_modules/hardcoded/HardcodedModuleBase.cpp` |
