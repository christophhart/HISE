# M5 review - Network XML to standalone SNOB

**Recommendation:** review the prototype at R after maintainer sign-off. The supported XML networks now compile, reload without their authoring files and reproduce the reference samples. This is not a library-wide or live-host acceptance claim.

## Implementation

- `snex_Input.cpp` recognizes Network XML and passes the attached root to `ValueTreeBuilder::createJitCode()`. Existing M4 validation owns eligibility. No DSL round trip, second property registry or generated file dependency. XML ID, not filename, selects the node and `#parameters` owner. The original URI locates JS and diagnostics. Compiler offsets refer to generated source; use `--dump-source:Inspect.snex`.
- `snex_CommandLineRunner.cpp` automatically wraps the source, uses XML channel count and rejects conflicting widths and `--poly`. XML `validate` runs the real compiler and artifact validation without publication. `compile` validates bytes before writing. Default output replaces only the last extension. `process` uses the ordinary scenario/JS runner.
- `MultiBackendFactory` supplies optional in-memory source through `RawStringProvider`, retaining factory callback registration. `SnobCallableObject` passes the provider to the existing converter after runtime callables are registered. No new SNOB format, execution engine, DLL generator change or experimental guard.
- A separate serial oracle initially failed with `inliner for Serial_1__setParameter_0_vd not found`. `StructType::finaliseAlignment` now keeps base arguments in layout resolution rather than appending them to the derived template identity. `BlockParser` respects a locally declared method template before falling back to an inherited method. The unchanged derived setter now runs in JIT, interpreter and reloaded SNOB. Stereo silence changes from 0 to 0.125 exactly at sample 128 of 513; split remains rejected, not a claimed parallel implementation.

## Evidence (macOS Debug)

48 kHz, 2049 frames per channel. XML O3 JIT and interpreter at block 64 and fresh-process SNOB at 1, 64 and 128 matched exactly in 24-bit PCM after deleting XML and source dumps. DriveVolume also matched the handwritten D0 JIT render exactly. Maximum absolute error against the double-precision gain/tanh model (limit 0.00002):

| Fixture | Samples | Maximum error |
|---|---:|---:|
| DriveVolume mono | 2049 | 0.0000078851 |
| DriveVolume stereo | 4098 | 0.0000078851 |
| NestedRanges stereo | 4098 | 0.0000064059 |

- Checked defaults, 10 ms ramps, fan-out and automation (timestamp 641 aligned to 640 on the 8-sample raster, then 1280). Compared metadata, parameter order, callbacks and properties across validation, compile and reload. Two simultaneously live DriveVolume instances restored parameters from one artifact and advanced different ramps independently at frames 0, 240 and 480.
- Playground: 1006 passed, including DLL goldens. Focused CLI: 25 passed, one existing independent zstd payload inspection skipped (requires Python 3.14). Both suites completed with `caffeinate -i` after earlier timeouts. [CLI examples](../../../../tools/snex_compiler/README.md#compile-a-scriptnode-network-prototype) also produced byte-identical WAVs after deleting XML and dump.
- Negative tests cover invalid XML, parameter XML, unsupported factories/sections, connection targets, ranges, duplicate parameters, channel conflicts, voice mode and a downstream compiler error. A failed recompile preserved the existing SNOB.

## Boundaries for R

- DriveVolume DSL expansion matched the fixture's fields on 4 nodes, 9 parameters and 2 connections. The writer also emits extra authoring/range metadata outside M4 eligibility. This is a structural comparison, not direct `#graph` deployment. XML has no declared units in these fixtures; the handwritten D0 interface additionally labels dB.
- No fresh HISE capture, MIDI delivery proof, mid-stream reset proof, polyphonic isolation, Release, cross-platform or plugin integration test. The D0 live comparison remains separate. Modulation and external Table execution and reload belong to post-R M4.1 after metadata C4.1.
