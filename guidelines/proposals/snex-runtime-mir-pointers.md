# Runtime connection invariants for shared MIR programs

Capture the runtime connection lifetime guarantees in `snex-mir-instance-pointers/SPEC.md` so future shared-program designs preserve instance isolation and safe backend transitions.

## Implementation evidence

`snex-runtime-targets#M3` established placement-specific binding for native runtime cable consumers. Generated value/binder pairs bind individual owned placements, rather than types or resource hashes. This distinction matters because registration can synchronously deliver an initial value into live instance state.

`snex-runtime-targets#M7` integrated instance-local connections with HISE lifecycle management. Backend switching became a suspended transition with disconnection before backend selection and rebinding before preparation. Failed replacement stops processing and disconnects both instances rather than restoring the previous one.

## Required guarantees

Any future shared-program design must preserve these invariants:

- **Placement-local binding.** Each consumer placement must resolve to its own live instance state, even when placements share compiled code, types or resource hashes.
- **Bind before registration.** A receiver must be fully bound before registration can trigger synchronous delivery.
- **Validity through disconnection.** Bound instance state must remain valid until disconnection completes.
- **Disconnect before switching.** Suspend processing and detach existing connections before changing the active backend or instance.
- **Fresh bindings before preparation.** Establish bindings for the newly selected instance before preparation, without retaining references to previous instance state.
- **Safe failure and teardown.** Failed replacement must leave processing stopped and both instances disconnected. Shutdown must detach connections while processor-local providers remain enumerable.

## Implementation freedom

Generated binders are the existing solution, not a required ABI. A shared-program design may use a different instance-resolution mechanism provided it preserves the guarantees above.

Resource hashes identify selected resources; they must not substitute for consumer placement identity.

## Evidence limits and open questions

The existing implementation demonstrates independent instance bindings and lifecycle-safe switching. It does not establish shared-program correctness or concurrency guarantees.

Questions for the shared-program specification:

- How will shared executable code resolve the correct instance state during synchronous callbacks?
- Which state belongs to the shared program, and which must remain placement-local?
- What synchronization or ownership rules prevent callbacks from accessing detached or replaced instance state?
- How will isolation be verified when multiple instances share one compiled program?

## Knowledge transfer

**Destination:** `snex-mir-instance-pointers/SPEC.md`

Record these invariants as architectural constraints, separate from any proposed instance-pointer representation.

**Source:** `snex-runtime-targets/HISTORY.md` M3 and M7, with implementation references in `snex_ExternalObjects.cpp::appendCableBindings`, `snex_Callable.cpp::bindCables`, `DspNetwork.cpp::switchGraphBackend` and `HardcodedModuleBase.cpp::HardcodedSwappableEffect::failSnob`.
