# Retrospectives - snex-runtime-targets

## 2026-12-28 - Completed

### Outcome against the North Star

The project met the representative integration goal in the original proposal. Handwritten and generated SNEX networks can use HISE-owned global cables and global, extra and pitch modulation through the existing native runtime target protocol. The result is not universal target coverage: gate and matrix consumers, real neural integration and broader polyphonic behavior remain outside the demonstrated subset.

All eight milestones have recorded maintainer acceptance. M8 consolidated earlier verification and live deployment evidence rather than implementing another backend. Acceptance is established by PLAN.md and HISTORY.md, not inferred from passing tests.

### Minimal usage

To drive a multiplier from the global cable `A` (JUCE string hash 65), bind the parameter before the host connects. Forward both registration and removal through the same callback. This is the receiver portion of [CableTimeline.snex](../../../tools/snex_compiler/examples/simulator/CableTimeline.snex), not a complete processing node.

```cpp
#include <math>
#include <parameter>
#include <routing>

template <int NV> struct CableTimeline
{
	SNEX_NODE(CableTimeline);
	math::mul<1> right;
	routing::global_cable<SN_RUNTIME_TARGET(65), parameter::plain<math::mul<1>, 0>> receiver;

	CableTimeline() { receiver.getParameter().connect<0>(right); }

	void connectToRuntimeTarget(bool add, const runtime_target::connection& c)
	{
		receiver.connectToRuntimeTarget(add, c);
	}

	void prepare(PrepareSpecs ps) { receiver.prepare(ps); }
	// Processing callbacks omitted.
};
```

With the constructor binding in place, processing a unit input through `right` returns the current cable value. The host must supply cable `A` before preparation.

### Architecture and proposal disposition

- **Borrowed connections (M1-M2).** The proposed opaque native connection and optional ordinary node callback were adopted. A reusable `referenceOnly` property restricts connections to const-reference forwarding, even excluding local aliases. Existing typed callable metadata supported SNOB discovery without a format change. The temporary dispatch probe was replaced by the real cable. (`snex_jit_ExternalComplexTypeLibrary.cpp:1080`, `OpaqueNode.cpp:60-65,188-189`, `snex_jit_SnexComplexTests.cpp::testRuntimeTargetDispatch`, HISTORY.md M2-M3.)
- **Fixed resources and parameters (M3).** The shared `SN_RUNTIME_TARGET(hash)` spelling survived. SNEX uses `runtime_target::fixed<hash>` and a shared native `FixedIndex`, retaining mandatory selection without compiling every hash specialization. The proposed parameter bridge became an internal `NativeRuntimeCable::Parameter` using `ParameterCall`. Generated value/binder pairs bind individual owned placements, not types or hashes. This traversal does not replace explicit connection forwarding. (`snex_jit_GlobalScope.cpp:543-544`, `snex_jit_NodeLibrary.cpp:393-483`, `NativeBuiltinFunctionMap.h::NativeRuntimeCable`, `snex_ExternalObjects.cpp::appendCableBindings`, `snex_Callable.cpp::bindCables`.)
- **Generation (M4).** The project extended the accepted `snex-network-to-snob#M5` foundation. Rather than wait for the proposed general metadata catalogue, it classified four registered fixed consumers locally and reused existing forwarding machinery. The native exporter retained its property-based path. General catalogue integration was not delivered; migration of these four classifications is not an established C4.1 commitment. (`snex_jit_ValueTreeBuilder.cpp::getJitTarget`, HISTORY.md M4, `snex-scriptnode-metadata/FUTURE.md` C4.1.)
- **Simulation (M5-M6).** Lightweight providers preserved the original separation between supplying signals and implementing modulation behavior. Scheduled cable automation progressed from an optional proposal to delivered functionality. Modulation gained explicit oversampling-aware conversion and exact buffer-length validation, but remains time-variant only. (`snex_CommandLineHelpers.cpp::AudioCallbackSimulator`, `snex_TestSignalGenerator.cpp`, `CableTimeline.js`, `ModOversampling.js`.)

The public guarantees are borrowed identity, optional dispatch, mandatory fixed selection and fresh instance bindings. Descriptor layout, generated binder names and dispatch representation are implementation choices, not new public ABI commitments. SNOB export still rejects unbound host functions (`SnobExporter.cpp:69-96`).

### Implementation obstacles and lessons

The difficult boundary was synchronous delivery into live instance state. Registration can immediately invoke a receiver, so each placement must be bound before registration and remain valid through disconnection. A raw adapter-address getter was ruled out by the typed SNOB signature restrictions. Generated binders avoided that dependency. Initial numeric replay moved into the shared native provider rather than an SNEX-only adapter, preserving consistent C++ and SNEX behavior and suppressing duplicate registration. (HISTORY.md M3 probe, `snex_ExternalObjects.cpp::appendCableBindings`, `GlobalRoutingManager.cpp::Cable::connectStatic`.)

Failed replacement was resolved in favor of stopping processing and disconnecting both instances, not restoring the previous one. Backend switching likewise became a suspended lifecycle transition, with disconnection before selection and rebinding before preparation. Shutdown must detach while processor-local providers are still enumerable. (`DspNetwork.cpp::switchGraphBackend`, `HardcodedModuleBase.cpp::HardcodedSwappableEffect::failSnob`, `BackendProcessor.cpp::~BackendProcessor`.)

Two other lessons extend beyond runtime targets. Native prepare failures need scoped reporting rather than unwinding through MIR or relying on static thread-local state. Control-rate processing must preserve phase through short and unaligned blocks; the vector expander alone could not handle every tail. (`NativeNodeFunctionMap::prepareTarget`, `snex_Types.h::PolyHandler::ScopedPrepareError`, `Error.cpp::PrepareSpecs::reportError`, `ModulationNodes.h`.)

### Verification and limits

The retained dispatch fixture covers handwritten and nested generated consumers across Interpreter, MIR and reloaded SNOB, including address identity, independent bindings, synchronous delivery, same-hash replacement after detach and optional callbacks. M5-M6 supplied standalone cable and modulation evidence through 16x oversampling. M7 recorded 1009 passing Debug playground cases and live switching, failed preparation, recovery and unload. HISE unit-test flags were disabled in that session. (HISTORY.md M2-M8, `snex_jit_SnexComplexTests.cpp::testReferenceOnlyConnection/testRuntimeTargetDispatch`.)

M8 reused that evidence and added live HISE 4.9.7 project placements and HardcodedMasterFX deployment. Hardcoded renders matched the expected tanh transfer function within 1.5e-8 per sample. Connection counts and successful writes after unload supported clean teardown. Reselection demonstrated consumer reload, not general processor replacement or source identity. Equivalence concerned observable target behavior, not identical audio from unlike networks. (HISTORY.md M8 verification record.)

The first global modulation control interval varied even between Interpreter renders. The first pitch probe passed audio through unchanged; a freshly named probe worked. Neither observation establishes a backend defect or a filename-related cause. Standalone simulation does not establish voice-start, envelope or polyphonic host semantics. This retrospective used supplied inspection and recorded verification; no tests were rerun.

### HISE tool friction

Builder writes did not change the measured extra-slot base, and DSP queries continued reporting 0.75 after a UI adjustment changed the rendered result. Audio evidence supported modulation independently of control readback; the discrepancy remains undiagnosed. CLI feedback was already captured in `guidelines/proposals/hise-cli-test-feedback.md`. These observations should not be conflated with the implementation's connection-lifetime or signal-alignment issues. (HISTORY.md M8 verification record.)

### Handovers and remaining scope

`snex-runtime-targets#M8` supplied the architectural evidence consumed by `snex#R`, documented in `snex/reference/r5-r7-review.md` R6 and `snex/HISTORY.md`. The reviewer retired the experimental switch; this project did not. The handover is complete.

`snex-snob-project-integration#M8` can reuse the deployment observations, but its production host acceptance and processor replacement remain separate. `snex-mir-instance-pointers` has not established shared-program or concurrency guarantees. Current instance isolation is not evidence of those guarantees. (Respective PLAN.md and HISTORY.md records.)

The original broader metadata proposal remains only partially realized. Binary simulator payloads, dedicated outgoing capture, broader modulation behavior and HISE-side neural integration remain possible extensions. Standalone neural emulation remains explicitly excluded. No active `Macro` consumer was identified in the supplied search; that is not proof of absence.

### Possible follow-ups

- Transfer the placement-binding and disconnect-before-switch invariants from `snex-runtime-targets#M3/#M7` into `snex-mir-instance-pointers/SPEC.md` as constraints on future shared-program designs.
- Transfer the deployment proof and its consumer-reload limitation from `snex-runtime-targets#M8` into `snex-snob-project-integration/SPEC.md` alongside its independent processor-replacement requirements.
- Extend standalone cable simulation with binary payloads and dedicated outgoing-value capture while preserving synchronous replay and feedback suppression.
- Add separate host-side coverage for voice-start modulation, retriggering, envelope resets and polyphonic connection lifetimes.
- Apply the scoped prepare-error pattern to additional native scriptnode throw sites as an independent migration, preserving nested reporting and first-error retention.
