# M6 - Automatic reuse of eligible live SNOB programs

`Runtime::load` now acquires an eligible live program by default. See the [runtime contract](../../snex/runtime.md).
No persistent machine-code cache, source-JIT lookup, TLS selector or changes to SNOB v10.

## Apple Silicon verification

M2 Pro, same generated projects as [M5](M5-verification.md). `python3 tools/snex_compiler/buildandtest.py
--benchmark instances` runs all six trial orders with one fresh process per mode per order, 16 live
runtimes per process. The repeated statistic is a median of 15 operations, then a median of six processes.
Each mode verifies code and root identity. Both shared paths check concurrent InstanceEcho streams with
independent levels and automation, continuing the survivor after either destruction order.

| Median | Reuse disabled | Explicit | Automatic |
|---|---:|---:|---:|
| First load (ms) | 15.5907 | 15.60375 | 15.54955 |
| Additional live instance (ms) | 13.44645 | 0.0162705 | 0.933625 |
| Destroy 15 (ms) | 2.373725 | 0.053854 | 0.583375 |
| Destroy last (ms) | 0.164688 | 0.15075 | 0.1568955 |
| RSS at 1 (bytes) | 12730368 | 12730368 | 12746752 |
| RSS at 16 (bytes) | 33210368 | 12746752 | 16007168 |
| Peak RSS (bytes) | 33259520 | 12795904 | 16089088 |
| Block ns/stereo frame | 4.310995 | 4.32332 | 4.314705 |
| Frame ns/stereo frame | 2.705615 | 2.71059 | 2.71229 |
| Parameter ns/call | 0.85778 | 0.85777 | 0.85875 |

A validated automatic hit was 14.40x faster than an independent repeat load (14.43x on the first run).
Explicit construction without artifact processing was 826.43x faster. RSS at 16 fell by 51.8% with
automatic reuse. One shared program used 2816 code bytes in 16384 reserved bytes; each root image was
368 bytes. RSS includes allocator retention and is not a direct sum of live allocations. The first-load
spread was below 0.4% on this machine. Logs: `~/snex-mir-M6/instances-final.log`.

Debug: 1285 playground tests passed. A synchronized cold race checked the compiler count increased by
one, roots differed, an explicit sibling preserved availability and last release forced recompilation.
Tests cover changed source with unchanged source hash, optimization and runtime definitions, unrelated
definitions, host exclusion, invalid metadata and failed compilation preserving the live binding. The
M3 native placement failure test exercises the same shared construction path and verifies reverse rollback.
All three forwarding checks and four exact M0 fixtures passed. The focused CLI ran 29 passes plus the
Python 3.14-only zstd skip. No full HISE build was run.

## Windows x64 verification at a384e5e39

Windows 10 x64, MSVC v145, Python 3.13.15, JUCE `abf69e4a7` as in [M5](M5-verification.md).
The isolated source archive used the existing Visual Studio 2026 projects. The first playground run
failed two DLL header byte comparisons: archive extraction converted the LF-only DriveVolume and
NestedRanges headers to CRLF. Restoring the two original Git blobs without regenerating expectations
gave 1285 passing playground cases with `--no-cdb`. All three forwarding checks passed. Focused CLI:
29 passed, one skipped (independent zstd inspection requires Python 3.14).

The original [M0 archive](M0-baseline.md) passed its SHA-256 check. `replay --windows-m0` matched all
four fixtures and rejected all four v9 variants. Raw returned `[7, 22, 76]`. DriveVolume matched the
[M1 Windows reference](M1-verification.md), not the Apple Silicon PCM. No tolerance was applied.

| Fixture | PCM SHA-256 |
|---|---|
| DriveVolume | `2319b575126c1903b1cefd01a583e2ce2e706ea688da6d88bb16902a8eeae85f` |
| RuntimeTargets | `8e6c4cc346a58af1a58f7a5cde69a6ed5520a2196d9a457f35c85e0d5ff92a10` |
| InstanceEcho | `9b532d01573c835717d4f10edbe5cda3b81ec92965e9347a212b4c191d34d894` |

Release InstanceEcho used the same six balanced orders and 16 live runtimes per process as above.

| Median | Reuse disabled | Explicit | Automatic |
|---|---:|---:|---:|
| First load (ms) | 33.3137 | 33.58015 | 33.71935 |
| Additional live instance (ms) | 27.31555 | 0.03995 | 2.0116 |
| Destroy 15 (ms) | 9.15055 | 0.0957 | 2.035 |
| Destroy last (ms) | 0.834 | 0.83935 | 0.84395 |
| RSS at 1 (bytes) | 14815232 | 14802944 | 14850048 |
| RSS at 16 (bytes) | 38932480 | 14962688 | 19189760 |
| Peak RSS (bytes) | 38961152 | 15755264 | 19210240 |
| Block ns/stereo frame | 17.1218 | 17.12665 | 17.1424 |
| Frame ns/stereo frame | 16.249 | 16.99685 | 16.9236 |
| Parameter ns/call | 2.48516 | 2.522875 | 2.43864 |

Validated automatic hits were 13.58x faster than independent repeat loads and reduced RSS at 16 by
50.7%. Explicit siblings skipped artifact processing, giving 683.74x and 61.6% lower RSS. Each program
used 2896 of 4096 reserved code bytes; each root image was 368 bytes. The first-load spread across M6
modes was 1.22%. This does not establish historical parity with a same-host M0 Release build.

The separate 15-case compilation baseline stopped before timing because `benchmark_compile.py` needs
`git rev-parse HEAD` and the isolated archive had no Git metadata. No Windows M6 compilation baseline
or full HISE build is claimed. Local logs: `D:/m6-DRY3t0/`.
