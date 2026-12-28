# Outstanding work - snex-prepare-exception-safety

### Initialization review

- `FFTWrapper.cpp` contains throws in configuration setters rather than preparation-time validation. Its treatment remains unresolved and does not necessarily justify generic exception transport across the entire SNEX ABI.

### Outstanding notes

### External roadmap relationships
- `guidelines/projects/dependencies.json:448` explicitly declares `snex-compiler-usability#M2` requires `proposal:snex-prepare-exception-safety.md`. This is an incoming hard dependency, not a local prerequisite. The relationship is also reported in `guidelines/projects/snex-compiler-usability/SPEC.md:34` and `guidelines/projects/snex-compiler-usability/FUTURE.md:31-42` but is absent from the proposal's original sequencing discussion.
- `snex-compiler-usability#M1` (Callback discovery) is independent. `snex-compiler-usability#M2` (Callback diagnostics and deployment validation) is the first consumer of the new preparation failure contract; its design was reported concluded and implementation explicitly blocked.
- This project is independent of `snex-runtime-targets` M3, whose runtime target consumers are already protected by the wrapper-based workaround. There is no immediate technical dependency.
- Resolution before `snex#R`, particularly before retiring experimental guards, is recommended sequencing rather than an established dependency.
