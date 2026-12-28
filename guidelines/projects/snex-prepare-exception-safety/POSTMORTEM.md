# Retrospectives - snex-prepare-exception-safety

## 2026-12-28 - Completed

### Closure assessment

All four milestones have explicit maintainer acceptance in `PLAN.md` and `HISTORY.md`. M2's pending interview marker does not override its sign-off.

The project met its North Star for explicit preparation validation: native nodes report failures without unwinding through generated SNEX frames, and hosts retain diagnostics and recovery behavior. This is not a guarantee against arbitrary third-party exceptions or allocation failures. Live host verification remains incomplete.

### Minimal usage

Excerpt from `hi_snex/unit_test/snex_jit_SnexComplexTests.cpp:1077-1087`, `scoped-prepare-errors`.

Prerequisites and omitted setup: the fixture aliases `Error` to `scriptnode::Error` and `Scope` to `PolyHandler::ScopedPrepareError`. It creates `PrepareSpecs ps { 48000.0, 64, 2 };`, sets `ps.voiceIndex = &handler;` and establishes `Scope parent(&handler);` with `const auto& errors = parent.getErrors();`. The surrounding test harness and unrelated assertions are omitted.

```cpp
{
    Scope child(&handler);
    expect(!child.isOutermost() && &child.getErrors() == &errors);
    ps.reportError(Error::ChannelMismatch, 2, 1);
    ps.reportError(Error::IllegalBlockSize, 64, 0);
}
expectEquals(errors.getNumErrors(), 2);
expect(errors[0].error == Error::ChannelMismatch && errors[0].expected == 2 && errors[0].actual == 1);
expect(errors[1].error == Error::IllegalBlockSize);
```

Both diagnostics survive child scope exit in order, preserving their values. A fresh outer scope starts empty.

### Architecture and proposal disposition

The original proposal's source-level migration was adopted. Reusing `PrepareSpecs::voiceIndex` avoided adding a transport field or static thread-local state. Disabled polyphony still permits reporting. A null handler silently ignores reports; a valid handler without a destination asserts in Debug and otherwise ignores them. The implementation follows the `PrepareSpecs` ABI requirement, although binary compatibility was not independently measured. (`snex_Types.h:809-835,1028-1031`; `Error.cpp:34-105`.)

The proposal's open design questions received explicit decisions:

- **Destination ownership:** M2 superseded M1's nested first-error forwarding with one outermost collector. It retains the first 16 diagnostics in order and counts every report. Per-node first-error attribution remains independent of global storage capacity. (`Error.h:108-174`; `Error.cpp:34-105`.)
- **Control flow:** independent siblings continue. `ScopedErrorDetector` compares report counts around dependent work, including after storage fills. A scope-wide `hasError()` alone cannot distinguish a failed child from an earlier failed sibling. (`duplicate.h:363`; `OpaqueNode.cpp:150`; `Error.h:108-174`.)
- **Execution boundaries:** nested SNEX calls report without throwing. Only the outer native host may throw the first diagnostic after generated code returns. Failed instances suppress reset and processing until successful preparation. The CLI returns before processing on host failure. (`NativeNodeFunctionMap.h:249-276,309,325,390`; `snex_CommandLineRunner.cpp:1288-1298`.)
- **Native diagnostics:** hosts retain the first stored preparation error per visible node or compiled wrapper, preserve unrelated errors and clear preparation failures on recovery. Local edits and setter-driven preparation need their own scopes. (`DspNetwork.h:122-142`; `DspNetwork.cpp:3132`; `NodeBase.cpp:140`; `NodeContainerTypes.h:501`.)
- **Concurrency:** one preparing thread per handler is a caller obligation. Synchronous nesting and parallel preparation on separate handlers are permitted. Debug detection is not release synchronization. M1 found that existing module locks do not establish this invariant, but did not demonstrate concurrent preparation in a supported workflow. (`HISTORY.md`, M1; `Error.cpp:34-105`.)

### Deviations and rejected approaches

The original runtime-target catch workaround protected selected paths but left other native validators exposed. M2 extracted cable validation early; M4 completed the migration and restored ordinary native prepare registration. `NoGlobalCable` now reports at its source. Adding `noexcept` or catching outside generated frames would not repair missing MIR unwind information. (`NativeNodeFunctionMap.cpp:66`; `RoutingNodes.h:1191`; `HISTORY.md`, M2/M4.)

The nested regression used two missing mandatory cables rather than a callback mismatch. This exercised sibling collection and recovery without taking over callback validation from `snex-compiler-usability#M2`.

The project deliberately retained the defensive third-party DLL boundary. Typed exceptions preserve their values; unknown exceptions become `InitialisationError`. Shared collection replaced DLL error polling. Unlike the standing `PrepareSpecs` ABI requirement, project DLL compatibility changed intentionally: version 14 requires re-export. (`prototypes.h:326`; `OpaqueNode.h:458`; `OpaqueNode.cpp:702`.)

M4 resolved the proposal's FFT uncertainty without introducing generic SNEX exception transport. Invalid settings retain their last valid values and are reported on explicit preparation until individually corrected. Generated child preparation also checks that rebuilding produced fresh spectral specifications. (`FFTWrapper.cpp:48-139`; `snex_FFTBridge.h`; `snex_jit_FFTLibrary.cpp::addChildPrepare`.)

### Implementation obstacles and lessons

Exceptions previously stopped dependent work implicitly. Replacing a throw with a report and local return was insufficient: unconditional child resets and generated FFT callbacks could still consume failed preparation state. The durable rule is to check for new failures at each dependency boundary, not simply at the network root.

Likewise, preparation is not confined to `DspNetwork::prepareToPlay()`. Graph edits and synchronous configuration changes exposed additional entry points. Collector ownership must follow actual execution paths, while caller serialization remains a separate responsibility. (`HISTORY.md`, M1-M4 implementation reflections.)

### HISE tool friction

M1's `interview_step` rejected a question batch because it found no writable step. The fallback questionnaire required manual consolidation. This was project-review tooling friction, separate from the runtime safety and host integration obstacles. (`HISTORY.md`, M1 dogfooding friction.)

### Verification and limits

M4 records 1012 passing Debug playground cases. The earlier 1009-case result belongs to the precursor runtime-target workaround, not this migration.

- `snex_jit_SnexComplexTests.cpp:1043-1101` covers handler availability, nesting, 20 reports with 16 retained, clean retries and Debug thread eligibility.
- `snex_jit_SnexComplexTests.cpp:1108-1202` covers DLL helper translation, visible-node attribution, native validation and recovery.
- `snex_jit_SnexComplexTests.cpp:1420-1464` covers nested mandatory-cable failures, preserved values, blocked frame processing and recovery across the SNEX regression paths.
- `snex_jit_SnexFFTTest.cpp:497-518` covers repeated invalid settings and independent corrections. Native FFT coverage exists in `wrapper_tests.cpp:314-366`.

The playground exercised the DLL helper, not a loaded DLL. M3/M4 explicitly left live HISE, DLL loading and host-only diagnostic checks unverified by the agent. No tests were rerun for this review. Acceptance rests on recorded maintainer decisions, not inferred test coverage.

### Ownership and knowledge transfer

`snex-runtime-targets#M3` supplied the original transport and workaround. Its broader migration proposal was adopted and completed by `snex-prepare-exception-safety#M1-M4`; it is not outstanding runtime-target work. `snex#R` retired experimental guards independently. The recommended sequencing was not an established dependency.

`snex-compiler-usability#M2` explicitly adopted the preparation contract in its `SPEC.md:34`. The prerequisite is delivered, but callback mismatch integration, diagnostic wording and deployment validation remain consumer work, with no recorded implementation acceptance. M1 callback discovery was independent. (`snex-compiler-usability/FUTURE.md:19-42`; `dependencies.json:448-453`.)

For knowledge transfer, the source owner is `snex-prepare-exception-safety#M2/M3`. Its shared-collector, outer-host error and retry rules belong in the consumer's `guidelines/projects/snex-compiler-usability/SPEC.md` alongside the existing adoption decision. The DLL re-export requirement and FFT behavior are already recorded in this project's `SPEC.md`. No original local design question remains unresolved.

### Possible follow-ups

- Verify that a loaded version 13 project DLL is rejected and a re-exported version 14 DLL loads successfully.
- Exercise nested failure attribution and successful processing recovery in live ScriptFX and polyphonic HISE networks.
- Run the native HISE WrapperTests FFT preparation cases, including independent correction of invalid settings.
- Verify MIDI-parent, convolution and Faust preparation diagnostics in a maintainer HISE build.
- Carry the shared-collector, outer-host error and retry contract from snex-prepare-exception-safety#M2/M3 into guidelines/projects/snex-compiler-usability/SPEC.md for consumer integration.
