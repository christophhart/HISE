# History - snex-prepare-exception-safety

### Source-reported history

### Origin and existing workaround
The proposal is recorded in `guidelines/proposals/snex-prepare-exception-safety.md`. During `snex-runtime-targets` M3, a missing mandatory global cable connection correctly triggered `NoGlobalCable`, but the exception could not safely unwind through MIR-generated code because it lacks the required C++ exception-unwinding information. The resulting failure mode is process termination and is not specific to runtime targets.

`snex-runtime-targets` M3 introduced the existing error transport and catches `scriptnode::Error` inside SNEX-facing native wrappers for runtime target consumers. The wrappers forward errors through `PrepareSpecs::reportError()`, allowing the host-side C++ preparation wrapper to propagate the captured error outside generated code. The workaround was reported verified across Interpreter, MIR and reloaded SNOB, with all 1009 Debug playground tests passing. This does not establish verification of the broader migration.

### Handler availability
- Polyphonic DspNetwork: valid, enabled handler.
- Monophonic DspNetwork, including ScriptFX: valid, disabled handler. Tempo synchronization requires it independently of polyphony.
- `snex_compiler`: valid handler, enabled as required.
- `AudioCallbackSimulator`: handler supplied by the compiler.
- Direct API callers and playground fixtures: potentially null handler.

`PolyHandler` already supports voice selection and polyphony state, voice reset handling, tempo synchronization and scoped preparation error reporting.

## M1 - Define and test scoped PrepareSpecs error reporting

### Implementation reflection

#### Discoveries

- The runtime-target regression explicitly required nested isolation. It now verifies forwarding during host exception unwinding while retaining the original cable diagnostic across backends.
- SimpleReadWriteLock assumes rather than enforces a single writer. HardcodedSwappableEffect prepares replacements before acquiring its module lock, and some graph edits bypass DspNetwork::prepareToPlay(). Existing locks therefore do not establish preparation serialization, although no concurrent preparation was demonstrated in a supported workflow.

#### Dogfooding friction

- After opening M1 scope, interview_step rejected the question batch as no writable step. Used a regular questionnaire and saved the review separately, so individual answers needed manual consolidation.

#### Follow-ups

- M2 should revisit first-error storage and sibling abort in favor of collecting independent failures. Dependent operations such as obj.reset() in duplicate.h need a child-specific success check under either policy.

<!-- end implementation reflection -->

- accepted: Maintainer signed off M1 as delivered, including Debug-only single-writer diagnostics. Multiple-error collection is a follow-up for M2, not part of this implementation.

### Interview progress
- Review: Keep the first failure per destination. Restore the parent destination on nested scope exit and automatically forward the child failure without overwriting an earlier parent error. Provide a read-only PrepareSpecs::hasError() query. A valid handler without a destination asserts on report in Debug and otherwise ignores it; a null handler remains a silent no-op. Require a single preparing thread per PolyHandler, allow synchronous nesting and parallel preparations on independent handlers, and detect violations in Debug only. This is a caller invariant, not a guarantee of existing module locks. No release-time synchronization, static thread-local state or PrepareSpecs ABI change. Test scoped reporting, nesting, fresh retries, handler availability and single-writer diagnostics.
<!-- end interview progress -->


- Build on the existing `PolyHandler` transport. Decide error precedence, behavior without an installed destination and whether concurrent preparations may share a handler.
- Define how callers detect failure and how nested scopes pass failures to their owner while restoring the previous destination.

### Acceptance

- Focused tests cover multiple reports, nested scopes, missing destinations and enabled, disabled and null handlers. A fresh preparation starts clean.
- Document and verify the chosen concurrency policy without static thread-local state or a `PrepareSpecs` ABI change.

## M2 - Propagate nested SNEX failures and prevent processing

### Implementation reflection

#### Discoveries

- OpaqueNode::prepare also reset unconditionally after child preparation. Guarded it alongside duplicate.h. The CLI already returns on the outer host error before processing.

#### Deviations

- Used two missing mandatory cables for cross-backend nested failure coverage. Extracted shared cable validation early to remove the SNEX cable catch path without changing native host throws. Callback-specific validation remains with snex-compiler-usability#M2.

<!-- end implementation reflection -->

- accepted: Maintainer signed off shared collection, dependent work checks and SNEX host failure handling.

- Establish destination ownership for standalone SNEX, `snex_compiler` and `AudioCallbackSimulator`. Collect failures from independent siblings, skip dependent work on failed children and keep the failed instance out of processing.
- Exercise the contract needed by `snex-compiler-usability#M2` with a nested mismatch fixture. Callback discovery, signature validation and diagnostic wording belong to that consumer.

### Acceptance

- Across Interpreter, MIR and reloaded SNOB, the fixture reports through `PrepareSpecs` without a catch wrapper. The host receives the original type, expected and actual values.
- A later independent sibling can also report a failure. Processing does not run after failure, and a valid retry succeeds.
- Store the first 16 diagnostics in order. Verify that the total count and child-local detection continue beyond capacity.

## M3 - Preserve native host diagnostics and recovery

### Implementation reflection

#### Discoveries

- Local graph edits and oversampling parameter setters can trigger preparation outside DspNetwork::prepareToPlay. They need scopes at their own entry points, not only at the network root.

#### Follow-ups

- Verify version 13 rejection and version 14 loading, nested node attribution in ScriptFX and polyphonic HISE, and processing recovery after correcting a failed preparation in a maintainer build. The playground exercised the DLL catch helper, not a loaded DLL.

<!-- end implementation reflection -->

- accepted: Maintainer signed off native host diagnostics, recovery and DLL error transport. Live HISE and loaded DLL checks were not run by the agent.

### Interview progress
- Review: Show the first stored preparation error per failing node, attributed to the nearest visible node or compiled wrapper/module. Preserve unrelated diagnostics and resume processing only after successful reprepare. Guard dependent resets. Bump ProjectDll::DllUpdateCounter from 13 to 14 and require rebuilt DLLs. Retain the defensive catch inside the DLL prepare wrapper for third-party nodes: forward scriptnode::Error through PrepareSpecs::reportError with its original values, and map other exceptions to InitialisationError. Replace legacy DLL preparation error storage and host polling with the shared collector. Null handlers retain silent reporting. The DLL catch is not a fallback for exceptions crossing generated SNEX frames.
<!-- end interview progress -->


- Establish ownership and propagation boundaries for interpreted DspNetworks, compiled C++ networks, project DLLs and direct native callers. Decide how to support callers that currently catch errors without unwinding through generated code.
- Integrate failure handling into native containers and existing HISE network error presentation before changing shared validation sites.

### Acceptance

- Trace a nested failure through each host path with a destination. Verify that dependent work stops, processing stays disabled and a corrected preparation restores operation.
- HISE attributes the original diagnostic to the responsible node in both polyphonic and monophonic networks, including ScriptFX. Direct callers without a handler retain the documented silent behavior.

## M4 - Migrate native validation and remove SNEX catch wrappers

### Implementation reflection

#### Discoveries

- The generated FFT wrapper emitted child preparation unconditionally after engine rebuild. It now checks that the engine produced fresh spectral specs, and structural edits keep a scoped detector through generated child callbacks.
- An independent throw-site sweep found two missed Faust preparation errors, OldFaustVersion and IllegalFaustChannelCount. Because Faust shares validation between preparation and JIT compilation, the refinement separated validation from error delivery, using PrepareSpecs during preparation while retaining locally caught JIT diagnostics. Runtime verification still requires a Faust-enabled HISE build.

#### Follow-ups

- Run the HISE WrapperTests FFT preparation cases and verify MIDI-parent, convolution and Faust diagnostics in a maintainer build. The playground does not exercise all host-only paths.

<!-- end implementation reflection -->

Source-level investigation found that almost all explicit throw sites in `hi_dsp_library` belong to preparation-time validation. The original native throw sites remain unchanged despite the existing runtime target workaround.

- accepted: Maintainer signed off native validator migration, SNEX wrapper cleanup and deferred FFT validation. Debug playground passed 1012 cases; HISE-only checks not run by the agent.

### Interview progress
- Review: Migrate native prepare validators to report through PrepareSpecs and return locally. Guard dependent operations, keep independent siblings running, and remove redundant SNEX catch wrappers only after migrating their sources. Retain the defensive third-party DLL boundary and Error::throwError for compatibility. For FFT size, data format and window type, track invalid input in a local per-setting bitmask under the configuration lock. Retain the last valid configuration without throwing. A valid setter clears only its own bit even when the value is unchanged. At each explicit prepare, report outstanding invalid settings and return before rebuilding until corrected. Preserve the existing last-working-plan behavior for transient runtime reconfiguration. Test invalid settings, independent corrections, retries and native/SNEX failure paths.
<!-- end interview progress -->


- Audit preparation paths and replace throws at their source with reporting and immediate return. Cover runtime targets, sample rate, block size, channel count and mono/poly restrictions.
- Remove runtime target catch wrappers only after migrating their underlying validators. Distinguish unrelated setter throws from failures reachable during preparation.

### Acceptance

- Exercise each migrated error category and a valid configuration. Compare native and SNEX diagnostics where both paths exist.
- Reproduce missing mandatory cable `NoGlobalCable` without wrapper catches across Interpreter, MIR and reloaded SNOB. Recheck sibling collection, dependent work and recovery with migrated nodes.
- Account for remaining throw sites and verify no preparation validation exception can cross a generated frame.


## _lifecycle - Project transitions

- 2026-12-28: Active -> Completed
