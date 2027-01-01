# SNEX compilation and instance lifetime

Developer-internal. Use this to decide who owns code, state and callbacks. For commands and scenario file
syntax use the [compiler guide](../../tools/snex_compiler/README.md).

## Pick the execution path

| Input | What executes | What to keep distinct |
| --- | --- | --- |
| Source in a dual-backend session | MIR JIT or interpreter | Two execution engines, one set of roots |
| SNOB v10 | Locally compiled prepared source | Shared artifact bytes, separate runtime objects |
| Native C++ export | Generated factory and compiled adapter | Adapter owns instance state |
| Graph authoring | A linked network, optionally interpreted | Not proof of generated whole-network DSP |

A [SNOB](snob-format.md) needs no original source files at runtime, but it is not portable MIR or a machine
code cache. A [graph](graph-pipeline.md) can contain individually compiled nodes without being one compiled
network. Legacy `SnexSource` nodes still load SNEX source through the workbench path; do not assume every
live node is a `SnexSession` or that it has a corresponding artifact.

## From source to a callable

1. [SnexSession](../../hi_snex/snex_public/snex_Session.cpp) obtains content from its provider. Keep the
   source URI separate from the instance identity. Two objects can share a document without sharing DSP
   state, paused execution or breakpoint ownership.
2. `compile` sets the creation context, scans includes and registers libraries for the channel capacity.
   The include scan captures export source before SNEX-only transformers inject root callbacks. Do not copy
   those generated entry points into a native class.
3. [Compiler::compileJitAndInterpreter](../../hi_snex/snex_public/snex_jit_JitCompiler.cpp) prepares source,
   builds a location map, compiles the AST with deferred native roots and lowers it to MIR. The interpreter
   borrows root addresses and retains the owning MIR collection. Native roots are initialized once for the
   pair. This ownership rule is specific to the paired path.
4. On success the session refreshes callables and notifies listeners. `setUseInterpreter` refreshes bindings
   and breakpoint checks; it does not reconstruct the processor. Rebinding and recompilation differ: before
   replacing live state, wake paused execution and use the host's suspension path. Do not retain function
   pointers into a replaced collection. A diagnostics snapshot is not the executing debugger's state.

### Calling a generated entry point

Typed MIR functions receive a hidden `_instance_` before any member `_this_` and source arguments.
The pointer addresses the aligned root block owned by this instance, even for an empty layout.
Generated callers forward it unchanged, including when a base adjustment changes `_this_`. Return blocks
are result operands, not source arguments. Native imports, untyped MIR and the interpreter retain their
existing conventions. Neither SNOB v10 metadata nor the public argument list includes the token.

Keep the code and receiver together. JIT `FunctionData` binds the token as `object`. Both overloads of
[Runtime::findFunction](../../hi_snex/snex_snob/SnobRuntime.h) return a borrowed `BoundFunction`:

```cpp
if (auto entry = runtime.findFunction("test", "int(int)"))
{
	const int result = entry.call<int>(12);
	// Use result while the runtime is live.
}
```

The caller must match the public signature. A successful reload or runtime destruction invalidates
previous bindings. Do not retain the code address alone, including for parameter and cable delivery.

A scalar local or by-value parameter passed by reference must retain its identity across calls, loop
iterations and skipped branches. MIR takes the address of the variable, not a fresh copy at the call
site. After an `int&` call the caller sign-extends the low 32 bits for subsequent register operations.
See the [loop regression](../../tools/snex_playground/test_files/regression/reference_loop_accumulator.h)
and [native-reference cases](../../tools/snex_playground/system_tests/functions/Tests.cpp).

### Source semantics before lowering

Resolve dependent local types against the enclosing specialization before selecting constructors.
For example, `index::wrapped<N, false> cursor(position)` must use the current member value, not a
zero-initialized cursor. The [wrapped cursor regression](../../tools/snex_playground/test_files/regression/wrapped_member_cursor.h)
checks the same source semantics on the interpreter and MIR.

An assignment to a dependent span element such as `stack.data[i] = frame` copies the frame values,
not its address. Initializing a reference still binds it. Generated inline locals (for example the
limit used by `index::clamped`) keep their lexical scope and do not require a root instance. See
`test_local_library_reductions` in the [CLI tests](../../tools/snex_compiler/test_project_context.py).

Binary operation optimization may fold `x = x + y` into `x += y` only when the left operand is the
variable itself. A [nested product](../../tools/snex_playground/test_files/regression/nested_self_assignment.h)
such as `x = x * 2 + y` must retain the multiplication.

### Explicit MIR instances

Copying `jit::JitObject` keeps the same state. To construct independent state from an eligible typed
MIR object, use [instantiate](../../hi_snex/snex_core/snex_jit_JitCompiledFunctionClass.h) off the audio
thread. Check the result before binding callbacks:

```cpp
jit::JitObject second;
if (auto result = first.instantiate(second); result.failed())
	return result;
```

[CompiledProgram](../../hi_snex/snex_mir/snex_MirObject.cpp) owns the linked code, unbound functions,
layout, initial bytes and ordered placement schedule. A fresh collection restores the initial bytes,
binds the new root and runs constructors. It never copies a live object or its parameter targets.
Failure unwinds only completed steps of the new collection and leaves the destination unchanged.
Each collection retains the program through teardown, so either can outlive the compiler or its peer.
Connect external resources separately for each placement. This API is distinct from sequential
`InitialState` replay and does not create an interpreter.

For an already loaded SNOB, `first.instantiate(second)` on `snob::Runtime` constructs the same
specialization and rebuilds the destination's bound export table. This is not a request to load new
artifact bytes or change runtime definitions. `getProgramMemory()` reports the program's used and
reserved MIR code bytes and the root image size, not native object heaps or total resident memory.

Eligibility is fixed at publication. Raw or multi-module MIR, uncertain initial bytes, non-null pointer
immediates, unclassified imports, project providers and host-bound placement factories stay exclusive.
Native builtins and receiver-free typed native entries can qualify. The linker checks imports that
actually survived lowering: registering a debug callback is not a dependency if stripping removes both
its import and receiver. Active host callbacks are never rebound to a different host. Per-instance
runtime cables are different: native placement and registration recreate their bindings independently.

Before clearing host callbacks, stop processing and disconnect targets. `clearRuntimeCallables()` on a
SNOB callable invalidates wrappers and clears the live runtime before releasing callback registrations.
`Runtime::clear()` invalidates all borrowed entries just like destruction.

### Automatic reuse on SNOB load

[Runtime::load](../../hi_snex/snex_snob/SnobRuntime.cpp) checks for an eligible live program by default.
The module-local registry holds only weak references. A matching load or an explicit sibling keeps the
program alive, not the original processor. Once all owners are gone, the next load compiles again.
Interactive source compilation does not participate. `setProgramReuseEnabled(false)` bypasses lookup
and publication for future loads. `didReuseProgram()` reports an automatic hit on the current state.

Every load reads and checks the artifact, specializes it, verifies channel and callback requirements,
and checks the resulting public interface against the incoming metadata. The key compares the full
prepared payload, specialized source, referenced effective definitions, active libraries, optimizations,
parameter enums and channel capacity. The current module fixes the target, compiler and stable native
imports. Neither the filename nor a hash is sufficient. Providers, project dependencies, host callback
declarations (including stripped ones), compiler dumps and sequential replay capture bypass lookup.
Trust decisions remain with the host and must precede every load, including potential hits.

Matching cold loads serialize publication for their key. A hit skips compilation, constructs new roots
and binds its own exports. Failed validation or construction does not replace a running instance.
Acquire, replace and destroy on a non-audio thread. Processing does not touch the registry. A runtime
must not be reloaded or destroyed while its callbacks run; separate runtimes may process concurrently.

### Root ownership and failure cases

[RootLayout](../../hi_snex/snex_mir/snex_MirDescriptors.cpp) assigns qualified symbols checked offsets
and target alignments before instruction selection. Each typed module gets constructor-free initial bytes
copied to its final aligned block. Empty roots reserve distinct addresses. Padding in the serialized
initializer is not the object's logical size. Generated accesses use `_instance_ + offset`; member offsets
are relative to their receiver. Constructors bind internal links only after storage is in place.
[MirFunctionCollection::getRootStorage](../../hi_snex/snex_mir/snex_MirObject.cpp), debugger inspection,
native initialization and generated functions use the same bytes within one instance.
[Interpreter Scope](../../hi_snex/snex_interpreter/snex_InterpreterScope.cpp) checks address, type name,
size and alignment for each root before resolution. Namespace blocks use the same ownership model as
that root scope. Borrowing and constructor lookup use the fully qualified name, so `Outer::Inner::counter`
and `counter` remain distinct. A bad mapping fails compilation. Borrowing is not the `isExternal` flag
on a reference variable. The interpreter-only path still owns aligned storage.

In `hi_snex/unit_test/snex_jit_SnexComplexTests.cpp`, `testSharedRootStorage` checks address identity and
mutations across engines (16, then 22), checks nested namespace writes in both directions (10, then 14),
rejects borrowing from an interpreter-only engine and keeps the old
interpreter alive across compiler reset and recompilation (24, counter 13). `testZeroRootStorage` guards
zero initialization. These are lifetime checks, not a guarantee of persistence across a new compile.

For default construction, bases precede owned members, then handwritten constructor bodies run. Native
placement hooks run in C++; successful construction steps unwind in reverse order. This is not general
exception unwinding through arbitrary MIR calls. See the
[lifetime and inherited callback fixtures](../../hi_snex/unit_test/snex_jit_SnexComplexTests.cpp).

## Creation context and export

- Raw functions and root scriptnode callbacks become members of a generated native adapter. This explains
  restrictions on user-authored namespace definitions and implicit access to non-static root members from nested types or
  static functions. `#pragma snexclusive` opts a raw source out of those compatibility checks, not ordinary
  language diagnostics. The [native exporter](../../hi_snex/snex_cpp_builder/snex_jit_SnexSessionExporter.cpp)
  rejects marked sources. The v10 wrapping flag does not restore the full creation context or opt-out.
- [Linked library namespaces](graph-dsl.md#native-snex-namespace-exports) are emitted before the raw
  adapter, not inside it. Including them does not require `#pragma snexclusive` or disable other C++ checks.
- Wrapped nodes keep processor state in `template <int NV> struct NodeName`. Voice specialization (`NV`)
  is independent of audio channel count. Match the resolved signature, not just the callback name. Block
  processing can use `ProcessData<1>`, `ProcessData<2>` or `ProcessDataDyn`; frame processing can use
  `span<float, 1>`, `span<float, 2>` or `dyn<float>`.
  See [SNOB callback dispatch](../../hi_snex/snex_snob/SnobCallableObject.cpp).

### Generated wrapped networks (development)

The [Debug CLI](../../tools/snex_compiler/README.md#compile-a-scriptnode-network-prototype) accepts
network XML for `compile`, `validate` and `process`. `prepareNetworkInput()` reads the XML once.
The original URI locates diagnostics and sibling JS, the declared root ID selects the wrapped type and
parameter owner, and `CompileChannelAmount` supplies the width. Use mono or stereo; XML voice
specialization is not verified and `--poly` is rejected. XML does not pass through the DSL parser.

`MultiBackendFactory` can supply generated source through `SnexSession::RawStringProvider` while
retaining normal callback registration. Source export defers conversion until runtime signatures are
available. Validation checks the resulting bytes before publication. Reload uses the ordinary SNOB
runtime, not the XML, source dump or a live network. Each instance constructs and binds its own children;
the playground alternates two live instances from the same bytes and checks their independent gain ramps.

Pass the root `Node` with its `Network` parent attached to `ValueTreeBuilder` using
`Format::JitCompiledInstance`. `createJitCode()` returns source and channel count on success.
The file-scope `#parameters <NodeId>` block is the public interface. Use normal source analysis to
populate the wrapped creation context and resolve `Parameters::Name` in declaration order. There is
no separate builder-supplied parameter vector. On failure check `r`; no partial source is returned.
The [JIT exporter](../../hi_snex/snex_cpp_builder/snex_jit_ValueTreeBuilder.cpp) accepts `core.gain`,
`math.tanh`, fixed `routing.global_cable` targets, `core.global_mod`, `core.extra_mod` and `core.pitch_mod`
in supported flat or nested non-empty chains. Root parameters can target multiple leaves across container
boundaries with matching or converted linear ranges. Runtime target consumers do not imply support for
arbitrary modulation wiring or external data slots. Nested local parameter interfaces and inverted or
nonlinear XML ranges remain outside this profile.

For scaled fan-out, `parameter::chain` normalises the public value once. Each `parameter::from0To1`
then maps it to the target range. `connect<I>` selects branch I and binds that branch's local
`connect<0>`. The shared generator emits `DECLARE_PARAMETER_RANGE` for linear conversion. Handwritten
SNEX also supports `_STEP` and `_SKEW` variants and the `_INV` suffix on all three. Inversion acts
on the normalised side of the conversion, as in C++ `range.h`.

**Runtime targets.** Handwritten and generated roots explicitly forward `connectToRuntimeTarget` to
consumers on both connect and disconnect. The host supplies the opaque `runtime_target::connection` by
reference. Each instance binds afresh, including after SNOB reload. Disconnect before replacement or
teardown. A fixed hash identifies a resource; it is not a live connection.

The [simulator workflows](../../tools/snex_compiler/examples/Readme.md) use `snex_compiler process`
with `--wrap-node` and `--backend:debug`, `--backend:jit` or `--backend:snob`:

- [CableTimeline.snex](../../tools/snex_compiler/examples/simulator/CableTimeline.snex) initializes
  `RuntimeTargets.GlobalCables` before prepare. Root `GlobalCableEvents` broadcast after parameter
  changes and before MIDI at each raster tick.
- [ModTimeline.snex](../../tools/snex_compiler/examples/simulator/ModTimeline.snex) uses indexed global
  and extra modulators and a pitch signal. Only time-variant control buffers are simulated. For oversampling,
  pass [ModOversampling.js](../../tools/snex_compiler/examples/simulator/ModOversampling.js) via `--js:`
  and set `--oversample:` to 1, 2, 4, 8 or 16.

Synthetic providers test delivery and timing, not HISE ownership. [M8](../projects/snex-runtime-targets/HISTORY.md)
separately records representative live connection, isolation and teardown checks, not general processor
replacement or exhaustive modulation coverage.

**Container invariant:** The first processor must supply a compile-time channel count. C++ reads
`FirstElementType::NumChannels` in `Helpers::getNumChannelsOfFirstElement()`. Both generators use
`parseFixChannel()` to emit `wrap::fix<C, FirstChild>` with the local container width. Apply this
rule at each nesting level. A host specializing generic callbacks for `C` channels does not establish
that the container type itself carries that width.

The generator shares parameter type selection, named child references, wiring and child defaults with
C++ export. Both use `Parameters::Name` for root parameter connections and defaults. The DLL exporter
emits a nested `struct Parameters` with zero-based `static constexpr int` members and `NumParameters`.
It sanitises display names for those members, uses `Parameter<index>` (for example `Parameter0`) for
reserved or unusable names and adds numeric suffixes for collisions. This does not rename metadata IDs.
Nested container connections and child setters retain their own numeric indices. Generated SNEX uses
`template <int NV> using` declarations for dependent parameters, nested containers and the root chain.
The aliases live in `<Network>_impl` and its parameter namespace. The public wrapped struct stays at
file scope and inherits the specialized chain. Alias substitution resolves to the underlying type,
so the alias itself adds no storage or callback layer. Network
`HasTail` and `SuspendOnSilence` become `static constexpr bool hasTail()` and
`static constexpr bool isSuspendedOnSilence()` respectively (defaults true and false). These are methods,
not integer fields. Register `ScriptnodeCallbacks::createCodeTransformers(cd)` with `WrappedTemplateNode`
context to discover static properties as well as callbacks and setters. The singular `createCodeTransformer()`
only adds callbacks and can leave the host reporting fallback values.

The constructor connects targets, sets unconnected child defaults, then applies each public default
using `this->setParameter<Parameters::Name>(value)`. This initializes embedded instances without host
intervention. A top-level host can still apply its own parameter state through the wrapped setters.
The playground DriveVolume test checks the constructor without host setters on MIR and the interpreter
and compares source-derived parameter metadata against the original ValueTree.

### Container children and events

`SNEX_NODE` and the compatibility spelling `DECLARE_NODE` mark a struct for container composition and
parameter discovery. A child without declared parameters does not need a setter. Without a fixed channel
count on the first child, the chain keeps its channel overloads. Synthesized child calls deduce template
arguments from the actual block or frame, not the last specialization used by another call.

`HiseEvent` exposes the event-local HiseScript MessageHolder operations with integer flags and type
constants such as `HiseEvent::NoteOff`. Test the event type rather than inferring it from velocity.
`ignoreEvent` sets the flag only; `delayEvent` adjusts the timestamp, not a host scheduler. Artificial ID
allocation, MIDI output, host callbacks and HiseScript object/string operations are not standalone methods.
Both aftertouch predicates use the same native event type. Invalid `setType` values leave the event unchanged.

### Composable block wrappers

`wrap::frame<C, T>` prepares the child for single samples and processes frames. `wrap::fix_block<N, T>`
requires a positive size, preserves a parent block size of one, and otherwise prepares the child for `N`.
It forwards short tails without padding and restores event timestamps after each chunk. `wrap::event<T>`
splits at non-ignored events and dispatches them between slices. Preparation must not change caller specs.

For mono and stereo `ProcessData`, the wrapper inliner calls the child's ordinary `process` and, for
`event`, `handleHiseEvent` methods. The child can be a native node, handwritten SNEX, another wrapper or
a whole `container::chain`. A chain can also contain wrappers. Each invocation has a stack-local cursor;
SNOB reload resolves channel-specific cursor builtins, not per-node adapters or JIT callback addresses.

When the same wrapper occurs inside and outside a chain, generated inline bodies need distinct local
scopes even when their method identifiers match. Bind implicit members before attaching the caller's
receiver and leave explicitly qualified child accesses intact. Otherwise an inner callback can target
the outer chain, retain a receiver cycle or reuse the outer block cursor. The
[composition matrix](../../tools/snex_playground/system_tests/README.md#generated-compositions) exercises
these repeated wrappers across both channel widths.

Order matters: `wrap::fix_block<8, wrap::event<T>>` dispatches an event at sample 8 at local time 0.
`wrap::event<wrap::fix_block<8, T>>` dispatches it at time 8 and starts a fresh fixed-block sequence there.
Event slices contain audio only, so nested children cannot process the same event twice. These are compiler
semantics, not a change to the network exporter's eligibility rules. See the
[wrapper system tests](../../tools/snex_playground/system_tests/README.md#block-wrapper-tests).

### Generated callback traps

`GlobalScope::registerCodeTransformer` owns transformations applied to a copy, not the editor document.
`FreeFunctionAnnotator` wrappers must agree on one root type and ID. Do not rediscover a callback in an
already appended wrapper, comment or unrelated class. Rebuild compiler-local `FunctionData` on recompilation.
`ScriptnodeCallbacks::createCodeTransformer` selects compatible signatures. For generated `processN` and
`processFrameN` wrappers, let `instance.process(data)` deduce overload or template arguments. In contrast,
`instance.setParameter<P>(value)` needs an explicit index because the argument cannot identify P.
For a wrapped `#parameters` node with no local setter, source analysis checks public base methods on a
declaration-only `NodeName<1>` specialization after collecting parameter enums. A local `setParameter`
hides inherited setters. The wrapper compiles the indexed calls for the requested voice count; declaration
inspection alone does not prove that the indices or constructor bindings work.

The CLI acts as the host: after binding external data, it applies each public parameter default once
before `SnexCallableObjectNode::prepare` calls prepare and reset. Scheduled writes follow reset. The
SNOB stores declarations, not live values or target pointers. Other hosts supply their own initial values.
See the [handwritten deployment check](../../tools/snex_compiler/README.md#handwritten-drivevolume-deployment-check).

Select compatible wrappers outside the render loop. Reject out-of-capacity counts rather than calling a
wrong signature. `testSessionChannelSwitch` expects mono JIT then stereo interpreter then stereo JIT to
produce 1, 3, 5 without incrementing `Compiler::compileCount`. `testSessionRetainsTransformers` checks the
channel mask after recompilation. These are session fixtures, not a mandate to replace legacy node loaders.
[FunctionData](../../hi_snex/snex_public/snex_jit_FunctionData.h) `callUnchecked` and `callVoidUnchecked`
do not insert the bound receiver. Check the trampoline ABI, including references and block views. Do not
let `UriError` escape through an audio callback or assume native host pointers are interpreter-sandboxed.

## Three different kinds of reset

- A DSP `reset()` is processor behavior, not a way to restore every global or host binding.
- [Sequential CLI scenarios](../../hi_snex/snex_cli/snex_Scenarios.cpp) check runtime signatures, debug and
  realtime flags, then forward calls to the current receivers. After teardown,
  [InitialState](../../hi_snex/snex_core/snex_jit_JitCompiledFunctionClass.cpp)
  restores global bytes at their original addresses and reconstructs native roots. Native adapters are
  discarded between scenarios. This does not support two simultaneous instances on that storage.
- Concurrent processors require independent mutable state. Sharing source text or immutable artifact data
  does not authorize sharing a live callback receiver or switching a single global storage image between voices.

## Native export and differential tests

The C++ runner is independent of whole-network SNOB generation. Preserve these invariants when changing
shared compiler or dispatch code. See the [compiler guide](../../tools/snex_compiler/README.md) for usage.

- `SnexSessionExporter::createCppCode` names entries by full URI hash and checks collisions. Never reduce
  inputs to stems. Two `Filter.snex` files in different directories need distinct objects and renders. Wildcards
  expand deterministically. Embedded lookup cannot fall back to disk. External JS replaces rather than merges;
  its resources resolve against its own directory, embedded resources against the working directory.
- Native adapters own bindings. `HardcodedSnexObject::buildIndexes` must resolve exact overloads and fail on
  missing methods, not retain index -1. `ScopedRuntimeContext<true>` restores the previous receiver after
  nested entry; the false specialization touches no TLS. This dispatch mechanism is not MIR instance sharing.
- `NoDebugCalls` acts at JIT compile or native export, not on interpreter callbacks. Only stripped void debug
  calls use `SN_RUNTIME_NOOP_VOID_0` through `_3`; omit them from dense dispatch indices. C++ arguments can
  still be evaluated, so keep them side-effect-free. Runtime definitions cannot change compiled C++ settings.
- Failed generation must preserve the prior export and unrelated files. Failed native builds should leave
  generated sources for inspection and the last working executable intact. Test changed and unchanged files,
  stale owned outputs, unrelated collisions and paths with spaces independently.
- Compare identical schedules with fresh mutable state per input, scenario and backend. The first backend is
  the reference. The runner's default absolute tolerance is `1e-6`, zero means exact. Reject non-finite values
  and shape differences. Record maximum and RMS error and first mismatch, not just peaks. Keep difference
  renders distinct across scenarios. Execution timings exclude compilation. Different debug-call counts are
  allowed; failed assertions are not. Native runner verification is separate from stand-in CLI tests.

## CLI project nodes

The [Debug compiler](../../tools/snex_compiler/README.md#inspecting-the-project) activates project context
only at a working directory containing `project_info.xml`. [ProjectInventory](../../hi_snex/snex_cli/snex_ProjectInventory.h)
groups immediate wrapped artifacts in `DspNetworks/Networks` and `DspNetworks/ThirdParty`. `Filter.snob`
identifies `project.Filter` (`project::Filter<NV>` in SNEX). `Filter_poly.snob` is an optional compatible
variant, never a separate node. Mono uses mono. Poly prefers poly and accepts mono only when the sibling
is absent. Duplicate origins, corrupt variants and orphaned siblings are diagnostics, not fallback rules.

[ProjectBuild](../../hi_snex/snex_cli/snex_ProjectBuild.cpp) plans the requested closure before publishing.
Missing or stale project-owned children build before consumers. ThirdParty is immutable. A failed rebuild
stops the operation rather than running old code. Inspection uses metadata only, does not execute JS or
instantiate DSP, and can update the versioned discovery cache. Source-only files are not inventory entries.

`CreateData::projectNodes` supplies a host `ProjectNodeProvider` to registration, export and nested load.
`ProjectLibraryBuilder` knows no filesystem policy. The native lifetime schedule retains the placement
callback. Each persistent placement owns an independent opaque instance; destruction goes back to the
originating provider. Local ownership is rejected. Share artifact bytes, not mutable programs or voices.
The CLI does not load DLLs. DLL adapters and migration of the backend snapshot below, frozen loading and
editor integration are future host work. XML `--poly` stays guarded pending qualified child metadata and
voice-isolation tests. The standalone handwritten path does not depend on XML support.

## Backend project nodes

[BackendDllManager](../../hi_scripting/scripting/scriptnode/node_library/BackendHostFactory.cpp) scans
`DspNetworks/SnobFiles/*.snob` in sorted order when the project root changes, not on every file edit. The
filename stem supplies the `project.<id>` suffix. Network and third-party names are reserved. Standalone
entries require a valid ID and `process`, reject host callback dependencies and require a compatible
`setExternalData` callback for declared slots. Each creation allocates a wrapper and loads its own object.

[ProjectNodeFactory](../../hi_dsp_library/node_api/nodes/OpaqueNode.cpp) keeps DLL indices stable. Local
imports follow the DLL and shadow disk entries only in that factory. A local/DLL collision is an error;
a disk/DLL duplicate is skipped. Do not persist a factory index as a portable identity.

Tables, slider packs, audio files, filters and display buffers have separate counts. External data callback
indices are local to the type: two tables and one pack mean `Table 0`, `Table 1`, `SliderPack 0`. A flat
holder offset is not the callback index. Metadata validation alone does not demonstrate host editing,
replacement, persistence or delivery in exported plugins.
