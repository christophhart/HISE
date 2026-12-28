# Standing requirements - snex-prepare-exception-safety

## Established requirements

- Error reporting uses the existing `PrepareSpecs::voiceIndex` context, which references a `PolyHandler`. The `PrepareSpecs` ABI remains unchanged.
- Disabled polyphony does not disable error reporting. A null `voiceIndex` silently skips error reporting.
- Nested preparations share the outermost scope's collector. Only the outermost scope detaches it.
- Static thread-local state is prohibited, including temporary workarounds and test infrastructure. If it appears necessary, implementation must stop for discussion.
- No C++ exception may escape a native function called from SNEX. Adding `noexcept` alone is not a solution.
- The existing `PrepareSpecs::reportError(int type, int expected, int actual)` transport constructs a `scriptnode::Error` containing `type`, `expected` and `actual`, and forwards it to `voiceIndex->reportError(e)` when the handler is non-null.

## Native preparation validation

Use a common source-level error-reporting mechanism for native C++ and SNEX consumers rather than backend-specific exception wrappers. The primary scope is validation and configuration failures originating during `prepare()`.

```cpp
// Before
Error::throwError(Error::ChannelMismatch, expected, actual);

// After
ps.reportError(Error::ChannelMismatch, expected, actual);
return;
```

## Exception boundaries and deferred FFT validation

- Use the ordinary native prepare entry for SNEX runtime targets, including mandatory global cables. Do not rely on a catch outside generated frames. `Error::throwError()` remains available for legacy native callers; the outer SNEX host compatibility throw and the defensive project DLL catches serve different boundaries.
- Invalid FFT size, window and format indices leave the last valid values intact. Each explicit prepare reports one `IllegalBlockSize` per outstanding setting before preparing the child. A valid setter clears only its own flag, even if the value is unchanged. Intermediate window/overlap combinations during live edits retain the last working plan.
- The remaining `DspHelpers::validate()` throws belong to native routing connection checks with local catches, not generated prepare callbacks. Deprecation handling also catches its own native error. The optional multiple-writer throw in `snex_ExternalData.h` is disabled and belongs to data attachment. `snex_Math.h` block-size exceptions are arithmetic checks, not preparation validators. This audit covers explicit preparation validation, not arbitrary exceptions from third-party code or allocation failures.

## Refinements - Contract updates

- M1: Each PolyHandler permits one preparing thread at a time, with synchronous nesting and parallel preparation on independent handlers allowed. Callers must enforce this invariant; concurrent-writer detection is Debug-only, with no release-time synchronization.

- M1: Reporting through a valid handler without a destination asserts in Debug and otherwise does nothing.
- M2: Replace M1's first-error forwarding with one shared collector. Store the first 16 diagnostics in order and count all reports. `PrepareSpecs::hasError()` reflects the entire scope. Use `ScopedErrorDetector` to check for new errors before dependent work, even beyond capacity. Independent siblings may continue.
- M2: Nested SNEX calls report without throwing. Only the outer native host may throw the first diagnostic after generated code returns. A failed instance must not process until a successful retry.

- M3: Native hosts report the first stored preparation diagnostic per failing node, attributed to the nearest visible node or compiled wrapper. Guard dependent resets and prevent processing until successful reprepare.

- M3: Retain defensive DLL prepare catches for third-party nodes. Forward scriptnode::Error with original values and map unknown exceptions to InitialisationError through PrepareSpecs::reportError. The host-owned collector replaces legacy DLL error storage and polling. Bump DllUpdateCounter from 13 to 14 and require DLL re-export.
