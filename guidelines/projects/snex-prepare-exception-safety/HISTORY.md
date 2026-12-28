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

## M2 - Propagate nested SNEX failures and prevent processing

## M3 - Preserve native host diagnostics and recovery

## M4 - Migrate native validation and remove SNEX catch wrappers

Source-level investigation found that almost all explicit throw sites in `hi_dsp_library` belong to preparation-time validation. The original native throw sites remain unchanged despite the existing runtime target workaround.
