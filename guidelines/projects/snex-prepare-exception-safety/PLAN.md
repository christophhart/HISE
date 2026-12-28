# snex-prepare-exception-safety

Project status: Completed

North Star: Make sure that runtime error detection in prepare calls are safe to occur in all execution contexts including JIT compiled code. Introduce a non-throwing way of reporting initialisation errors.

Replace exception-based error propagation during scriptnode prepare() with explicit reporting through PrepareSpecs, making native nodes safe to call from generated SNEX code while preserving host-side diagnostics.

## Milestones

- [x] M1 - Define and test scoped PrepareSpecs error reporting
  Status: accepted
  Interview: review
- [x] M2 - Propagate nested SNEX failures and prevent processing
  Status: accepted
  Interview: pending
- [x] M3 - Preserve native host diagnostics and recovery
  Status: accepted
  Interview: review
- [x] M4 - Migrate native validation and remove SNEX catch wrappers
  Status: accepted
  Interview: review
