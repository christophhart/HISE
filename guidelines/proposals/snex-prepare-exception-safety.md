# Scriptnode Prepare Error Handling

Replace exception-based error propagation during `prepare()` with explicit error reporting through `PrepareSpecs`, making native nodes safe to call from generated SNEX code while preserving host-side error diagnostics.

## Motivation

Native scriptnode nodes currently use C++ exceptions to report configuration and validation errors during preparation.

```cpp
Error::throwError(Error::ChannelMismatch, expected, actual);
```

This works in native C++, where exceptions unwind the call stack. However, MIR-generated code lacks the exception-unwinding information required by C++.

```text
C++ host
  -> MIR-generated prepare()
    -> Native node::prepare()
      -> throw scriptnode::Error
         -> Process termination
```

This problem surfaced during `snex-runtime-targets` M3 when testing mandatory global cable connections. A missing connection correctly triggered `NoGlobalCable`, but the exception could not safely propagate through generated code.

The problem is not specific to runtime targets. Any native node exposed to SNEX that throws during preparation has the same latent failure mode.

## Proposed approach

Replace preparation-time throws at their source with explicit error reporting through the existing `PrepareSpecs` context.

```cpp
// Before
Error::throwError(Error::ChannelMismatch, expected, actual);

// After
ps.reportError(Error::ChannelMismatch, expected, actual);
return;
```

The native node reports the failure and exits its preparation callback without throwing. The host can then handle the reported error outside generated code.

This establishes a common error-reporting mechanism for native C++ and SNEX consumers rather than requiring backend-specific exception wrappers.

## Existing infrastructure

`snex-runtime-targets` M3 already introduced the necessary error transport mechanism.

Conceptually:

```cpp
void PrepareSpecs::reportError(int type, int expected, int actual)
{
    scriptnode::Error e;
    e.type = type;
    e.expected = expected;
    e.actual = actual;

    if (voiceIndex != nullptr)
        voiceIndex->reportError(e);
}
```

The existing `voiceIndex` pointer references a `PolyHandler`, which already serves as a runtime context beyond its original responsibility for voice selection.

Its responsibilities include:

- Voice selection and polyphony state.
- Voice reset handling.
- Tempo synchronization.
- Scoped preparation error reporting.

Using this existing pointer avoids changing the `PrepareSpecs` ABI.

### Handler availability

The relevant execution paths have been investigated.

| Execution context | PolyHandler availability |
|---|---|
| Polyphonic DspNetwork | Valid, enabled |
| Monophonic DspNetwork, including ScriptFX | Valid, disabled |
| `snex_compiler` | Valid, enabled as required |
| `AudioCallbackSimulator` | Supplied by the compiler |
| Direct API callers and playground fixtures | Potentially null |

Monophonic HISE networks already supply a valid handler because tempo synchronization requires it independently of polyphony.

## Established decisions

- Error reporting uses the existing `PrepareSpecs::voiceIndex` context.
- Disabled polyphony does not disable error reporting.
- A null `voiceIndex` silently skips error reporting.
- Nested preparations restore the previous error destination.
- The `PrepareSpecs` ABI remains unchanged.
- Static thread-local state is prohibited, including temporary workarounds and test infrastructure. If it appears necessary, implementation must stop for discussion.
- No C++ exception may escape a native function called from SNEX. Adding `noexcept` alone is not a solution.

## Scope

The primary scope is validation and configuration errors originating during `prepare()`.

Known categories include:

- Missing runtime targets.
- Sample rate mismatches.
- Illegal block sizes.
- Channel count mismatches.
- Illegal polyphonic or monophonic configurations.

Source-level investigation indicates that almost all explicit throw sites in `hi_dsp_library` belong to preparation-time validation.

`FFTWrapper.cpp` is a notable exception, containing throws in configuration setters. These require separate consideration and do not necessarily justify a generic exception transport mechanism across the entire SNEX ABI.

## Current workaround

M3 currently catches `scriptnode::Error` inside SNEX-facing native wrappers for runtime target consumers and forwards the error through `PrepareSpecs::reportError()`.

The host-side C++ preparation wrapper can then propagate the captured error safely outside generated code.

This workaround has been verified across Interpreter, MIR and reloaded SNOB, with all 1009 Debug playground tests passing.

However, the original native throw sites remain unchanged. Other native nodes are therefore still potentially vulnerable to unsafe exception propagation.

Migrating error reporting to the original validation sites would make these SNEX-specific catch wrappers unnecessary.

## Open questions

### Preparation control flow

Exceptions currently abort the enclosing preparation call stack automatically. Explicit reporting followed by `return` only exits the immediate function.

How should a failed preparation prevent subsequent nodes or enclosing containers from continuing with an invalid or partially prepared network?

One possibility is to expose the pending error state through the preparation context so enclosing operations can stop explicitly.

### Host-side error handling

How should existing HISE error handling receive reported errors while preserving:

- Original error type and diagnostic values.
- Attribution to the responsible node.
- Existing network error presentation.
- Existing recovery and re-preparation behavior.

Rethrowing a captured error at a safe native C++ boundary is one possible compatibility mechanism.

### Native and compiled execution

Native C++ consumers currently rely on exceptions independently of SNEX.

The replacement mechanism must account for:

- Interpreted DspNetworks.
- Compiled C++ networks.
- Project DLLs.
- Standalone SNEX execution.
- Direct native API consumers.

The appropriate error destination and ownership boundary for each execution context remain to be established.

### Error destination semantics

The existing scoped destination supports nested preparation. Broader adoption raises additional questions:

- Should the first reported error take precedence over subsequent errors?
- Can concurrent preparations share a `PolyHandler`?
- How should preparation behave when a handler exists but no error destination is installed?

## Relationship to SNEX runtime targets

This is proposed as an independent scriptnode architectural improvement rather than an extension of `snex-runtime-targets` M3.

M3 already protects its runtime target consumers through the existing wrapper-based solution, so there is no immediate technical dependency.

Resolving the broader exception safety issue before `snex#R` is desirable, particularly before retiring experimental guards. This is a recommended sequencing consideration, not an established dependency.
