# M1 - Hidden instance verification

Implementation checkpoint only. Windows x64 is required before M2. No changes to global storage,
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
investigation against the same Windows M0 build, not a silently changed tolerance. No M2 work until
Windows results have been checked.
