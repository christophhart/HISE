# M0 - Pre-change SNOB v10 fixtures

Capture and independent replay both passed using the existing Mac Debug executable at
`tools/snex_compiler/Builds/MacOSX/build/Debug/snex_compiler` (SHA-256
`6ba65e47a2d991da46e5070b2e209fab36c9f95c15ffb68c67c51ad2cf89b0fb`). No build was run.
The unified capture includes InstanceEcho; its SNOB WAV also matched the earlier independent test capture.

## Commands from repository root

```sh
D="$HOME/snex-mir-M0.eQcdFl/v10"
# Already captured. This refuses to overwrite an existing directory.
python3 -B tools/snex_compiler/mir_fixtures.py capture "$D"
# Run this alone against subsequent Debug executables. No source compilation.
python3 -B tools/snex_compiler/mir_fixtures.py replay "$D"
```

Use `--compiler /absolute/path/to/Debug/snex_compiler` to select another existing executable.
Capture compiles with `--optimizations:O3`, retains sources and includes a source-free replay.
Replay checks `sha256.json`, copies only SNOBs and runtime inputs into clean temporary directories,
compares full `validate --agent` metadata with `metadata.json`, and runs fresh CLI processes.
Each case also rejected `v9.snob` with `Unsupported SNOB version` (see `rejection.txt`). This is a
synthetic negative fixture: only the little-endian version at offset 4 changed from 10 to 9.

## Observations

- `Raw/`: `calculate(int x)` computes `3*x + bias` with root `bias = 7`. Source and SNOB returned
  `[7, 22, 76]` for `[0, 5, 23]` (`args.json`, `expected.json`). No audio or external data.
- `DriveVolume/`: handwritten `graph_tests/handwritten/DriveVolume.snex` with `--wrap-node`.
  Drive changes to 12 at sample 641 and Volume to -12 at 1280. Note 60 starts at 1280 and ends at 1537.
- `RuntimeTargets/`: `tools/snex_playground/network_fixtures/RuntimeTargets.xml` compiled directly,
  retaining `generated.snex`. The JS supplies pitch, extra and global modulation signals, VolumeCable
  and Other. Amount changes to 0.875 at 1024. VolumeCable changes from 0.25 to 0.75 at 512 and 0.5
  at 1536. Identical left inputs at 0, 512 and 1536 produced distinct signed PCM values 523606,
  1554687 and 1043148 respectively. This checks cable response, not each modulator in isolation.

- `InstanceEcho/`: two 37-sample delay histories, per-channel slider levels and feedback events at
  656 and 1280. See [baseline](M0-baseline.md) for the independent sample check.

All three processors retain 2049 stereo frames at 48000 Hz (`input.wav`, 16-bit), companion JS automation
and 24-bit `jit.wav` and `snob.wav`. At block size 64 all three source-free renders matched JIT and retained
SNOB PCM byte for byte. SHA-256 of interleaved output PCM, excluding WAV headers:

```text
InstanceEcho   9b532d01573c835717d4f10edbe5cda3b81ec92965e9347a212b4c191d34d894
DriveVolume    446b6070b6da3b1fdeef0a15cfa7f2b34ff0ee5f79dd2f14260a1f85cfad1c6b
RuntimeTargets 8e6c4cc346a58af1a58f7a5cde69a6ed5520a2196d9a457f35c85e0d5ff92a10
```
