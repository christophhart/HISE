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

## M4 - Generate explicit runtime target forwarding for SNEX networks

- Reuse runtime target classification, resource hash resolution, nested node access paths and callback generation in `hi_snex/snex_cpp_builder/snex_jit_ValueTreeBuilder.cpp`.
- Determine the minimum headless metadata needed to expose equivalents of `PropertyIds::IsFixRuntimeTarget` and `PropertyIds::IsDynamicRuntimeTarget` without depending on HISE node registration.
- Resolve the relationship with `snex-scriptnode-metadata#C4.1` before relying on broader headless metadata availability.
- Generate explicit calls to interested nodes using the existing C++ callback signature.

### Acceptance

- Generated SNEX supports nested target nodes and forwards both connection and disconnection using the resolved node access paths.
- An equivalent handwritten network can implement the same callback directly.

- Sync progress: M4 is now active with no external blockers. Implementation and verification remain pending.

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
