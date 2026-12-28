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


## M3 - Represent fixed resource hashes and register native runtime target consumers

- accepted: Maintainer signed off M3 including the PolyHandler refinement. No static thread-local state. All 1009 Debug playground cases passed. Broader scriptnode prepare throw-site migration remains independent.

### Interview progress
- Decision: Prove the internal parameter::snex cable bridge first across Interpreter, MIR and reloaded SNOB. Exercise immediate registration delivery to two nested placements of the same type with distinct receivers before expanding coverage. Register core.global_mod, core.extra_mod and core.pitch_mod in M3 to cover both modulation target types and all three resource identifiers. Gate and matrix nodes are outside M3.
- Review: First prove synchronous, placement-specific cable delivery and clean disconnection across all three backends, including fresh instance-local bindings after SNOB reload. Keep internal callbacks separate from public parameters and preserve explicit forwarding. Use SN_RUNTIME_TARGET(hash) with mandatory fixed semantics. Replace the M2 probe and remove the test hook as soon as the real cable is registered. Then cover core.global_mod, core.extra_mod and core.pitch_mod. The typed binder and hash storage are implementation hypotheses to verify, not established ABI decisions.
<!-- end interview progress -->


- Introduce the shared `SN_RUNTIME_TARGET(hash)` declaration mechanism, referencing `hi_snex/snex_public/snex_jit_GlobalScope.cpp` and `hi_dsp_library/dsp_nodes/RoutingNodes.h`.
- Resolve the SNEX expansion and determine whether `hi_snex/snex_library/snex_jit_ParameterTypeLibrary.cpp` can extract the constant hash without additional compiler functionality.
- Evaluate a compile-time descriptor and shared precompiled native implementation with an internal stored-hash indexer. Establish whether it preserves all fixed-indexer semantics.
- Register the relevant native consumers, including the global cable and modulation nodes needed for the architectural proof.
- Verify the internal `parameter::snex` dispatch design in SPEC.md with two nested placements of the same type, distinct receivers, immediate delivery during registration and clean disconnection.

### M3 sidecar - retire the M2 test hook

Keep `registerTestTypes` until `routing::global_cable` is available in SNEX. As soon as it is registered, replace `TargetProbe` in `SnexComplexTests::testRuntimeTargetDispatch` with the real cable and a minimal test source. Remove the thread-local hook and its invocation from `snex_ExternalObjects.cpp` and the scoped installer from the test. Do not wait for M5 simulation.

### M3 probe - source findings

- `snex_ExternalObjects.cpp` already resolves a concrete `StructType` in `CallbackTransformer`. Reuse that inspection pass. `VariadicHelpers::getFunction` in `snex_jit_TemplateClassBuilder.cpp` resolves each `get<I>()` using the variadic member ID and `WrapBuilder::InnerData`. Build a small placement visitor around that logic; verify inherited chains and wrapper stopping rules. Diagnostics `UriLocationTree` can carry type information but is not needed to reconstruct the hierarchy. No general compiler extension identified for traversal.
- `snex_jit_ParameterTypeLibrary.cpp` stores a target pointer and inlines a guarded setter, not a callable. Generate a typed root function per placement. Add distinct internal discovery to `snex_Engine.cpp`, `snex_MirObject.cpp` and `SnobCallableObject.cpp`, including safety checks and exclusion from public callable listings. `snex_InterpreterFunction.cpp` rejects reentry into an active function.
- `SnobSourceInterface.cpp` can describe typed global `void(double)` functions, but `SnobSignature.h` excludes raw pointer returns. Do not rely on an adapter-address getter. Probe a generated binder taking a named binding context by reference and installing each live callback via a native helper. Verify typed ABI, imports, lifetime and SNOB reload before claiming format compatibility. No live addresses in artifacts.

### Acceptance

- Different logical template declarations can retain distinct resource identities without requiring a separately compiled native C++ specialization for every hash.
- Fixed targets retain mandatory connection semantics.
- Global cable declarations support both `parameter::empty` and a nonempty parameter chain such as `parameter::plain<math::mul<1>, 0>`.

- The M2 dispatch fixture uses the real global cable without `registerTestTypes`. Retain add/remove, address identity, and absent or incompatible callback coverage across Interpreter, MIR and reloaded SNOB.

- Sync progress: The M1 native receiver required UseMirLabels to resolve typed MIR imports. Check this setting when registering native cable adapters.


## M4 - Generate explicit runtime target forwarding for SNEX networks

- accepted: Maintainer signed off after reviewing C++ path isolation. Full Debug playground passed 1009 tests. No SNOB format change required.

- Reuse runtime target classification, resource hash resolution, nested node access paths and callback generation in `hi_snex/snex_cpp_builder/snex_jit_ValueTreeBuilder.cpp`.
- Determine the minimum headless metadata needed to expose equivalents of `PropertyIds::IsFixRuntimeTarget` and `PropertyIds::IsDynamicRuntimeTarget` without depending on HISE node registration.
- Resolve the relationship with `snex-scriptnode-metadata#C4.1` before relying on broader headless metadata availability.
- Generate explicit calls to interested nodes using the existing C++ callback signature.

### Acceptance

- Generated SNEX supports nested target nodes and forwards both connection and disconnection using the resolved node access paths.
- An equivalent handwritten network can implement the same callback directly.

- Sync progress: M4 is now active with no external blockers. Implementation and verification remain pending.


## M5 - Add synthetic global cable providers to standalone simulation

- accepted: Maintainer signed off on standalone global cable simulation and verification.

- Extend `AudioCallbackSimulator` in `hi_snex/snex_cli/snex_CommandLineRunner.cpp` with a lightweight `source_base` cable provider.
- Provide a cable ID hash, connected target list, current value, value broadcasting and send-back handling.
- Exercise the native global cable through the standalone runtime target protocol.

### Acceptance

- Standalone simulation demonstrates bidirectional communication, recursion protection, fan-out and disconnection without running HISE.


## M6 - Supply signal-based modulation targets in standalone simulation

- accepted: Maintainer signed off on standalone time-variant modulation simulation including 1x through 16x oversampling.

- Extend `AudioCallbackSimulator` with a minimal synthetic provider that supplies successive control-rate buffers through `modulation::SignalSource`, referenced in `hi_dsp_library/node_api/helpers/modulation.h`.
- Support global modulation and external modulation chains through shared provider infrastructure with different target hashes and slot configurations.
- Implement the approved M6 contract in SPEC.md: time-variant control-rate buffers only, no voice-dependent sources. Use RuntimeTargets.GlobalModulators, ExtraModulators and PitchModulation.
- Add Signal.mod(input) sampling from zero at the DSP control rate. Validate lengths against ceil(host render length * oversampling / N) before rendering. Preserve absolute phase across subdivisions.

### Acceptance

- Existing audio-rate test signals supply modulation data at `hostSampleRate * oversampling / HISE_CONTROL_RATE_DOWNSAMPLING_FACTOR`.
- Buffer positions remain aligned with audio processing across variable block sizes and event subdivisions.
- Native modulation nodes interpret and apply the supplied signal.


## M7 - Integrate instance-local runtime connections with HISE lifecycle management

- accepted: Maintainer accepted after live HISE 4.9.7 Demo Project verification. Temporary M7Check Script FX and M7Probe graph verified 0.375 initial delivery, live updates, two receivers in series, recompilation, missing mandatory hash 2349136 stopping processing, and successful recovery. Interpreter -> MIR -> Interpreter preserved current values 0.875 and 0.65625 before further events. Maintainer observed RuntimeTargets (1) after switches and none after unload; post-unload cable send succeeded. Temporary probe removed. Debug playground passed 1009 tests. HISE unit-test flag not enabled. Broader modulation and deployment proof remains for M8.

### Interview progress
- Review: M7 interview decisions so far: Cover interactive graph sessions, project SNOB placements and hardcoded SNOB modules, not legacy Workbench core.snex_node. Replay lastValue synchronously to each newly added shared native cable receiver before binary data, never on duplicate add. Fail closed on replacement compilation, SNOB loading or preparation errors: report immediately, disconnect old and candidate instances, stop affected network processing until a valid replacement; no rollback. Treat Interpreter/MIR switches as lifecycle transitions under existing voice suspension: disconnect while the old backend is selected, switch and refresh callables, rebind parameters, connect the selected backend, supply external data and prepare before resuming. Inactive backends must not retain subscriptions. Implementation not yet authorized.
<!-- end interview progress -->


- Integrate host resource enumeration and connection lifecycle handling using `hi_core/hi_core/MainController.cpp` and `hi_core/hi_modules/hardcoded/HardcodedModuleBase.cpp` as references.
- Apply the existing hardcoded module lifecycle ordering to SNEX instance creation, replacement, preparation and destruction.
- Determine how failed replacement preserves or restores existing connections.
- Preserve SNOB validation against unbound process-local dependencies.

### Acceptance

- A real HISE connection supports clean replacement and teardown without stale subscribers or invalid connections.
- A replacement source with the same hash is connected only after explicit disconnection of the previous source.
- Fixed targets receive required connections before preparation, and registration-time value delivery reaches initialized nodes.
- Independent and reloaded instances receive fresh connections without sharing live connection state.

- Sync progress: M7 is next with no reported external blockers. Implementation and verification remain pending.


## M8 - Verify runtime target integration across handwritten, generated and deployed networks

- accepted: Maintainer signed off on live HISE verification of generated and hardcoded SNOB cable delivery, replacement and teardown, global and processor-local modulation, and reused standalone evidence. CLI feedback tracked independently in hise-cli-test-feedback.md.

- Assemble representative equivalent network fixtures using the existing XML/DSL conversion infrastructure where applicable.
- Exercise the integration across standalone simulation and HISE deployment, using offline replay to verify behavioural equivalence.
- Document the architectural implications for the SNEX prototype review and experimental guard retirement (`R`).

### Acceptance

- Cover a handwritten SNEX network containing a global cable and an equivalent generated network with nested target nodes.
- Cover a synthetic cable provider in `snex_compiler` and a minimal signal-based modulation provider.
- Exercise Interpreter, MIR and reloaded SNOB execution.
- Demonstrate a real HISE connection with clean replacement and teardown.

### M8 verification record

Live HISE 4.9.7, Demo Project, hise-cli 0.9.5, 48 kHz stereo, 512 samples. Temporary probes removed.

- Reused M1-M7 evidence, not a fresh suite run. `runtime-target-dispatch` exercises handwritten and
  nested generated (`RuntimeTargets.xml`) consumers through Interpreter, MIR and reloaded SNOB,
  including initial values, updates, isolated bindings, explicit same-hash replacement and detach.
  M5/M6 `CableTimeline` and `ModTimeline` cover synthetic providers. M7 covers interactive cable gain,
  backend switches, failed preparation, recovery and unload. Equivalence is by observable target
  behaviour and each fixture's expected transfer function, not identical audio from different DSP.
- Compiled temporary M8Cable XML to an O3 SNOB and validated it. The nested M8Gain receiver drives
  math.tanh; Send drives M8Send. In a project placement, a unit impulse produced 0.3584 at 0.375
  and 0.7039 at 0.875. Two serial instances produced 0.5483 at 0.875 and 0.2270 at 0.5. After one
  removal the survivor produced 0.3584 at 0.375. Send reached 0.625. Maintainer observed one connection
  per cable after removing one placement and zero after host removal. Post-unload writes succeeded.
- HardcodedMasterFX loaded the same artifact. Offline sine renders at 0.75, 0.375 and 0.875 matched
  tanh(dry * value) within 1.5e-8 per sample. Send reached 0.6875. Deselect/reselect gave 1/0/1
  connections per cable. This tests consumer reload, not processor replacement or source identity.
- Handwritten Script FX probes multiplied the right reference channel by the native modulation signal
  on the left. With a global LFO at 20 Hz, MIR and Interpreter renders matched after the first eight
  samples; repeated Interpreter renders also varied within that first control interval.
- A first pitch probe reusing the global graph filename passed its input through the modulation node
  unchanged. Cause unconfirmed. A freshly named M8Pitch graph on the sine synth tracked 7 and 20 Hz
  pitch LFO settings, returned unity at zero intensity and resumed modulation on restoration.
- Extra slot 0 used a Combined root parameter and a manually added LFO. Bypass gave 0.75; enabled
  gave 0.4763 to 0.7498. After a UI adjustment bypass gave 0.504875 and enabled gave 0.3206 to 0.5048.
  Builder writes did not change the measured base and DSP queries still reported 0.75 after the UI
  edit. Treat control readback separately from audio verification; root cause not established.

For snex#R: the deployed artifact reused native providers without storing live bindings. Preserve
explicit forwarding, host-owned connection lifetimes, disconnect-before-replace and scoped prepare
errors when reviewing guard retirement. Standalone time-variant simulation does not establish voice or
host-chain semantics. No guard was retired here. Deployment evidence is reusable by
snex-snob-project-integration#M8; general processor replacement remains separate.


## _lifecycle - Project transitions

- 2026-12-28: Active -> Completed
