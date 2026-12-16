# SNEX compiler examples

Run these commands from the repository root with a current `snex_compiler` on PATH, or use the [Debug build workflow](../README.md) to build and run one example. `snex_compiler --help --js` lists the built-in API followed by user configuration and listener signatures.

## Simulator timeline

```sh
snex_compiler process --input:tools/snex_compiler/examples/simulator/Timeline.snex --backend:debug --block-size:64
snex_compiler process --input:tools/snex_compiler/examples/simulator/Timeline.snex --backend:jit --optimizations:O0 --block-size:fruity-loops --seed:42
snex_compiler process --input:tools/snex_compiler/examples/simulator/Timeline.snex --backend:jit --optimizations:O3 --block-size:64
```

Debug and JIT O0 should run SNEX assertions named by `enum unit_tests` and capture `Console.dumpBuffer` snapshots. JIT O3 should strip both, while Javascript assertions and lifecycle listeners still check the output. The fixture checks a 48 kHz mono render, sparse audio files at independent rates, a Javascript callback, one MIDI note and fractional automation at precise sample positions. The output has 131 samples: 0.25 for samples 0-22, 0.5 for 23-63, 0.75 for 64-129 and 1.0 for sample 130. Add `--output:default` to inspect the WAV.

`fruity-loops` draws a new raster-aligned size between 16 and 400 for each host block. Its default seed is 1. `HiseEvents` and `ParameterEvents` are independent optional arrays. Their timestamps are absolute sample offsets. The simulator merges both lists and splits host blocks at event boundaries. At equal timestamps, parameter changes run before MIDI events, preserving declaration order within each list. Parameter entries use `Index`, `Timestamp` and `Value` without a `Type` field. File paths in `TestSignal` and `ExternalData` are relative to the metadata file unless absolute.
