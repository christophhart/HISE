# M1 - Hidden instance verification

Regression gate passed on Apple Silicon and Windows x64. No changes to global storage,
program sharing, v10, native imports or interpreter calling convention. See [runtime](../../snex/runtime.md).
The C++ lookup API now returns a borrowed binding, not a bare address.

## Apple Silicon

Same machine as [M0](M0-baseline.md), logs in `~/snex-mir-M1/`.

- Debug playground: 1276 passed. `snob_execution`: 7 passed, including a new raw compiler test for
  `float process(float)` exposing `float(float)`. The CLI reserves `process` for node callbacks;
  its rejection of this scalar signature is expected and was not relaxed.
- Debug compiler: `test_mir_forwarding` passed including non-inlined nested calls, receiver adjustment,
  native Math.sin and a complex return. MIR counts `rblk` as a leading physical parameter, so skip
  that result before validating the root. The root is not part of the public argument list.
- Runtime target dispatch now checks distinct non-null receivers on two live objects on all three
  backends. Previously the test required null receivers on MIR and SNOB.
- Focused CLI selection below: 26 passed and one Python 3.14-only zstd inspection skipped.
- `mir_fixtures.py replay` against M0: all four metadata checks, raw values, three exact PCM comparisons
  and four synthetic v9 rejections passed. See [M0 fixtures](M0-fixtures.md).
- Release `--benchmark instances` five-process medians: 15.6453 ms cold, 13.3769 ms repeated,
  4.30954 ns per stereo frame in blocks, 2.8279 ns in frame mode. All within 5% of M0 on this run.
  Both load paths still compile independently. These are not reuse timings.

## Windows x64 gate

PASS for M1 regression compatibility, per the maintainer-supplied Windows report. Compared `668163a65`
with `a98a65062` on Windows 10 x64, Visual Studio 2026 MSVC v145 Debug, Python 3.13.15, JUCE
`abf69e4a7` for both builds. M0 archive SHA-256 verified. Default CDB exceeded 15 minutes; the full
`--no-cdb` run passed 1276 cases. Debug compiler and non-inlined forwarding passed. Focused CLI:
26 passed, one Python 3.14-only zstd skip. All four v10 metadata checks and four synthetic v9
rejections passed. Raw outputs were `[7, 22, 76]`.

All three Windows M0 and M1 PCM streams matched bit for bit. Strict Mac archive replay fails on
DriveVolume: 24 of 4098 samples differ by exactly one 24-bit LSB on both Windows revisions. The
cause is not proven, but the difference predates M1. No tolerance or fixture changed. For M5 compare
Windows against these Windows M0 PCM SHA-256 values as well as reporting strict archive results:

```text
DriveVolume    2319b575126c1903b1cefd01a583e2ce2e706ea688da6d88bb16902a8eeae85f
RuntimeTargets 8e6c4cc346a58af1a58f7a5cde69a6ed5520a2196d9a457f35c85e0d5ff92a10
InstanceEcho   9b532d01573c835717d4f10edbe5cda3b81ec92965e9347a212b4c191d34d894
```

### Reproduction

Use this checkpoint and existing Visual Studio projects. Transfer `~/snex-mir-M0.eQcdFl/M0-v10.zip`
from the Mac unchanged (hash in M0-baseline.md). Do not regenerate the inputs with the new compiler.
From the repository root in PowerShell, with the zip in Downloads:

```powershell
$fixtures = Join-Path $env:TEMP 'snex-mir-M0'
Expand-Archive "$HOME\Downloads\M0-v10.zip" -DestinationPath $fixtures
python tools/snex_playground/buildandtest.py
python tools/snex_compiler/buildandtest.py --build-only
python -B tools/snex_compiler/mir_fixtures.py replay "$fixtures\v10"
Push-Location tools/snex_compiler
python -B -m unittest -v test_mir_forwarding
python -B -m unittest -v test_cli_additions.CliAdditions -k callback -k wrapped -k parameter -k deployment -k generic_chain -k snob
Pop-Location
```

Report suite totals, skips, replay output and any diagnostics. A cross-platform PCM difference needs
investigation against the same Windows M0 build, not a silently changed tolerance.
