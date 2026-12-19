# SNEX CLI examples: working guide

Use this folder to develop isolated SNEX DSP algorithms and compare them with Scriptnode's native nodes. The CLI takes one SNEX source and, for `run` and `process`, an optional companion JavaScript fixture. Run commands from the repository root with `--cwd:tools/snex_compiler/examples`. This makes relative input, fixture, and render paths resolve from this examples folder, regardless of the shell's working directory. Relative `--cwd` itself resolves from the shell's original working directory; absolute paths remain absolute. The compiler also uses this directory as its root. Use `snex_compiler.exe --help` for the current flag list.

## Reimplementation workflow

1. Find the C++ Scriptnode node, its parameters, and processing behavior. Check its HISE registration in `hi_scripting/scripting/scriptnode/node_library/HiseNodeFactory.cpp` and SNEX registration in `hi_snex/snex_library/snex_jit_NodeLibrary.cpp`. For native examples, include the registered SNEX library (for example, `#include <math>` for `math::add`); add registration if necessary.
2. Create `scriptnode_reimpl/<group>/<node>_original.snex` as a thin adapter around the native object, and `<node>.snex` as the pure SNEX implementation. Add a header comment to each SNEX file identifying it as the native adapter or reimplementation and linking to the exact C++ implementation location. Supply `prepare`, `reset`, `handleHiseEvent`, `process`, and `processFrame` callbacks for the chosen channel configuration, even when a callback has no work to do.
3. Create `<node>.js` beside the pure SNEX file. Add a high-level comment describing the test signal. Use the same fixture for both sources by passing `--js` explicitly to the original. Set native parameters and SNEX parameters to the same values. Keep sample rate, channel count, block size, backend, and oversampling identical when comparing.
4. Process each source using the prebuilt `snex_compiler.exe` with `--cwd:tools/snex_compiler/examples --output:default --agent`. Locate the actual `outputFile` in the JSON logs: repeated renders use a new sibling filename. Compare the rendered WAVs per channel and sample, accounting for 24-bit WAV quantization. Start with `--oversample:1` and a fixed block size so latency and randomized block boundaries do not obscure a mismatch.
5. Keep the fixture and both implementations as a reproducible example. If the outputs differ, check parameter defaults, reset/prepare behavior, channel routing, callback selection, and buffer boundaries before changing the algorithm.

Example commands (after creating the paired files):

```text
snex_compiler.exe process --cwd:tools/snex_compiler/examples --input:scriptnode_reimpl/math/add_original.snex --js:scriptnode_reimpl/math/add.js --block-size:512 --oversample:1 --output:default --agent
snex_compiler.exe process --cwd:tools/snex_compiler/examples --input:scriptnode_reimpl/math/add.snex --js:scriptnode_reimpl/math/add.js --block-size:512 --oversample:1 --output:default --agent
```

The maintainer rebuilds the CLI when its C++ code changes. Follow repository policy for running tests and DSP comparisons.

## CLI quick reference

- `--cwd:<directory>`: available on every command; resolve relative CLI paths and the compiler root from this existing directory. From the repository root, use `--cwd:tools/snex_compiler/examples` for examples in this folder.
- `--help` and `version`: usage and version.
- `compile --input:<source.snex> [--output:<artifact.snob>] [--channels:<count>] [--optimizations:<preset>] [--dump-ast] [--dump-mir]`: build a portable SNOB artifact; the output defaults to a sibling file. Dump flags print the lowered AST (XML) and regenerated MIR text to stdout. With `--agent`, they add `ast` and `mir` fields to the JSON output instead.
- `validate --input:<artifact.snob> [--channels:<count>]`: check a SNOB artifact and print metadata, including exports and callbacks.
- `run --input:<source.snex|artifact.snob> --function:<id> [--args:<numbers>] [--js:<fixture.js>] [--backend:<id>]`: call a root function; arguments are numeric.
- `process --input:<source.snex|artifact.snob> [--js:<fixture.js>] [--backend:<id>] [--wrap:poly|params3] [--block-size:<size>] [--oversample:<factor>] [--profile] [--output:default] [--agent]`: process the fixture's audio through scriptnode callbacks. Omit `--output` to avoid writing a WAV.

For template nodes, `--wrap:mono`, `--wrap:poly`, or `--wrap:poly|params3` generates instance callback wrappers; `params3` adds three parameter setters. `--wrap` also applies to `compile`. Use the same wrapping options for native and reimplemented examples.

The default JS fixture is the input's sibling `.js` file. `--backend` supports `jit`, `snob`, `cpp`, and `debug` (interpreter). `--block-size:1` selects frame callbacks for mono or stereo input and cannot be combined with oversampling. Larger block sizes must be multiples of `HISE_EVENT_RASTER`; `fruity-loops` chooses a randomized size. Oversampling factors are 1, 2, 4, 8, or 16. `--profile` reports processing duration. `--agent` formats diagnostics as JSON; check the exit code and `errors` array, not just textual output.

`--output:default` writes a 24-bit WAV under `renders/` using `{input}`, `{backend}`, `{sampleRate}`, `{channels}`, `{blockSize}`, and `{oversampling}`. A custom `--output:<template>` uses the same placeholders. The output log includes the final path, levels, sample rate, and processing rate.

## JS fixture API

`TestSignal` is an object containing `sampleRate` and `data`, an array of equally sized channel arrays or `VariantBuffer`s. Alternatively set `TestSignal.file` to an audio file path relative to the JS fixture; this takes precedence over `data`. `Signal.*` returns a mono `VariantBuffer`; lengths, times, delays, and positions are in samples. See `complex_signal.js` for a larger fixture.

```js
var sampleRate = 44100;
var length = 44100;
var tone = Signal.sine(length, 440, 0.3, 0, sampleRate);
var envelope = Signal.decay(length, length, 1);
var channel = Signal.sum(Signal.multiply(tone, envelope),
                         Signal.impulse(length, 32, 0.25));
var TestSignal = { sampleRate: sampleRate, data: [channel, channel] };
```

Available generators and combinators:

| JS call | Result |
| --- | --- |
| `Signal.silence(length)` | Zeroes |
| `Signal.impulse(length, position, amplitude)` | One nonzero sample |
| `Signal.step(length, position, amplitude)` | Zero, then a constant level |
| `Signal.sine(length, frequency, amplitude, phase, sampleRate)` | Sine; phase in radians |
| `Signal.saw(length, frequency, amplitude, phase, sampleRate)` | Naive saw, not anti-aliased |
| `Signal.square(length, frequency, amplitude, phase, sampleRate)` | Naive 50% square, not anti-aliased |
| `Signal.noise(length, seed, amplitude)` | Deterministic noise for a given seed |
| `Signal.sweep(length, startHz, endHz, amplitude, sampleRate)` | Logarithmic frequency sweep |
| `Signal.decay(length, time, slope)` | Power decay to zero; slope 1 is linear |
| `Signal.ramp(length, startTime, stopTime, startGain, stopGain)` | Linear ramp, holding gains outside the transition |
| `Signal.delay(input, delaySamples)` | Zero-padded shift, truncated to input length |
| `Signal.sum(a, b)` / `Signal.multiply(a, b)` | New buffer from equal-length buffers |

The JS file can also define `RuntimeCallables` by class and method, each with a `signature`, `callback`, and optional `realtimeSafe` flag. For SNEX-side assertions use `Console.expect(condition, testId)` and `Console.expectEquals(actual, expected, testId)`; `Tests` may be a JS array of names, or the test ID may refer to a SNEX `unit_tests` enum. Avoid stripping debug calls when relying on `Console` assertions (the O2/O3 presets can strip them).
