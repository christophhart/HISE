# SNEX compiler examples

Use the prebuilt `snex_compiler` on PATH. The maintainer builds the executable. Run these commands from the repository root after rebuilding it for the simulator changes.

## Simulator timeline

```sh
snex_compiler process --input:tools/snex_compiler/examples/simulator/Timeline.snex --backend:debug --block-size:64
snex_compiler process --input:tools/snex_compiler/examples/simulator/Timeline.snex --backend:jit --optimizations:O0 --block-size:fruity-loops --seed:42
```

Both runs should report passing assertions and exit successfully. Keep debug calls enabled for this fixture. It checks a 48 kHz mono render, sparse audio files at independent rates, a Javascript callback, one MIDI note and fractional automation at precise sample positions. The output has 131 samples: 0.25 for samples 0-22, 0.5 for 23-63, 0.75 for 64-129 and 1.0 for sample 130. Add `--output:default` to inspect the WAV.

`fruity-loops` draws a new raster-aligned size between 16 and 400 for each host block. Its default seed is 1. Events split these blocks before processing and preserve declaration order at the same timestamp. File paths in `TestSignal` and `ExternalData` are relative to the metadata file unless absolute.
