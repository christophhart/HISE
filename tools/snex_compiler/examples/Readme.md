# SNEX compiler examples

Run these commands from the repository root with a current `snex_compiler` on PATH, or use the [Debug build workflow](../README.md) to build and run one example. `snex_compiler --help --js` lists the built-in API followed by user configuration and listener signatures.

## FFT identity player

```sh
python tools/snex_compiler/buildandtest.py --test:IdentityPlayer
snex_compiler process --input:tools/snex_compiler/examples/fft/IdentityPlayer.snex --backend:jit --optimizations:O3 --block-size:64 --output:default
```

`fft/IdentityPlayer.js` loads `wave_files/beat.wav` as a reference and supplies the same file to audio slot zero.
The host feeds silence at the source rate for exactly the source length. A 1024-point `wrap::fft_player` leaves
the spectrum unchanged. Each output channel must match the decoded source from sample zero through the last
sample within 0.00001 absolute error. Use block processing, not `--block-size:1`.

## FFT transport and spectral probes

```sh
python tools/snex_compiler/buildandtest.py --test:TransportPlayer --backend:debug --optimizations:O0
python tools/snex_compiler/buildandtest.py --test:TransportPlayer --backend:jit --optimizations:O3 --block-size:fruity-loops --seed:42
snex_compiler process --input:tools/snex_compiler/examples/fft/TransportPlayer.snex --backend:snob --optimizations:O0 --block-size:64
snex_compiler process --input:tools/snex_compiler/examples/fft/TransportPlayer.snex --backend:snob --optimizations:O3 --block-size:fruity-loops --seed:42
```

`fft/TransportPlayer.js` supplies a 1024-sample stereo source at 48 kHz. The left channel contains DC, a
phase-offset cosine at bin 5 and Nyquist. The right channel identifies each source sample by its level.
A rectangular 256-point window with hop 64 makes the reference the average of four overlapping windows.
The Javascript reference uses absolute sample positions, not the simulator's callback sizes.

| Host sample | Action |
|---:|---|
| 0 | Start at source centre zero at half speed (input hop 32) |
| 176 | Seek to 413 with pending overlap |
| 336 | Retrigger from zero with MIDI note-on |
| 504 | Enable looping and seek to 967 at double speed, crossing the forward seam |
| 864 | Seek to 91 and reverse across the start of the loop |
| 1224 | Freeze at 277 |
| 1584 | Resume one-shot playback at 759, then check the silent tail |

The position selects the window centre. Reverse and freeze move or hold that centre, not individual samples.
At O0 the probe checks the audible cursor, frame indices, child reset, signed deltas, unwrapped origins,
FFT dimensions and normalised magnitudes and phase. Expect 27 passing assertions at O0 and five at O3
on JIT and SNOB, where the probes are stripped. The SNOB runs also check that the source exporter resolves
JavaScript probe signatures before compilation.

## Centre grid and portable playback

```sh
snex_compiler process --input:tools/snex_compiler/examples/fft/CentreGrid.snex --backend:snob --optimizations:O3 --block-size:248
```

Run `CentreGrid` with `debug`, `jit` or `snob`. The synthetic left channel checks unity impulses from sample
zero with a 96-sample hop and a 64-sample first span. The right channel changes gain every callback. A note
restarts both at source centre 14001 with signed steps -32.5 and 95.5. The reference checks overlapping
windows independently of host block sizes, including the short final block.

## Callback profiling

```sh
snex_compiler process --input:tools/snex_compiler/examples/simulator/Timeline.snex --backend:jit --optimizations:O3 --block-size:64 --trace:timeline.csv
```

`--profile` reports mean and peak DSP chunk load as percentages of each chunk's audio duration.
`--trace` implies `--profile` and requires a new file in an existing directory. Paths are absolute or relative
 to the CLI working directory. CSV columns are `kind,position,length,elapsed_us`. Each `host` row includes
event dispatch and simulator overhead, followed by its `chunk` rows measuring only DSP dispatch. Positions
are absolute sample offsets. Do not sum host and chunk times. Timeline produces three hosts and five chunks.
Frame mode (`--block-size:1`) measures batches of up to 512 frames. Use Debug to check trace structure only.

## Polyphonic offline replay

Use an empty HISE chain with unity master gain and no existing DefaultEnvelope. Run from the repository root.
Check `hise-cli hise specs --agent` first: this example requires stereo, 48000 Hz, block size 512 and raster 8.
The reference sums linear per-note envelopes. At 0.01 ms the attack and release each span one raster.

```sh
(
set -e
out=$(mktemp -d)
echo "$out"
snex_compiler process --input:tools/snex_compiler/examples/simulator/VoiceReplay.snex --backend:jit \
  --block-size:512 --output:"$out/ref.wav" --export-metadata
hise-cli builder add --type ScriptSynth --id M5Voices --agent
trap 'hise-cli builder remove --module M5Voices --agent' EXIT
hise-cli builder set --module M5Voices --network M5VoiceProbe --agent
hise-cli dsp add --module M5Voices --type math.add --id dc --agent
hise-cli dsp create_parameter --module M5Voices --container M5VoiceProbe --id Level --range 0,1 --default 0 --agent
hise-cli dsp connect --module M5Voices --source M5VoiceProbe --source-param Level --target dc --param Value --agent
hise-cli builder set --module M5Voices --param Level --value 0.125 --agent
hise-cli builder set --module DefaultEnvelope --param Attack --value 0.01 --agent
hise-cli builder set --module DefaultEnvelope --param Release --value 0.01 --agent
hise-cli builder set --module M5Voices --param Gain --value 1 --agent
for pass in 1 2; do
  hise-cli hise render --input "$out/ref.json" --output "$out/pass$pass.wav" --processor-id M5Voices --agent
  cmp "$out/ref.wav" "$out/pass$pass.wav"
done
hise-cli builder get --module M5Voices --param Level --agent
)
```

Both comparisons should be byte-identical and Level should return to 0.125. The second voice starts at frame 512
with two simultaneous Level writes. Both voices reach 0.5 each at 520, then change together at 536 and 1024.
Only the second voice remains at 1544. The last Level change at 2056 falls in the partial final block.

## Time-variant modulation simulation

```sh
snex_compiler process --input:tools/snex_compiler/examples/simulator/ModTimeline.snex --wrap-node --backend:debug --block-size:64
snex_compiler process --input:tools/snex_compiler/examples/simulator/ModTimeline.snex --wrap-node --backend:jit --block-size:fruity-loops --seed:42
snex_compiler process --input:tools/snex_compiler/examples/simulator/ModTimeline.snex --wrap-node --backend:snob --block-size:1
```

`RuntimeTargets.GlobalModulators` and `ExtraModulators` take arrays of `{ index, signal }` with unique zero-based
indices. `PitchModulation` takes one signal. Supply control-rate buffers directly or call `Signal.mod(input)`
to sample the host input at positions `i * N / F` where N is `HISE_CONTROL_RATE_DOWNSAMPLING_FACTOR` and F
is the CLI oversampling factor. Fractional positions use linear interpolation and hold the final sample at the
right edge. Each signal must have `ceil(TestSignal length * F / N)` samples. Only time-variant data is supported.
The default fixture assumes N = 8 and F = 1. It checks a slot change, note-on and a partial final interval.
For oversampled processing, use the alternate fixture (F = 1, 2, 4, 8 or 16):

```sh
snex_compiler process --input:tools/snex_compiler/examples/simulator/ModTimeline.snex --wrap-node \
    --js:tools/snex_compiler/examples/simulator/ModOversampling.js --backend:jit --oversample:16 --block-size:64
```

## Global cable simulation

```sh
snex_compiler process --input:tools/snex_compiler/examples/simulator/CableTimeline.snex --wrap-node --backend:debug --block-size:64
snex_compiler process --input:tools/snex_compiler/examples/simulator/CableTimeline.snex --wrap-node --backend:jit --block-size:fruity-loops --seed:42
snex_compiler process --input:tools/snex_compiler/examples/simulator/CableTimeline.snex --wrap-node --backend:snob --block-size:64
```

`RuntimeTargets.GlobalCables` maps cable IDs to initial values delivered before prepare. Root `GlobalCableEvents`
entries use `ID`, `Timestamp` and `Value`. Event-only cables start at zero. At each raster tick, parameter changes
run first, then cable broadcasts, then MIDI. The fixture checks immediate send-back without self-feedback at 24,
fan-out and MIDI ordering at 64, and independent cable B at 96. Omitting B's event should fail prepare with hash 66.

## Simulator timeline

```sh
snex_compiler process --input:tools/snex_compiler/examples/simulator/Timeline.snex --backend:debug --block-size:64
snex_compiler process --input:tools/snex_compiler/examples/simulator/Timeline.snex --backend:jit --optimizations:O0 --block-size:fruity-loops --seed:42
snex_compiler process --input:tools/snex_compiler/examples/simulator/Timeline.snex --backend:jit --optimizations:O3 --block-size:64
```

Debug and JIT O0 should run SNEX assertions named by `enum unit_tests` and capture `Console.dumpBuffer` snapshots. JIT O3 should strip both, while Javascript assertions and lifecycle listeners still check the output. The fixture checks a 48 kHz mono render, sparse audio files at independent rates, a Javascript callback, one MIDI note and fractional automation at precise sample positions. The output has 131 samples: 0.25 for samples 0-23, 0.5 for 24-63, 0.75 for 64-127 and 1.0 for 128-130. Add `--output:default` to inspect the WAV.

`fruity-loops` draws a new raster-aligned size between 16 and 400 for each host block. Its default seed is 1. `HiseEvents` and `ParameterEvents` are independent optional arrays. Their timestamps are absolute sample offsets. In-range events align to the nearest `HISE_EVENT_RASTER` tick before sorting (ties down, never past the last frame). The simulator merges both lists and splits host blocks at effective event boundaries. At equal timestamps, parameter changes run before MIDI events, preserving declaration order within each list. Parameter entries use `ID`, `Timestamp` and `Value` without a `Type` field, for example `{ ID: "Gain", Timestamp: 64, Value: 0.75 }`. Use the runtime ID from `#parameters`, not an index. `Listeners.onParameterChange(parameterId, value)` receives the same string. File paths in `TestSignal` and `ExternalData` are relative to the metadata file unless absolute.
