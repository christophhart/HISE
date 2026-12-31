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

## Remaining platform comparison

Windows M5 correctness passed. Windows M6 and the historical Windows M0 cold timing comparison have not
been measured here. For a Windows follow-up, use the commands in [M5](M5-verification.md) at the M6
revision and report all three mode medians. To test the historical claim, compare the M0 and M6 Release
builds on the same host and workload, not two M6 modes or the saved M0 Debug executable.
