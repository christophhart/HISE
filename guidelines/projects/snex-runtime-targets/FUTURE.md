# Outstanding work - snex-runtime-targets

### Initialization review

- The source is an architectural proposal without a numbered execution roadmap or explicit milestone boundaries. The generated milestones group its identifiable local deliverables; their ordering does not establish hard prerequisites.
- Ownership of the headless metadata catalogue changes relative to `snex-scriptnode-metadata#C4.1` is unresolved. The local scope covers SNEX generation and identifying the necessary metadata contract, not assuming delivery of the external catalogue.
- The precise scope of native consumer registration beyond the global cable and minimal modulation proof is unspecified. Real neural network integration is deferred, and standalone neural emulation is explicitly excluded.

### Outstanding notes

- M3 source-level feasibility probe recorded below and in SPEC.md. No execution proof yet; keep milestone order.
- M4 builds on accepted `snex-network-to-snob#M5`. Coordinate the minimum classification with `snex-scriptnode-metadata#C4.1` without waiting for it: C4.1 follows R.
- `snex#R` requires M8 acceptance. Share the evidence with `snex-snob-project-integration#M8` and coordinate per-instance state with `snex-mir-instance-pointers`; neither is a prerequisite.
- Optional synthetic cable extensions include binary payloads, automation and outgoing value capture.
- Comprehensive modulation coverage, polyphonic lifecycle behaviour and real neural network integration are possible extensions beyond the representative architectural proof.
- A `Macro` target enum entry exists, but no active consumer has been identified.

## M1 - Register the opaque native runtime connection type

### Interview progress
- Decision: Maintainer selected AAA in chat. Restrict borrowed references to const-reference parameters and direct forwarding, without local aliases. Enforce using a reusable opt-in referenceOnly native type property. Verify misuse rejection and Interpreter/MIR pointer identity in M1; complete host dispatch and SNOB reload in M2.
- Review: Register runtime_target::connection as an opaque native type with matching ABI. Implement a reusable referenceOnly property checked before backend lowering, including inferred types. Permit only const-reference parameters and direct forwarding, including to helpers. Reject local aliases, construction, copies, storage, returns and inspection. Verify invalid-use diagnostics and same-address forwarding in Interpreter and MIR. M2 covers OpaqueNode dispatch and reloaded SNOB.
<!-- end interview progress -->


- Register `runtime_target::connection` as an opaque native complex type in `hi_snex/snex_library/snex_ExternalObjects.cpp`, using `ExternalData` as a registration precedent.
- Determine how to enforce reference-only usage across all execution backends while preserving native ABI, size and alignment where required.
- Establish whether pointer identity can be preserved throughout the complete callback path.

### Acceptance

- SNEX can receive and forward the native connection as a const reference at the same address.
- Construction, copying, member access, function pointer inspection and persistent storage are unavailable.

## M2 - Integrate optional runtime target callbacks across SNEX execution backends

- Add `connectToRuntimeTarget` recognition and a `FunctionCollection` callback slot in the callable infrastructure referenced by `hi_dsp_library/snex_basics/snex_Callable.h`.
- Bind the callback for the Interpreter and MIR, and discover it after SNOB loading.
- Determine whether existing callable metadata supports SNOB discovery without an artifact format change.
- Implement SNEX forwarding through `wrap::node`, `SnexCallableObjectNode` and `OpaqueNode`, following the existing `setExternalData` infrastructure.
- Use `hi_dsp_library/node_api/nodes/OpaqueNode.h` and `hi_dsp_library/node_api/nodes/OpaqueNode.cpp` as the native binding and SNEX integration references.

### Acceptance

- The optional callback dispatches from `OpaqueNode` through `SnexCallableObjectNode` and `FunctionCollection` to native library nodes under the Interpreter, MIR and reloaded SNOB.
- Networks without the callback retain the existing optional native node convention.

## M3 - Represent fixed resource hashes and register native runtime target consumers

- Introduce the shared `SN_RUNTIME_TARGET(hash)` declaration mechanism, referencing `hi_snex/snex_public/snex_jit_GlobalScope.cpp` and `hi_dsp_library/dsp_nodes/RoutingNodes.h`.
- Resolve the SNEX expansion and determine whether `hi_snex/snex_library/snex_jit_ParameterTypeLibrary.cpp` can extract the constant hash without additional compiler functionality.
- Evaluate a compile-time descriptor and shared precompiled native implementation with an internal stored-hash indexer. Establish whether it preserves all fixed-indexer semantics.
- Register the relevant native consumers, including the global cable and modulation nodes needed for the architectural proof.
- Verify the internal `parameter::snex` dispatch design in SPEC.md with two nested placements of the same type, distinct receivers, immediate delivery during registration and clean disconnection.

### M3 probe - source findings

- `snex_ExternalObjects.cpp` already resolves a concrete `StructType` in `CallbackTransformer`. Reuse that inspection pass. `VariadicHelpers::getFunction` in `snex_jit_TemplateClassBuilder.cpp` resolves each `get<I>()` using the variadic member ID and `WrapBuilder::InnerData`. Build a small placement visitor around that logic; verify inherited chains and wrapper stopping rules. Diagnostics `UriLocationTree` can carry type information but is not needed to reconstruct the hierarchy. No general compiler extension identified for traversal.
- `snex_jit_ParameterTypeLibrary.cpp` stores a target pointer and inlines a guarded setter, not a callable. Generate a typed root function per placement. Add distinct internal discovery to `snex_Engine.cpp`, `snex_MirObject.cpp` and `SnobCallableObject.cpp`, including safety checks and exclusion from public callable listings. `snex_InterpreterFunction.cpp` rejects reentry into an active function.
- `SnobSourceInterface.cpp` can describe typed global `void(double)` functions, but `SnobSignature.h` excludes raw pointer returns. Do not rely on an adapter-address getter. Probe a generated binder taking a named binding context by reference and installing each live callback via a native helper. Verify typed ABI, imports, lifetime and SNOB reload before claiming format compatibility. No live addresses in artifacts.

### Acceptance

- Different logical template declarations can retain distinct resource identities without requiring a separately compiled native C++ specialization for every hash.
- Fixed targets retain mandatory connection semantics.
- Global cable declarations support both `parameter::empty` and a nonempty parameter chain such as `parameter::plain<math::mul<1>, 0>`.

## M4 - Generate explicit runtime target forwarding for SNEX networks

- Reuse runtime target classification, resource hash resolution, nested node access paths and callback generation in `hi_snex/snex_cpp_builder/snex_jit_ValueTreeBuilder.cpp`.
- Determine the minimum headless metadata needed to expose equivalents of `PropertyIds::IsFixRuntimeTarget` and `PropertyIds::IsDynamicRuntimeTarget` without depending on HISE node registration.
- Resolve the relationship with `snex-scriptnode-metadata#C4.1` before relying on broader headless metadata availability.
- Generate explicit calls to interested nodes using the existing C++ callback signature.

### Acceptance

- Generated SNEX supports nested target nodes and forwards both connection and disconnection using the resolved node access paths.
- An equivalent handwritten network can implement the same callback directly.

## M5 - Add synthetic global cable providers to standalone simulation

- Extend `AudioCallbackSimulator` in `hi_snex/snex_cli/snex_CommandLineRunner.cpp` with a lightweight `source_base` cable provider.
- Provide a cable ID hash, connected target list, current value, value broadcasting and send-back handling.
- Exercise the native global cable through the standalone runtime target protocol.

### Acceptance

- Standalone simulation demonstrates bidirectional communication, recursion protection, fan-out and disconnection without running HISE.

## M6 - Supply signal-based modulation targets in standalone simulation

- Extend `AudioCallbackSimulator` with a minimal synthetic provider that supplies successive control-rate buffers through `modulation::SignalSource`, referenced in `hi_dsp_library/node_api/helpers/modulation.h`.
- Support global modulation and external modulation chains through shared provider infrastructure with different target hashes and slot configurations.
- Determine fixture configuration syntax and how to represent per-event values, polyphonic voice state and envelope resets.
- Evaluate selecting every Nth sample on the absolute signal timeline as the initial downsampling strategy.

### Acceptance

- Existing audio-rate test signals supply modulation data at `sampleRate / HISE_CONTROL_RATE_DOWNSAMPLING_FACTOR`.
- Buffer positions remain aligned with audio processing across variable block sizes and event subdivisions.
- Native modulation nodes interpret and apply the supplied signal.

## M7 - Integrate instance-local runtime connections with HISE lifecycle management

- Integrate host resource enumeration and connection lifecycle handling using `hi_core/hi_core/MainController.cpp` and `hi_core/hi_modules/hardcoded/HardcodedModuleBase.cpp` as references.
- Apply the existing hardcoded module lifecycle ordering to SNEX instance creation, replacement, preparation and destruction.
- Determine how failed replacement preserves or restores existing connections.
- Preserve SNOB validation against unbound process-local dependencies.

### Acceptance

- A real HISE connection supports clean replacement and teardown without stale subscribers or invalid connections.
- A replacement source with the same hash is connected only after explicit disconnection of the previous source.
- Fixed targets receive required connections before preparation, and registration-time value delivery reaches initialized nodes.
- Independent and reloaded instances receive fresh connections without sharing live connection state.

## M8 - Verify runtime target integration across handwritten, generated and deployed networks

- Assemble representative equivalent network fixtures using the existing XML/DSL conversion infrastructure where applicable.
- Exercise the integration across standalone simulation and HISE deployment, using offline replay to verify behavioural equivalence.
- Document the architectural implications for the SNEX prototype review and experimental guard retirement (`R`).

### Acceptance

- Cover a handwritten SNEX network containing a global cable and an equivalent generated network with nested target nodes.
- Cover a synthetic cable provider in `snex_compiler` and a minimal signal-based modulation provider.
- Exercise Interpreter, MIR and reloaded SNOB execution.
- Demonstrate a real HISE connection with clean replacement and teardown.
