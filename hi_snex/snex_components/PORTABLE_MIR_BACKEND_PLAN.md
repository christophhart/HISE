# Portable MIR backend implementation plan

Historical record only. Neither binary MIR nor the subsequent lowered AST is an artifact format anymore.
See [SNOB project integration](SNOB_PROJECT_NODE_INTEGRATION_PLAN.md) for the current design.

## Historical status: M2 complete; later stages superseded

[PORTABLE_MIR_AST_MIGRATION_PLAN.md](PORTABLE_MIR_AST_MIGRATION_PLAN.md) is complete:
macOS and Windows native verification and both cross-OS consumption directions
pass. Each cross-OS corpus run reports 307 positives, four expected index
rejections, 87 listed exclusions and zero failures.

The binary-MIR design and unfinished stages below are historical baseline
material, not the current artifact contract. Do not advance Stage 3a, Stage 4 or
Stage 5 until they receive a proper architectural review. Reassess expression
artifacts, per-instance HiseScript callable binding, project/plugin export,
artifact compatibility and scanner/lowering dependencies. Update this roadmap,
its acceptance criteria and tests before resuming work; the old binary-loader
semantics and scanner exclusion do not apply. Production uses shared LoweringInput
in SNOB v2/LINP schema 6; binary-MIR artifact loading has been removed.

The next roadmap review should define M3's Runtime Callable binding scope and
place expression reuse and later project/plugin export work. Those integrations
are not completed by M2's verification result.

## Goal (historical binary-MIR design)

Export SNEX as compressed binary MIR IR plus a small metadata header. A
frontend `PortableMirSnexObject` loads the artifact, binds the native functions
and HiseScript callbacks for its own instance, and generates machine code at
`finaliseRuntimeCallables()`. The frontend runtime must not require the SNEX
parser, compiler, or C++ generation of the original SNEX source.

Keep the current `BackendSnexObject` and generated-C++ `HardcodedSnexObject`
paths working until the portable path has end-to-end coverage. Select portable
artifacts explicitly, for example with `Engine.createSnexObject("test.jit",
"instanceId")`. Do not change the existing HiseScript `bindCallback()` and
`finalise()` API.

This plan is staged. First establish exact native function-map parity; next
share lazy registration with `LibraryNode<T>`; then replay callback-free MIR; optionally reuse that loader for expression
nodes; then add per-instance HiseScript bindings; finally add project-file and
plugin export integration. Do not combine this work with scriptnode wrapper migration,
external-data API changes, or callable-session garbage collection.

## Existing paths and constraints

- `hi_snex/snex_public/snex_jit_JitCompiler.cpp`: `Compiler::getFunctionMap()`
  combines `GlobalScope::getMap()`, the inbuilt function class, and registered
  complex-type function classes. It is the parity reference for native
  registrations. `GlobalScope::getMap()` alone is not the whole map.
- `hi_snex/snex_core/snex_jit_FunctionClass.cpp`: `getMap()` produces a
  `StaticFunctionPointer` with signature, MIR label, optional object, and
  function pointer. Templated struct labels use
  `FunctionData::toMirLabel(externalObjectType)`; other labels can use
  `FunctionData::toLabel()`. Do not assume one label format covers both.
- `hi_dsp_library/node_api/helpers/NativeNodeFunctionMap.h`: the lightweight
  node-owned native map now covers registered core, math, and fx nodes. The
  experimental `NodeLibraryFunctionMap` and `function_labels` were removed
  from `hi_snex/snex_library/snex_jit_NodeLibrary.cpp`. `LibraryNode<T>` now
  consumes cached native callbacks and parameter metadata from the shared lazy
  registry without constructing a node on every compilation.
- `hi_snex/snex_library/snex_ExternalObjects.cpp`: library registration
  currently snapshots `Compiler::getFunctionMap()` into the MIR resolver.
  Moving node/type registration to a lazy phase must also update the point at
  which MIR sees the completed map.
- `hi_snex/snex_mir/snex_MirObject.cpp`: `MirCompiler` already loads textual
  MIR and links imported names. Its resolver currently uses static mutable
  `currentFunctions` and `currentConsole`; that is not an instance-safe
  frontend binding model. The current text path calls `MIR_scan_string()`.
- `hi_snex/snex_mir/src/mir.h`: binary IR uses `MIR_write`/`MIR_read` or their
  callback-based equivalents. A binary-only runtime may use `MIR_NO_SCAN=1`
  while retaining binary I/O with `MIR_NO_IO=0`. Define these flags
  consistently for the MIR library and its callers.
- `hi_snex/snex_mir/snex_MirInstructions.cpp`: MIR currently emits
  `import Console` unconditionally and inserts some external object pointers
  as integer literals. Binary IR with backend-process addresses is not
  portable even if the native function labels resolve.
- `hi_dsp_library/snex_basics/snex_Callable.h`: `HardcodedSnexObject` already
  owns runtime HiseScript bindings. The backend uses typed
  `Callable::callStatic<RT, Ts...>` thunks; `ScriptSnexObject::finalise()`
  invokes the virtual `finaliseRuntimeCallables()` method. Keep callable
  storage alive at least as long as linked code that refers to it.
- `SnexSession` defaults to a channel capacity of 2 for the current
  `Engine.createSnexObject()` path. The broader node system supports other
  capacities. A capacity is a compile-time contract, just as it is for
  generated C++ code; it is not the live channel count of every buffer.

All export, linking, decompression, and map construction happen off the audio
thread. Follow the existing host's voice-suspension and compile-thread rules
when replacing any executable or audio-visible state. Never perform lazy
registration or symbol lookup in a processing callback.

## Stage 1 source inventory and registry boundary

`Compiler::getFunctionMap()` appends three sources in order: `GlobalScope::getMap()`,
`Compiler::getInbuiltFunctionClass()->getMap()`, and `getFunctionClass()->getMap()`
for every registered complex type. `FunctionClass::getMap()` includes only
functions with a non-null native pointer; an inliner without a pointer does
not itself contribute an entry. Labels, signatures, object pointers, and
native pointers all matter. The MIR resolver returns the first matching
label, so conflicting labels cannot be treated as valid overloads.

| Source | Registration and classification | Portable treatment |
|--------|---------------------------------|--------------------|
| GlobalScope math | `registerFunctionsToNamespaceHandler()` adds `MathFunctions`; `MathFunctions` provides fixed `hmath` pointers for scalar overloads and `Math.peak`, alongside inliners and constants. `GlobalScope::getMap()` includes its registered classes. | Fixed native candidates, but only imported calls need resolver entries. Constants and inliner-only functions need no native entry. |
| GlobalScope object classes | The scope starts with `ConsoleFunctions` and adds `JitCallableObject` instances via `registerObjectFunction()`. Their `FunctionData.object` points at the registered instance; HiseScript/Host functions can be registered this way. | Session-owned bindings. Do not copy their object pointers into the shared map. Console is removed on the portable export path by `NoDebugCalls`. |
| Inbuilt function class | `InbuiltTypeLibraryBuilder::registerBuiltInFunctions()` calls `Compiler::initInbuildFunctions()` and adds range inliners. The compiler's inbuilt function class is a separate map source, not part of `GlobalScope::getMap()`; its current constructor contributes no pointer-bearing entries. | Keep checking this source as registrations change. Inliner-only functions need no native entry. |
| Always-registered complex types | `InbuiltTypeLibraryBuilder` registers ramps, oscillator process data, prepare specs, events, sample data, external data/locks/functions, `ModValue`, `ProcessData` variants, external-data templates, and `PolyData`. `IndexLibrary` also registers its types. Examples of native entries include `DataReadLock` constructor/destructor/isLocked, `ProcessDataDyn::getNumChannels`, event/external-data helpers, and any pointer-bearing instantiated templates. | Fixed native candidates outside the node-owned subset. Template instantiation and channel capacity affect the actual map; inliner-only definitions are not native entries. |
| Included `math`, `core`, `fx` node libraries | `parseIncludes()` selects libraries; `LibraryNode<T>` registers wrappers, optional methods, allowed channel callbacks, constructors/destructors, and discovered parameter setters. `math::map` and `core::peak` are non-templated; other registered nodes use `<1>` and `<NUM_POLYPHONIC_VOICES>`. `core::gain` allows mono, stereo, and dynamic data; `core::oscillator` only mono; `fx::haas` only stereo; others default to mono and stereo. | Node-owned fixed entries targeted by the first parity comparison. Use the actual injected wrappers, not the node's member functions. |
| Included `data`, `container`, `wrap` libraries | `data` registers base types; `container` registers chain/split builders; `wrap` registers forwarding, fixed-channel, block, frame, modulation, event, node, and core MIDI builders. `wrap` also injects native noop callback pointers and uses function-pointer literals in several inliners. A representative compiled `core::midi`/`wrap::fix_block` specialization added no entries to `Compiler::getFunctionMap()`. | Generated callback addresses are not a finite set of fixed native import labels. Validate any emitted imports and embedded pointers at artifact export in Stage 3; do not copy program-specific labels into the shared map. |
| Resolver-only names | `MirCompiler::resolve()` special-cases `Console`, `PolyHandler_getVoiceIndexStatic_ip`, and `PolyHandler_getSizeStatic_ip` before looking in the function map. MIR currently emits `import Console` unconditionally. | Account for actual imports independently of `Compiler::getFunctionMap()`. Console and PolyHandler are not node-registry entries. |

This is an inventory of registration sources and ownership, not a claim that
every function in those libraries is imported or that a single static map
exists for all programs. `registerObjects()` registers inbuilt and index
libraries before the selected includes, then snapshots the completed map for
MIR. `Compiler::getFunctionMap()` changes when other templates are
instantiated or session-bound objects are registered. For portable exports,
compare emitted imports with this map and reject unrelocated object literals;
a fixed function pointer does not make an embedded object address portable.

The node-owned parity test covers every registered core, math, and fx node.
The separate builtin map covers all pointer-bearing entries from default
registration except Console: Math, `DataReadLock`, `ModValue`, `HiseEvent`,
ramps, sample/external data, `ProcessDataDyn`, and `ExternalFunction`.
Representative `data`/`container`/`wrap` registration and wrapper instantiation
add no unexpected entries to the compiler map. Template-generated wrapper
callbacks and inliner-inserted pointer literals are program-specific, not
additional fixed-label registry entries; Stage 3 must validate and relocate or
reject them when exporting binary MIR artifacts.

## 1. Prove native function-map parity

1. Inventory all entries of `Compiler::getFunctionMap()` for representative
   registrations, including inbuilt helpers, math/core/fx/data/container/wrap
   libraries, non-templated nodes, both supported voice specializations, and
   fixed/dynamic channel callbacks. Classify entries as fixed native,
   session-bound object, Console/debug, or other special resolver symbols.
   Fully inlined functions need no runtime registry entry unless the inliner
   emits a separate imported call. The actual emitted MIR imports, rather
   than every entry in the source function map, determine runtime needs.
   `PolyHandler_getVoiceIndexStatic_ip` and `PolyHandler_getSizeStatic_ip` are
   non-templated static functions handled separately by today's resolver.
2. Extend `NativeNodeFunctionMap` to produce the exact native `(label,
   pointer)` pairs. Include node constructors, destructors, optional callbacks,
   process and process-frame variants allowed by `ChannelConfig`, and each
   `setXXX` parameter setter. The callback pointer must match the wrapper
   actually injected by `LibraryNode<T>`, including its internal process
   wrappers. Use the same canonical label-generation rules as
   `FunctionClass::getMap()`, including its `toLabel()` versus
   `toMirLabel(objectType)` selection and complex-argument suffixes. Move
   shared formatting logic to a lightweight helper where feasible; parity
   tests must detect any drift while SNEX still uses `FunctionData`.
   Do not infer native type specialization from `T::isPolyphonic()`; a
   non-templated node may provide that method.
3. For parameter callbacks, extract the same parameter name and static
   function pointer as `LibraryNode<T>::addParameterCallbacks()`. Apply the
   same name normalization, signature, and template specialization when
   generating the label. The implicit native object pointer is not a
   `FunctionData` argument. Cache extracted IDs and pointers, not
   `ParameterDataList` entries containing a pointer to a temporary node.
4. Unit-test parity with the existing map, comparing both labels and
   function pointers, not just symbol counts. Assert there are no duplicate
   labels with different pointers, missing symbols, or unsupported channel
   variants. Compare the node-owned subset separately from inbuilt and
   runtime/session-bound entries. Include `core::gain<1>`,
   `core::gain<NUM_POLYPHONIC_VOICES>`, `core::peak`, parameter names needing
   normalization, and `ProcessData<1>`, `ProcessData<2>`, and
   `ProcessDataDyn` where supported. The test starts red and this stage ends
   only at complete parity for the fixed native registrations being replaced.
5. Keep the native registry independent of SNEX compiler types when moving it
   out of `snex_jit_NodeLibrary.cpp`. It can use scriptnode types and
   `ProcessData` from the lightweight modules, but cannot require
   `FunctionData`, `Compiler`, `GlobalScope`, or `ScriptnodeCallbacks::ID` in
   the portable frontend. `LibraryNode` may adapt its own callback IDs to the
   shared registry at the boundary.

Acceptance: a portable-native registry can reproduce the relevant fixed
native entries from `Compiler::getFunctionMap()` exactly. HiseScript runtime
callables, Console, and other instance-owned objects are deliberately not
claimed as fixed native registrations.

## 2. Share lazy node registration with LibraryNode<T>

1. Add a lightweight factory table keyed by canonical node identity,
   including voice specialization where present, for example
   `core::peak` and `core::gain<NUM_POLYPHONIC_VOICES>`. A factory function
   registers that node's allowed native callbacks and cached parameter
   metadata on demand. Make repeated requests idempotent and safe under the
   compile/link scheduling model; C++ local-static initialization is an
   option for per-specialization immutable metadata.
2. Separate cheap static data such as `sizeof(T)` and `alignof(T)` from
   discovery requiring `T::createParameters()`. Currently
   `StructType::setSizeFromObject(const T&)` uses only `sizeof(T)` and ignores
   the object, so it need not force a construction. Keep existing size and
   alignment assertions and constructor/destructor behavior.
3. On the first request for a specialization, create one temporary `T` on
   the heap to discover parameter IDs and callback pointers. Later compiler
   registrations use the cached metadata. Do not cache a descriptor that
   retains the temporary node's object pointer; verify parameter discovery
   is stable for that `T` before making it global.
4. Make this ONE label-to-function registry the source of native pointers
   for both ordinary `LibraryNode<T>` compilation and the lightweight MIR
   resolver. `LibraryNode<T>` obtains native pointers and parameter metadata
   from it, rather than maintaining a second pointer registration path. It
   still creates compiler-owned `StructType` and `FunctionData` definitions
   for every compilation. Remove its eager
   `std::unique_ptr<T>` only after size/alignment and parameter parity tests
   pass. Keep the old implementation available until the native registry is
   proven equivalent.
5. If compiler-side *type* registration becomes lazy as well, ensure the MIR
   function-map snapshot happens after the needed specializations are
   instantiated. Do not silently drop native imports from a map captured
   before a template is requested.

Acceptance: compiling the same set of nodes repeatedly constructs a node for
parameter discovery at most once per specialization, while existing SNEX
compilation, size checks, call signatures, and native MIR behavior remain
unchanged.

## 3. Replay portable binary MIR without HiseScript callbacks

1. Add an export-side binary MIR writer. Serialize IR using MIR's binary
   writer, not generated machine code. Wrap the compressed bytes in a small
   versioned artifact with bounds and integrity checks. Start with a magic
   value, artifact version, payload length, expected `numChannels`, required
   native node specializations, and enough import and root-data metadata to
   link and expose the existing callable entry points. Record additional
   build-time settings only when they affect the generated IR or its ABI.
   Never serialize live function or object addresses.
2. Provide a small binary MIR loader/linker without the SNEX parser,
   compiler, interpreter, or text scanner. Read and validate the header,
   decompress under a size limit, read binary MIR, register only the listed
   node specializations, and resolve imports against the native registry.
   Keep binary I/O enabled; exclude `MIR_scan_string()` and other text-only
   calls from this runtime target. Fail clearly on unknown versions, channel
   mismatches, missing imports, bad payloads, and incompatible layouts.
3. Keep the shared native registry at plugin scope and the linked MIR state
   at instance scope. Initialize the registry once, extend it only when a
   previously unseen node specialization is requested, and reuse its entries
   across MIR links and ordinary SNEX recompilations. Treat published entries
   as immutable. A lazily extended `std::map` is NOT globally immutable and
   cannot be read concurrently with writes without coordination: either
   synchronize extensions and linking, or publish immutable lookup snapshots.
   A frontend that knows all required artifacts can also warm their node
   entries and then freeze the map. Instance-owned callback bindings must
   never go into this shared registry. The static mutable `MirCompiler`
   resolver globals are not sufficient for concurrent or independently bound
   instances; design scoped linking/binding rather than replacing one
   process-wide map while another instance links. Avoid registration and
   machine generation in an audio callback.
4. Add an opt-in `OptimizationIds::NoDebugCalls` pass on the export/compiler
   side. Strip Console calls before MIR imports are emitted. Preserve return
   values where required: `Console.print(x)` is used as an expression and
   must become `x`. Define and test how to preserve side effects in arguments
   of discarded void debug calls. Make the current unconditional
   `import Console` conditional. Do not enable this pass for ordinary
   development builds.
5. Until instance-object relocation is implemented, reject an artifact that
   embeds external object addresses or requires a session-bound callback.
   Native member-call receivers already travel as explicit MIR arguments;
   HiseScript's `Callable*` must instead become an instance-owned import or
   binding, not an entry in the shared native pointer map. `NoDebugCalls`
   removes the debug-object case for portable artifacts. `FunctionData.object`
   can describe other bindings, so drive this check from actual MIR lowering,
   emitted imports, and serialized data rather than rejecting every non-null
   object field in `Compiler::getFunctionMap()`. Do not assume a valid native
   function label makes an object literal portable.
6. Run the existing tests through the portable backend for the supported,
   callback-free subset. Keep the ordinary MIR/interpreter baseline intact.
   Skip Console and bound Host/HiseScript tests only in the portable run,
   with an explicit reason and a tracked re-enable criterion; do not remove
   or comment out the tests. Include a binary write/read/link parity test,
   constructor/destructor, node parameters, channel overloads, and failure
   tests for missing symbols and mismatched capacity. Use the permitted
   `tools/snex_playground/buildandtest.py` workflow for scoped SNEX tests;
   HISE builds and exported plugin validation belong to the maintainer.

Acceptance: callback-free artifacts execute with the same results as the
current MIR backend and no SNEX compiler dependency in the portable runtime.

## 3a. Reuse the portable loader for expression nodes

1. `math.expr` and `control.cable_expr` currently use
   `snex::JitExpression`, which compiles a small function from each node's
   `Code` property. The math node uses `float get(float input, float value)`;
   the control node uses `double get(double input)`. Both can use the stage 3
   binary MIR loader and native import registry without a
   `PortableMirSnexObject` or HiseScript callback bindings. Keep the existing
   backend JIT expression path for live editing and diagnostics.
2. Export a separate binary MIR artifact for each expression signature and
   source text (or deduplicate identical expressions). Embed it with the
   network, identified by stable network/node identity and a code hash.
   Include native math imports if they remain after lowering. The frontend
   wrapper must hold its MIR allocation and typed `get()` pointer, preserving
   the existing float sanitization, invalid-expression behavior, and
   per-node lifetime. No compilation or symbol lookup belongs in sample
   processing.
3. The current `dynamic_expression` and factory registration are guarded by
   `HISE_INCLUDE_SNEX` and hold a `JitExpression::Ptr`. Split their common
   node/evaluation interface from the compiler-backed implementation so a
   frontend built without the SNEX compiler can register both expression
   nodes and load embedded artifacts. Changing an expression's `Code` at
   runtime must resolve a matching exported artifact or report a clear
   unsupported-change error; it cannot silently compile new SNEX source.
4. Only relax the network's `AllowCompilation` restriction for these nodes
   once the frontend registration and artifact export path work end to end.
   Test both signatures, native math calls, expression edits in the backend,
   missing/stale frontend artifacts, several nodes in one network, and
   exported plugin behavior. Other `JitExpression` users, such as dynamic
   parameter expressions, need a separate inventory and should not be
   assumed to migrate automatically.

Acceptance: these two nodes execute from embedded expression MIR in an
uncompiled exported network, without including the SNEX compiler. This is
an additional stage 3 use case, not a prerequisite for HiseScript callback
binding in stage 4.

## 4. Bind instance-owned HiseScript callbacks

1. Change export-side MIR generation so external object bindings are named
   imports or per-instance indirection slots, not integer literals containing
   backend-process addresses. Keep function and object bindings distinct.
   The exported artifact identifies the required callback names and native
   signatures; callback implementations and addresses are supplied later.
2. Make `PortableMirSnexObject` a `HardcodedSnexObject` subclass. At
   `finaliseRuntimeCallables()`, verify that the instance's HiseScript
   callables satisfy every imported name and signature, bind the matching
   typed `Callable::callStatic<RT, Ts...>` thunks and stable `Callable`
   objects, then link/generate that instance's machine code. Extra runtime
   callables do not change the IR and may be ignored.
3. Keep callback storage, linked MIR code, data allocations, and callable
   indices alive together. On HiseScript reinitialization,
   `clearRuntimeCallables()` must invalidate old callable indices and linked
   state before replacement under the established compile/voice-suspension
   boundary. An ordinary audio invocation cannot trigger relinking.
4. Expose compiled MIR functions to the inherited `CallWrapper` by building
   its `functionMap` with the same names, signatures, scalar conversion
   behavior, and compile-counter invalidation as the current session path.
   Preserve weak HiseScript callback lifetime/error behavior and the
   existing external-data holder contract.
5. Re-enable the portable Host/HiseScript cases skipped in stage 3. Test two
   instances of the same artifact with different HiseScript callback
   implementations, different names/signatures as errors, reinitialization,
   missing bindings, callback lifetime, and cross-instance isolation. Check
   that the linked code never uses an address from the exporting process.

Acceptance: the same artifact can serve multiple independently bound
`PortableMirSnexObject` instances, with calls in both directions and no
SNEX compiler dependency in the frontend.

## 5. Project artifacts and plugin export

1. Add a backend-only artifact creation path using the compiled source and
   callback contract of `BackendSnexObject`. Write a versioned file in the
   project Scripts directory, for example `Scripts/test.h` to
   `Scripts/test.jit`. A small writer may exist earlier for stage 3 tests;
   this stage adds project-facing generation, freshness checks, error
   reporting, and export integration.
2. Teach the callable factory to select the portable implementation for an
   explicit `.jit` URI. In the backend it loads the project file; in the
   frontend it looks up the same immutable bytes embedded in the plugin.
   Create an object without generating machine code; link on
   `finaliseRuntimeCallables()` after `onInit` has registered callbacks.
   Keep existing `.h` backend and generated-C++ frontend behavior until the
   portable format is validated end to end.
3. Reuse an artifact's immutable compressed bytes across objects, but create
   separate runtime binding, data, and linked MIR state per instance.
   Preserve the processor/URI/instance identity rules for cached sessions;
   two instances sharing a file cannot share callback objects or debugger
   state.
4. Validate artifact version, export settings, required imports, channel
   capacity, callback signatures, and stale source/build information with
   actionable errors. Do not silently use a stale `.jit` after a relevant
   source or contract change. Embed only required artifacts in the exported
   plugin, without including the SNEX compiler or the text MIR scanner.
5. Run the complete supported SNEX suite in both current and portable modes,
   then have the maintainer check HISE backend, frontend/export, and project
   DLL configurations. Keep the generated-C++ path as a controlled fallback
   until parity, artifact error handling, and export behavior are verified.

## Task checklist

Update these boxes as each task is verified. A checked test setup does not
mean its associated parity or runtime milestone has passed.

### Stage 1: native function-map parity

- [x] Add a label-and-pointer parity test against `Compiler::getFunctionMap()` for every registered core, math, and fx native node. The node-owned subset is green.
- [x] Give non-templated native nodes distinct MIR labels for complex-argument overloads; verify peak's process and processFrame labels.
- [x] Separate a complex MIR argument label from the following argument code; verify `math_table_setExternalData_vp_ExternalData_i` against the lightweight map.
- [x] Re-enable `math::table`, `math::pack`, and `fx::reverb` in compiler registration and verify their label-and-pointer parity in the playground.
- [x] Add an independent, lightweight node-owned map in `hi_dsp_library/node_api/helpers/NativeNodeFunctionMap.h` and `.cpp` and share the process wrappers with compiler registration. Verify all registered node callback labels, parameter names, allowed channels, constructors, destructors, and pointers in the playground.
- [x] Keep the map API in the lightweight header and compile node registrations once from the DSP library's unity implementation. `HI_EXPORT_DSP_LIBRARY` is deprecated and requires no registry-specific header implementation.
- [x] Inventory registration sources and classify fixed native, inbuilt, session-bound, Console, and special resolver entries across the registered libraries (source-level inventory above; per-label parity remains open).
- [x] Retire the experimental `NodeLibraryFunctionMap`, its `function_labels`, and prototype-only debug checks in `snex_jit_NodeLibrary.cpp`; keep compiler-side type registration in `hi_snex`.
- [x] Add a separate native builtin map next to the node map; move fixed wrappers for locks, modulation, events, ramps, samples, external data/functions, and dynamic process data to `hi_dsp_library`. Register and parity-check every default pointer-bearing import outside Console, including Math. Keep compiler type metadata in `hi_snex`.
- [x] Audit selected data/container/wrap registrations and compile representative `core::midi` and `wrap::fix_block` specializations. No new fixed-label entries appear in `Compiler::getFunctionMap()`. Leave program-specific callback pointers for artifact import/literal validation in Stage 3.
- [x] Compare labels and pointer identity across all default non-Console entries and registered core/math/fx nodes; reject unclassified default entries, duplicate labels with different pointers, and unsupported node variants.
- [x] Run the full playground suite, including JIT and interpreter overrides, and review the fixed native registry boundary before switching callers.

### Stage 2: shared lazy registration

- [x] Add idempotent factories keyed by node identity and voice specialization, including distinct IDs for mono-only node aliases instantiated with different voice counts. Requests initialize per-specialization immutable metadata lazily; concurrent registration on one map is synchronized.
- [x] Cache parameter names and static callback pointers after one temporary heap construction per specialization. Store `sizeof(T)` and `alignof(T)` without a compiler-owned node; preserve `StructType` size and alignment finalization and test representative parameter stability.
- [x] Make `LibraryNode<T>` consume the same cached registry for callbacks, setters, and constructors/destructors; remove its eager object. Verify repeated independent compilations, pointer/label parity, size, parameter signatures, and channel callbacks. Compiler type registration remains at its existing point, so the MIR map snapshot timing is unchanged.
- [x] Run focused integration and full playground suites with default, JIT, and interpreter backends; review cached metadata lifetime and retire the redundant compiler-side pointer path. The maintainer still needs to validate HISE targets.

### Stage 3: callback-free binary MIR replay

The first .snob implementation is in `hi_snex/snex_mir_runtime/`. Its versioned
little-endian header contains a SHA-256 source hash, ordered optimization and
included-library IDs, callback requirements, native node specializations with
size/alignment, imported labels, function names/signatures, root-data layout,
channel capacity, MIR/ABI versions, and a checksum over metadata plus the zstd
payload. The artifact codec bounds metadata, compressed bytes, and decoded MIR
before allocating or invoking MIR. It uses no compiler types in its runtime
header. Callback requirements are representable but cannot yet be produced
from the backend autolink list or linked in Stage 3.

The exporter currently accepts callback-free `math`, `core`, and `fx` programs,
rejects Console without opt-in `NoDebugCalls`, bound object imports, pointer
values in MIR data, and non-32-bit integer literals that might embed process
addresses. Programs including `data`, `container`, or `wrap` are conservatively rejected
pending relocation/audit. This is a safe subset, not complete pointer-literal
relocation. The playground supports per-file `--compile` and `.snob` `--run`.
The Python playground script can now export sibling `_win.snob` or `_mac.snob`
artifacts for supported scalar `.h` fixtures and verify both when present
against each fixture's metadata. The platform suffix only identifies the
producer for test reporting; the runtime does not reject a different CPU. Windows-produced
`for_loop` and `portable_mir_debug` artifacts ran successfully on Apple Silicon,
including the `NoDebugCalls` case. Native import and broader fixture portability
still need cross-platform validation. On Windows, the batch exporter now
produces 191 artifacts and conservatively rejects 118 more eligible fixtures;
all 191 produced artifacts replay against their metadata on Windows. The
remaining 87 fixtures have unsupported metadata or argument/result types.
The batch run exposed null function-class entries, trailing MIR labels, late
constant data, and interrupted MIR reads; these now have guarded map lookup,
binary read/write fixes, and regression tests. Export and replay additionally
reject indirect MIR calls and computed jumps before module loading or JIT
compilation. This DSP policy is defense in depth, not a memory sandbox; the
MIR reader runs first and permitted memory operands remain unrestricted. Re-export artifacts with the
updated binary writer before testing them on macOS. The runtime has not yet
been validated in an `HISE_INCLUDE_SNEX=0` build.

- [x] Add bounded, versioned .snob metadata and zstd codec with corruption tests and a source hash.
- [x] Add callback-free binary MIR write/read/link parity for scalar and native-node test cases.
- [x] Add per-file playground `--compile --input --output` and `--run --file:*.snob --args`, with optional source-hash and channel checks.
- [x] Add script-driven platform-suffixed `.snob` export and metadata-based scalar verification of both producer platforms, skipping unsupported fixture types and reporting coverage.
- [ ] Export validated, compressed binary MIR artifacts without live addresses for the complete supported callback-free subset; audit program-specific literals and layout contracts.
- [ ] Load and link artifacts without the SNEX compiler or text scanner using an instance-safe resolver; validate the minimal-only build.
- [ ] Add opt-in `NoDebugCalls`, conditional Console imports, and portability checks for object literals and imports.
- [ ] Test binary parity, execution, channel capacity, symbols, and corrupt artifacts in the supported callback-free suite.
- [ ] Run the full playground suite and review the artifact format and runtime module boundaries.

### Stage 3a: expression reuse

- [ ] Export and load artifacts for both expression `get()` signatures and native math imports.
- [ ] Integrate frontend expression-node registration, artifact lookup, and clear errors for unsupported edits.
- [ ] Verify backend editing and exported networks with maintainer builds.

### Stage 4: per-instance HiseScript bindings

- [ ] Export named callback and object bindings instead of process addresses.
- [ ] Implement `PortableMirSnexObject` linking at `finaliseRuntimeCallables()` with stable per-instance storage.
- [ ] Test signatures, reinitialization, lifetime, two-instance isolation, and previously skipped callback cases.
- [ ] Review HiseScript integration with maintainer backend and frontend validation.

### Stage 5: project artifacts and plugin export

- [ ] Generate and validate project `.jit` files, including freshness and callback contracts.
- [ ] Select `.jit` explicitly in backend and frontend factories; embed only required artifacts.
- [ ] Verify the supported portable suite and request maintainer backend, frontend, plugin, and project DLL builds.
- [ ] Review end-to-end export and the generated-C++ fallback policy.

### Deferred SNEX diagnostics (not a portable MIR prerequisite)

- [ ] In a future shadow-parse diagnostic pass, warn about `ExternalData.referBlockTo()` calls without an established `DataReadLock` guard or write-locked callback context. A lock declaration alone is insufficient: account for `if (auto lock = DataReadLock(...))`, guard lifetime, and the callback's write-lock contract. Treat this as a conservative diagnostic, not proof of runtime lock ownership. Do not add per-thread tracking to `SimpleReadWriteLock` or a realtime interpreter ownership check for this task.

### Playground verification support

- [x] Preserve both C++ `DataReadLock` constructors' existing lock behavior. Rename the flag to `waitForLock`, flip the SNEX JIT wrapper to match, and test both C++ overloads and the JIT wrapper under write-lock contention. Existing SNEX behavior changes: false now tries, true waits.
- [x] Add `--backend:JIT` and `--backend:interpreter` to the playground unit-test CLI and build script. These override defaults, not explicit backend selections.
- [x] Get core/math/fx node-owned parity green and run the full playground suite with both default-backend overrides.
- [x] Get parity green for all fixed native imports in the registered node and default builtin maps before stage 1 review. Program-specific wrapper literals remain an artifact-export validation task.

## Delivery milestones and verification loop

Keep unrelated unstaged work intact. The experimental `NodeLibraryFunctionMap`
was retired once the node-owned parity test passed. Within a playground-verifiable milestone,
write a focused failing test, implement the smallest change that makes it
pass, run the relevant playground test groups, then run the full SNEX
playground suite. Only request maintainer review at the milestone gate, unless
an architectural decision or a build blocker requires an earlier answer.

1. Native registry parity (stage 1): start with red label-and-pointer parity
   tests against `Compiler::getFunctionMap()`. Finish the lightweight
   registry and run the complete playground suite. Review gate: registry
   boundary, exact coverage, and parity results before switching callers.
2. Shared lazy registration (stage 2): make `LibraryNode<T>` use the same
   registry; test first-use construction, repeated compilations, sizes,
   setters, and channel callbacks. Run the complete playground suite.
   Review gate: caching lifetime and behavior before retiring the old path.
3. Binary MIR replay (stage 3): test writer, header errors, read/link,
   callback-free execution, and `NoDebugCalls` in the playground. Run focused
   and complete suites on the existing backend, plus the supported portable
   subset. Portable-only skips for Console and bound Host/HiseScript cases
   must be explicit, explained, and tracked for re-enabling, not achieved by
   removing or commenting out existing tests. Review gate: artifact format,
   error handling, and portable runtime module boundaries.
4. Expression reuse (stage 3a): verify the two `get()` signatures and native
   math imports in playground tests first. Network registration, editing,
   and uncompiled-network export require maintainer HISE builds; the
   playground cannot establish frontend/export correctness. Review gate:
   backend/frontend expression-node integration and exported network tests.
5. Runtime bindings (stage 4): test relocatable, per-instance bindings with
   a fake callback host in the playground; run the complete supported
   portable suite. Then integrate `PortableMirSnexObject` with real
   `ScriptSnexObject` and request maintainer backend/frontend validation.
   Review gate: callback lifetime, cross-instance isolation, and HiseScript
   `onInit`/`finalise()` behavior. Re-enable portable callback tests here.
6. Project export (stage 5): add project `.jit` production and lookup, blob
   embedding, and frontend factory selection. Run playground artifact tests;
   request maintainer backend, frontend, exported plugin, and project DLL
   builds. Review gate: end-to-end export, stale-artifact handling, and the
   generated-C++ fallback policy.

The only permitted build/test loop for agent-led SNEX work is
`tools/snex_playground/buildandtest.py` as documented in its README; it does
not authorize HISE builds. The maintainer performs HISE integration builds
and debugger unit-test runs. If a PDB-locked playground build fails, stop and
ask the maintainer to end the debugging session before retrying. Do not
remove or replace the workbench, change deliberate editor breakpoint/file
button UX, or use Git unless explicitly instructed.

## General verification and non-goals

- Compare both native label strings and pointer identity against today's MIR
  map before changing how `LibraryNode<T>` obtains its functions. Cover
  template specialization, complex argument suffixes, optional callbacks,
  setters, constructors, destructors, and unsupported channels explicitly.
- Test all errors as well as success: missing native symbols, a callback
  signature mismatch, invalid/corrupt binary, wrong artifact version,
  incorrect channel capacity, and expired per-instance bindings.
- Keep compilation/linking off the audio thread, use host-provided safe
  replacement boundaries, and do not invent a second external-data ownership
  model. Binary MIR is portable IR, not cached architecture-specific machine
  code; each instance generates its own machine code after binding.
- This plan does not implement the proposed HiseScript
  `setExternalData(reference, index)` API, migrate scriptnode wrappers to
  `CallWrapper`, or implement callable-session garbage collection.
