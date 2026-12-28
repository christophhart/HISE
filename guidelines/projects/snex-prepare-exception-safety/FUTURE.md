# Outstanding work - snex-prepare-exception-safety

### Initialization review

- `FFTWrapper.cpp` contains throws in configuration setters rather than preparation-time validation. Its treatment remains unresolved and does not necessarily justify generic exception transport across the entire SNEX ABI.

### Outstanding notes

### External roadmap relationships
- `guidelines/projects/dependencies.json:448` explicitly declares `snex-compiler-usability#M2` requires `proposal:snex-prepare-exception-safety.md`. This is an incoming hard dependency, not a local prerequisite. The relationship is also reported in `guidelines/projects/snex-compiler-usability/SPEC.md:34` and `guidelines/projects/snex-compiler-usability/FUTURE.md:31-42` but is absent from the proposal's original sequencing discussion.
- `snex-compiler-usability#M1` (Callback discovery) is independent. `snex-compiler-usability#M2` (Callback diagnostics and deployment validation) is the first consumer of the new preparation failure contract; its design was reported concluded and implementation explicitly blocked.
- This project is independent of `snex-runtime-targets` M3, whose runtime target consumers are already protected by the wrapper-based workaround. There is no immediate technical dependency.
- Resolution before `snex#R`, particularly before retiring experimental guards, is recommended sequencing rather than an established dependency.

## M1 - Define and test scoped PrepareSpecs error reporting

- Build on the existing `PolyHandler` transport. Decide error precedence, behavior without an installed destination and whether concurrent preparations may share a handler.
- Define how callers detect failure and how nested scopes pass failures to their owner while restoring the previous destination.

### Acceptance

- Focused tests cover multiple reports, nested scopes, missing destinations and enabled, disabled and null handlers. A fresh preparation starts clean.
- Document and verify the chosen concurrency policy without static thread-local state or a `PrepareSpecs` ABI change.

## M2 - Propagate nested SNEX failures and prevent processing

- Establish destination ownership for standalone SNEX, `snex_compiler` and `AudioCallbackSimulator`. Stop enclosing preparation after a child fails and keep the failed instance out of processing.
- Exercise the contract needed by `snex-compiler-usability#M2` with a nested mismatch fixture. Callback discovery, signature validation and diagnostic wording belong to that consumer.

### Acceptance

- Across Interpreter, MIR and reloaded SNOB, the fixture reports through `PrepareSpecs` without a catch wrapper. The host receives the original type, expected and actual values.
- A later sibling is not prepared, processing does not run after failure, and a valid retry succeeds.

## M3 - Preserve native host diagnostics and recovery

- Establish ownership and propagation boundaries for interpreted DspNetworks, compiled C++ networks, project DLLs and direct native callers. Decide how to support callers that currently catch errors without unwinding through generated code.
- Integrate failure handling into native containers and existing HISE network error presentation before changing shared validation sites.

### Acceptance

- Trace a nested failure through each host path with a destination. Verify that preparation stops, processing stays disabled and a corrected preparation restores operation.
- HISE attributes the original diagnostic to the responsible node in both polyphonic and monophonic networks, including ScriptFX. Direct callers without a handler retain the documented silent behavior.

## M4 - Migrate native validation and remove SNEX catch wrappers

- Audit preparation paths and replace throws at their source with reporting and immediate return. Cover runtime targets, sample rate, block size, channel count and mono/poly restrictions.
- Remove runtime target catch wrappers only after migrating their underlying validators. Distinguish unrelated setter throws from failures reachable during preparation.

### Acceptance

- Exercise each migrated error category and a valid configuration. Compare native and SNEX diagnostics where both paths exist.
- Reproduce missing mandatory cable `NoGlobalCable` without wrapper catches across Interpreter, MIR and reloaded SNOB. Recheck nested abort and recovery with migrated nodes.
- Account for remaining throw sites and verify no preparation validation exception can cross a generated frame.
