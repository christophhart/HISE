# History - snex-runtime-targets

### Source-reported history

Source: `guidelines/proposals/snex-runtime-targets.md`.

The existing DLL architecture already decouples HISE-owned resources from DSP networks. Native dispatch follows `OpaqueNode::connectToRuntimeTarget()` through `wrap::node`, a generated network callback and native library nodes. The C++ generator identifies interested nodes using `IsFixRuntimeTarget` and `IsDynamicRuntimeTarget`. `ValueTreeBuilder` already resolves resource identifiers and nested access paths.

`SNEX_NODE()` and `SNEX_ANALYSER_NODE()` provide precedents for equivalent declarations across languages. The native global cable and its existing convenience macro are in `hi_dsp_library/dsp_nodes/RoutingNodes.h`; the neural network consumer is in `hi_dsp_library/dsp_nodes/MathNodes.h`.

`snex_compiler` already includes `hi_tools`, `hi_dsp_library` and `hi_snex`. Its existing `AudioCallbackSimulator` supports preparation, polyphonic context, MIDI events, external data, parameter automation and scenario execution.

The source reports missing SNEX runtime target integration, not completed implementation or verification.

## M2 - Integrate optional runtime target callbacks across SNEX execution backends

The SNEX-backed `OpaqueNode` implementation currently leaves `connectRuntimeFunc = nullptr;`. Native `OpaqueNode` already conditionally binds the callback when provided by the concrete node.


- implemented: Optional runtime target callback dispatch implemented across Interpreter, MIR and reloaded SNOB. Add/remove, pointer identity and missing or incompatible callback tests passed. Playground suite passed 1009/1009. Maintainer acceptance pending.

- archive: Wrapper registration and transformation share resolved method lookup. wrap::node exposes the callback only for supporting children. Existing typed SNOB metadata supports discovery without format changes; bool lowering and borrowed pointer forwarding required no backend changes.

- accepted: Maintainer signed off M2. Full Debug playground passed 1009 tests. Remove the temporary test registration hook in M3 when replacing the probe with the real global cable.

- Add `connectToRuntimeTarget` recognition and a `FunctionCollection` callback slot in the callable infrastructure referenced by `hi_dsp_library/snex_basics/snex_Callable.h`.
- Bind the callback for the Interpreter and MIR, and discover it after SNOB loading.
- Determine whether existing callable metadata supports SNOB discovery without an artifact format change.
- Implement SNEX forwarding through `wrap::node`, `SnexCallableObjectNode` and `OpaqueNode`, following the existing `setExternalData` infrastructure.
- Use `hi_dsp_library/node_api/nodes/OpaqueNode.h` and `hi_dsp_library/node_api/nodes/OpaqueNode.cpp` as the native binding and SNEX integration references.

### Acceptance

- The optional callback dispatches from `OpaqueNode` through `SnexCallableObjectNode` and `FunctionCollection` to native library nodes under the Interpreter, MIR and reloaded SNOB.
- Networks without the callback retain the existing optional native node convention.

## M1 - Register the opaque native runtime connection type

- accepted: Register the opaque native runtime connection type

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
