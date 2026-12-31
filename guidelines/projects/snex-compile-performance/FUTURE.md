# Outstanding work - snex-compile-performance

### Initialization review

- Measured cold-compile cost superseded the registration-first sequence. The maintainer accepted the final local passes and stopping point; further architectural changes were deferred. The original numerical targets remained unratified.
- Baseline, depth, network and final cold SNOB loading results: [Release measurements](../../../tools/snex_compiler/compile_baseline.md).

### Outstanding notes

- Native family registration was accepted in `snex-scriptnode-metadata` C5.3. Future import-cost coordination with `snex-dsl-libraries` remains separate.
- Live program reuse and instance isolation remain with `snex-mir-instance-pointers`; this project measured cold compilation and independent SNOB loading, not shared-program instantiation.
