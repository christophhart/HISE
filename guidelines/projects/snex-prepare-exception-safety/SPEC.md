# Standing requirements - snex-prepare-exception-safety

## Established requirements

- Error reporting uses the existing `PrepareSpecs::voiceIndex` context, which references a `PolyHandler`. The `PrepareSpecs` ABI remains unchanged.
- Disabled polyphony does not disable error reporting. A null `voiceIndex` silently skips error reporting.
- Nested preparations restore the previous error destination.
- Static thread-local state is prohibited, including temporary workarounds and test infrastructure. If it appears necessary, implementation must stop for discussion.
- No C++ exception may escape a native function called from SNEX. Adding `noexcept` alone is not a solution.
- The existing `PrepareSpecs::reportError(int type, int expected, int actual)` transport constructs a `scriptnode::Error` containing `type`, `expected` and `actual`, and forwards it to `voiceIndex->reportError(e)` when the handler is non-null.

## Proposed requirements (not approved)

Use a common source-level error-reporting mechanism for native C++ and SNEX consumers rather than backend-specific exception wrappers. The primary scope is validation and configuration failures originating during `prepare()`.

```cpp
// Before
Error::throwError(Error::ChannelMismatch, expected, actual);

// After
ps.reportError(Error::ChannelMismatch, expected, actual);
return;
```

Possible control-flow and compatibility mechanisms include exposing pending error state through the preparation context so enclosing operations can stop explicitly, and rethrowing a captured error at a safe native C++ boundary. Neither mechanism is established.


## Refinements - Contract updates

- M1: Each PolyHandler permits one preparing thread at a time, with synchronous nesting and parallel preparation on independent handlers allowed. Callers must enforce this invariant; concurrent-writer detection is Debug-only, with no release-time synchronization.

- M1: Keep the first failure per destination and expose it through read-only PrepareSpecs::hasError(). Nested scope exit forwards the child failure without overwriting an earlier parent failure, superseding nested error isolation. Reporting through a valid handler without a destination asserts in Debug and otherwise does nothing.
