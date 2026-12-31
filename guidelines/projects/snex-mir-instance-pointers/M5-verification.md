# M5 - Explicit instantiation before automatic reuse

## Apple Silicon

M2 Pro, same checkout and compiler settings as [M0](M0-performance.md). Release `--benchmark instances`
exports O3 InstanceEcho (1351 bytes) once. Five fresh processes per mode, 16 live objects per process.
The repeated metric is the median of 15 operations per process, then the median across processes.
The cold load includes validation, compilation, first instance creation and local compiler destruction.
Explicit instantiation includes new runtime state, fresh roots, construction, metadata copy, binding
and interface verification. It skips decompression and compilation. Neither path times file reads.

| Median | M0 independent | M5 independent | M5 explicit |
|---|---:|---:|---:|
| First load (ms) | 15.5497 | 15.6710 | 15.5994 |
| Next load or sibling (ms) | 13.3495 | 13.4837 | 0.016292 |
| Destroy 15 (ms) | 2.38879 | 2.35342 | 0.051792 |
| Destroy last (ms) | 0.16225 | 0.165042 | 0.156250 |
| RSS before load (bytes) | 4243456 | 4292608 | 4292608 |
| RSS at 1 | 12615680 | 12730368 | 12730368 |
| RSS at 16 / peak at 16 | 32964608 | 33210368 | 12730368 |
| RSS back at 1 | 30670848 | 30932992 | 12779520 |
| RSS after last | 30670848 | 30916608 | 12763136 |
| Peak RSS | 32980992 | 33243136 | 12779520 |
| Block ns/stereo frame | 4.30594 | 4.31261 | 4.30959 |
| Frame ns/stereo frame | 2.78419 | 2.70621 | 2.70671 |
| Parameter ns/call | not measured | 0.858784 | 0.857770 |

Explicit construction was 827.63x faster than an independent repeated load on this fixture. A previous
run measured 821.25x. This is not a cache hit timing. Each linked context used 2816 bytes including
alignment and reserved 16384 executable bytes. Independent loads had distinct process addresses; all
siblings had the same code and distinct roots. Each root image was 368 bytes, excluding metadata,
allocator slack and external storage. RSS includes allocator retention and page rounding; identical RSS
at 1 and 16 is not evidence that siblings allocate nothing. The executable grew from 18266704 to
18295680 bytes, including benchmark code. Across 15 `--benchmark baseline` cases the largest increase
in total runtime was 0.70% (Gain8). Logs: `~/snex-mir-M5/{instances,baseline}.log`.

The Release check runs two streams with separate slider packs, automation and inputs for 65568 stereo
frames per stream, then 2049 more frames on the survivor, in both teardown orders. The arithmetic
oracle uses the existing 3/8388608 bound; pre-change fixture PCM replay separately requires exact bytes.
Debug: 1283 playground, three forwarding checks, 29 focused CLI passes plus one Python 3.14-only skip,
four exact M0 replays. FFT siblings have distinct fresh players after preparation and the existing
runtime survives failed replacement. The 5% cold/DSP and 10x construction investigation thresholds
were not triggered. Windows verification is outstanding. Do not start automatic reuse before that gate.

## Windows x64 handoff

Verify only. Do not edit sources, stage, commit, advance milestones or regenerate the archive. Use the
M5 commit on `snex-mir-instance-pointers`, the existing generated projects and the original `M0-v10.zip`
in the repository root. Start in PowerShell at the repo root. Check each exit code and stop on failure.

```powershell
git log -1 --oneline
Get-FileHash .\M0-v10.zip -Algorithm SHA256
$tmp = Join-Path $env:TEMP (New-Guid).Guid
Expand-Archive .\M0-v10.zip -DestinationPath $tmp
python tools/snex_playground/buildandtest.py --no-cdb
python tools/snex_compiler/buildandtest.py --build-only
python -B tools/snex_compiler/mir_fixtures.py replay "$tmp\v10" --windows-m0
Push-Location tools/snex_compiler
python -B -m unittest -v test_mir_forwarding
python -B -m unittest -v test_cli_additions.CliAdditions -k callback -k wrapped -k parameter -k deployment -k generic_chain -k snob -k scenario
Pop-Location
python tools/snex_compiler/buildandtest.py --benchmark instances
python tools/snex_compiler/buildandtest.py --benchmark baseline
```

Compare the archive digest to [M0](M0-baseline.md). `--windows-m0` requires the exact independent
Windows M0 DriveVolume hash documented in [M1](M1-verification.md); it does not apply an LSB tolerance.
The other fixtures use the unchanged archive. Report revision, toolchain, test totals and skips, PCM
hashes, both median rows and the ratio. Report any failures without fixing them. Compare timings within
the Windows machine, not against Apple Silicon. A missing Windows M0 performance run is not evidence of
performance parity. Do not start M6.
