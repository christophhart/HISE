# Outstanding work - snex-prepare-exception-safety

### Initialization review

- M4 resolved FFT configuration validation with per-setting invalid flags, retention of valid values and deferred reporting at explicit preparation. No generic SNEX exception transport was introduced.

### Outstanding notes

### External roadmap relationships
- `guidelines/projects/dependencies.json:448` explicitly declares `snex-compiler-usability#M2` requires `proposal:snex-prepare-exception-safety.md`. This is an incoming hard dependency, not a local prerequisite. The relationship is also reported in `guidelines/projects/snex-compiler-usability/SPEC.md:34` and `guidelines/projects/snex-compiler-usability/FUTURE.md:31-42` but is absent from the proposal's original sequencing discussion.
- `snex-compiler-usability#M1` (Callback discovery) is independent. `snex-compiler-usability#M2` (Callback diagnostics and deployment validation) adopted the preparation failure contract. This project delivered that prerequisite; consumer implementation and acceptance remain separate.
- `snex-runtime-targets` M3 supplied the original transport and wrapper-based workaround. This independent project completed the broader migration and superseded those SNEX catch wrappers.
- Resolution before `snex#R` was recommended sequencing, not an established dependency. Experimental guard retirement and this migration were accepted independently.
