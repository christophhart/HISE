# Outstanding work - snex-compile-performance

### Initialization review

- Choose work by measured cold-compile cost, not by the original registration-first sequence. Revisit priorities after each measured change. Numerical targets remain provisional until ratified.
- Baseline and depth results: [Release measurements](../../../tools/snex_compiler/compile_baseline.md).

### Outstanding notes

- Coordinate native factory work with `snex-scriptnode-metadata` and future import costs with `snex-dsl-libraries`.
- Keep live program reuse and instance isolation with `snex-mir-instance-pointers`; the local investigation measures cold compilation.
