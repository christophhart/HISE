# Cold compile baseline

Checkout `f4c24b47c47952e45d17f8e20dbaab60c92dc57a`, Apple M2 Pro, macOS 15.4 arm64.
Maintainer-built Release binary SHA-256 `e159070cee6c161deeba0ec193e5b45d5758294c9bac6a2440e713580f49bb60`.
From the repository root:

```sh
python3 tools/snex_compiler/benchmark_compile.py tools/snex_compiler/Builds/MacOSX/build/Release/snex_compiler
```

Five shuffled rounds, one fresh `compile --optimizations:O3 --agent --time-report` and one fresh
unprofiled process per input per round. All 150 succeeded. The script prints the temporary output
folder; retain `metadata.json`, `samples.json`, `summary.json` and raw reports for comparisons.
Wall time includes process startup and JSON output. Profile totals cover the command only.
Phase values are separate inclusive medians in ms, not an additive breakdown. Wall is min/median/max.

| Input | Wall ms | Profile total | Registration | Frontend | MIR | Template attempts |
|---|---:|---:|---:|---:|---:|---:|
| Empty | 18.6/18.7/18.8 | 14.1 | 3.5 | 0.4 | 3.1 | 6 |
| WithCore | 37.1/37.4/38.3 | 32.6 | 16.5 | 0.4 | 8.1 | 202 |
| WithMath | 51.3/51.4/52.8 | 46.8 | 28.9 | 0.4 | 9.8 | 450 |
| WithBoth | 69.6/69.9/70.9 | 65.1 | 42.1 | 0.4 | 14.5 | 646 |
| WithAll | 78.7/78.8/79.6 | 73.8 | 50.1 | 0.5 | 14.8 | 718 |
| DriveVolume | 280.0/280.2/280.7 | 275.7 | 196.0 | 20.3 | 22.0 | 3233 |
| NestedRanges | 308.6/308.8/309.3 | 304.6 | 195.4 | 35.0 | 25.7 | 3331 |
| Gain0 | 265.1/265.2/265.5 | 260.8 | 195.5 | 15.0 | 19.8 | 3068 |
| Gain1 | 276.1/276.9/277.2 | 271.8 | 195.8 | 20.2 | 20.9 | 3149 |
| Gain2 | 289.4/290.0/293.0 | 285.3 | 195.8 | 27.2 | 22.7 | 3234 |
| Gain4 | 328.8/329.4/329.5 | 325.0 | 196.3 | 48.2 | 28.3 | 3434 |
| Gain8 | 481.7/482.3/485.0 | 477.6 | 196.1 | 134.3 | 53.0 | 3954 |
| Gain12 | 789.0/789.4/799.9 | 784.8 | 197.3 | 316.4 | 102.3 | 4634 |
| Gain16 | 1318.1/1320.6/1325.6 | 1320.5 | 198.3 | 656.1 | 185.3 | 5474 |
| Wide16 | 385.4/385.9/388.1 | 380.3 | 196.7 | 62.8 | 35.2 | 3708 |

Wide16 uses 17 sibling gains with one routed gain. Empty chains are ineligible. This matches Gain16's
node count but not its type mix, so it cannot isolate depth alone.

## Registration ownership

Measured parent groups for NestedRanges, with individual callers inferred from source. The profiler
aggregates siblings; it does not measure each caller independently. Paths below are relative to `hi_snex/`.

- Creating compiler: 2 calls, 50.6 ms. `snex_cli/snex_CommandLineRunner.cpp:1807` extracts interfaces
  and checks issues. `snex_parser/snex_jit_DiagnosticsParser.cpp:1536` registers preprocessor imports
  on a local diagnostics compiler. `snex_parser/snex_jit_SourceAnalysis.cpp:266` uses a second local
  compiler with parameter enums to inspect inherited setters when needed.
- SNOB source preparation: 4 calls, 96.5 ms. `snex_cpp_builder/snex_jit_SnexCppConverter.cpp:192`
  repeats diagnostics with expansion enabled to obtain enums. The other two contexts are the local
  declaration inspector and the callback transformer in `snex_library/snex_ExternalObjects.cpp:685,707`.
  They use the specialized source library list. The inspector resolves the voice specialization;
  the transformer lives through prepared-code transformation. Check equivalence of definitions,
  diagnostics, expansion and locations before trying to reuse any results.
- Registering libraries: 1 call, 23.8 ms. The export compiler at `snex_cpp_builder/snex_jit_SnexCppConverter.cpp:237`
  uses active libraries and survives through serialization.
- SNOB loading: 1 call, 24.4 ms. `snex_snob/SnobRuntime.cpp:232` independently resolves artifact
  imports after specialization and compiles in the new runtime scope. Keep this validation independent.
- The five handwritten controls only exhibit the last two groups. They are not wrapped XML equivalents.

## Playground and counters

`tools/snex_playground/Source/MainComponent.cpp:60` sends editor snapshots to `PlaygroundTaskRunner.cpp:332`.
`snex_public/snex_Session.cpp:285` creates a fresh compiler per compile, registers parsed includes,
then calls `compileJitAndInterpreter`. Both backends use one frontend result (`snex_public/snex_jit_JitCompiler.cpp:400`).
Block diagnostics and wrapper inspection can still apply, but callback registration on an already
registered compiler returns before profiling (`snex_library/snex_ExternalObjects.cpp:41`). Editor reports
are separate from compilation. CLI export and independent reload costs are not playground timings.

`snex_core/snex_jit_NamespaceHandler.cpp:799` counts entries before alias resolution, dependent types
and `makeClassType`. `registerComplexTypeOrReturnExisting` can return an existing type after factory work.
Direct `getExistingTemplateInstantiation` hits can bypass the entry counter. Distinguish lookup hits,
factory executions and retained unique types per compiler before attributing the depth curve.
Neither these counts nor paired/interactive wall times are measured by this CLI benchmark.

## Paired session benchmark

Run `python3 tools/snex_playground/buildandtest.py --test-release --no-cdb --test:snex_complex_tests --solo:session-compile-profile`
after rebuilding the Release playground. Omit `--test-release` for a Debug coverage check only.
Five fresh sessions per case each compile the same snapshot twice. A sixth session collects phase
profiles separately. This times `SnexSession::compile`, the worker portion of F5, not GUI latency,
saving, queueing, initial interface extraction, XML generation or audio tests. The playground context
uses `#pragma snexclusive` for generated namespaces. The wrapped context uses the network interface
and actual callback transformers. Both use session defaults for optimizations.

Release playground, same checkout and host as above, with the local session benchmark added.
Binary SHA-256 `ffa34d548dd3ea1aa0502e9c2188ccc33e9be70538a3da8b72cafdfd779d6982`.
All 40 unprofiled and 8 profiled compiles passed. Wall ms are min/median/max across five sessions
in one process. Registration ms are first/repeat from the separate profiled session, not medians.

| Input | Context | First wall ms | Repeat wall ms | Registration ms |
|---|---|---:|---:|---:|
| DriveVolume | Playground | 94.2/94.8/100.8 | 94.4/94.7/95.9 | 75.4/74.9 |
| NestedRanges | Playground | 101.3/101.6/101.6 | 100.8/100.9/101.4 | 76.0/74.8 |
| DriveVolume | Wrapped | 162.1/163.6/164.3 | 161.6/162.3/162.6 | 101.2/100.9 |
| NestedRanges | Wrapped | 201.4/201.7/202.8 | 202.3/202.4/207.5 | 100.3/100.1 |

Every profiled compile registered once on the main compiler and twice in preprocessing (50.1-51.1 ms
combined for the latter two). Wrapped mode also registered once for callback inspection. The raw
context does not exercise equivalent DSP callbacks. Treat the two contexts as separate baselines.
The preprocessing cost is shared across contexts, not a prediction of achievable savings.

## Network and depth suites

Append `--suite networks` or `--suite depth` to the CLI benchmark command above. Run separately,
not concurrently. Same Release CLI binary, host and five-round method as above. All 160 measured
compiles passed. Wall ms are unprofiled min/median/max; phase values are profiled medians in ms.
These are cold compilation measurements including independent reload, not DSP correctness tests.

| Network | Wall ms | Frontend | MIR |
|---|---:|---:|---:|
| Flat64 | 1927.6/1931.4/1939.4 | 1085.3 | 90.9 |
| Rack8x8 | 2533.6/2536.6/2539.2 | 1556.9 | 111.6 |
| Routed64 | 6672.7/6683.5/6704.9 | 5081.0 | 154.7 |
| Routed8x8 | 8022.5/8037.6/8044.5 | 6254.1 | 180.7 |
| DirectBus | 614.7/615.0/616.5 | 198.0 | 47.1 |
| NestedBus | 662.3/663.2/664.0 | 229.5 | 49.9 |
| FixBus | 680.2/680.5/684.8 | 234.2 | 49.5 |
| NestedFixBus | 731.4/733.2/735.1 | 269.2 | 52.7 |

- XML: 32 gain/tanh pairs in series, flat or grouped into eight chains of eight nodes. Eight public
  drive controls each target one gain, or four in Routed variants. This changes connection code and
  parameter types as well as automation. The 24 extra endpoints cost 4.75 s flat and 5.50 s grouped.
- Wrapped SNEX (`--wrap-node`): eight two-node gain/tanh stages. One mapped drive control fans out
  to eight gains directly or through four two-way `parameter::chain` branches. Fix variants add
  `wrap::fix<2, ...>` on each shaper, beyond the common channel wrappers. The extra wrappers cost
  66-70 ms. This does not predict `wrap::mod` performance. Trials of `wrap::frame`, `wrap::event`
  and `wrap::fix_block` on tanh failed with missing inliners and are excluded.

| Extra chains around one gain | Wall ms | Frontend | MIR |
|---|---:|---:|---:|
| 0 | 264.9/265.8/266.7 | 15.1 | 19.8 |
| 4 | 329.2/332.5/335.2 | 48.2 | 28.3 |
| 8 | 481.1/482.2/482.4 | 134.2 | 53.0 |
| 12 | 788.7/790.3/795.6 | 316.6 | 102.4 |
| 16 | 1319.1/1322.5/1328.5 | 656.3 | 185.6 |
| 20 | 2192.9/2193.6/2203.1 | 1239.1 | 311.5 |
| 24 | 3529.7/3531.1/3537.2 | 2177.9 | 492.4 |
| 32 | 8262.8/8276.2/8285.6 | 5675.2 | 1060.7 |

Within frontend scopes, sum `selfTime` by phase name per report, then take medians. `parse call`
grew from 1018 ms on Rack8x8 to 4485 ms on Routed8x8; symbol resolution grew from 322 to 1357 ms.
Gain32 spent 1955 ms in `parse call`, 1603 ms in template instantiation and 931 ms in symbol resolution.
Self time includes uninstrumented work. Investigate call parsing first; the timings alone do not
identify the underlying operation.

## Release comparison: debug type names disabled

Same checkout plus removal of the forced `SNEX_ENABLE_DEBUG_TYPENAMES` define, same host and flags.
Release CLI SHA-256 `af9c241e68a0c7c39f7ee397e2893a4f1c8894abf558a9f3dc1ea8b5c81b4eae`.
All 310 measured compiles passed across networks, depth and baseline. This does not test DSP parity.
Wall ms below are unprofiled min/median/max. Use the depth suite for repeated depth cases.

| Input | Before median | After min/median/max |
|---|---:|---:|
| Flat64 | 1931.4 | 782.1/783.4/785.8 |
| Rack8x8 | 2536.6 | 886.8/888.0/889.1 |
| Routed64 | 6683.5 | 1304.7/1307.2/1312.3 |
| Routed8x8 | 8037.6 | 1392.0/1393.9/1394.3 |
| DirectBus | 615.0 | 382.4/383.1/383.4 |
| NestedBus | 663.2 | 395.7/396.6/405.2 |
| FixBus | 680.5 | 413.0/413.5/417.8 |
| NestedFixBus | 733.2 | 424.9/425.8/433.7 |
| Gain0 | 265.8 | 222.2/222.4/222.9 |
| Gain1 | 276.9 | 229.3/229.7/230.2 |
| Gain2 | 290.0 | 237.7/238.2/238.7 |
| Gain4 | 332.5 | 262.3/262.7/266.1 |
| Gain8 | 482.2 | 342.6/343.0/348.2 |
| Gain12 | 790.3 | 485.6/485.9/491.6 |
| Gain16 | 1322.5 | 722.0/723.1/723.3 |
| Gain20 | 2193.6 | 1099.2/1099.6/1100.8 |
| Gain24 | 3531.1 | 1671.7/1674.3/1682.7 |
| Gain32 | 8276.2 | 3751.8/3754.3/3757.9 |
| Wide16 | 385.9 | 301.0/301.3/305.2 |
| DriveVolume | 280.2 | 232.4/232.6/234.0 |
| NestedRanges | 308.8 | 249.9/250.4/251.9 |
| Empty | 18.7 | 17.3/17.5/18.4 |
| WithCore | 37.4 | 32.5/32.7/33.7 |
| WithMath | 51.4 | 44.5/44.6/44.8 |
| WithBoth | 69.9 | 60.0/60.0/60.1 |
| WithAll | 78.8 | 67.8/67.8/69.8 |

Frontend `parse call` self time fell from 4485 to 159 ms on Routed8x8 and from 1955 to 224 ms
on Gain32. Gain32 now spends 1355 ms of frontend self time in `instantiate template class`.
The Gain16 minus Gain0 frontend median gap fell from 641.2 to 269.4 ms (58% reduction).

## Release comparison: pointer identity before structural equality

Same checkout, host and flags as above, debug type names still disabled. Release CLI SHA-256
`40ee109441a3699a65f35d09c1c6fbe174ae5930061764013dfd25d92f2954cb`.
All 160 depth and network compiles passed. Unprofiled wall min/median/max in ms:

| Depth case | Wall ms | Network | Wall ms |
|---|---:|---|---:|
| Gain0 | 221.2/221.4/221.6 | Flat64 | 780.7/781.0/783.9 |
| Gain4 | 261.4/261.6/262.0 | Rack8x8 | 884.5/884.9/894.5 |
| Gain8 | 340.1/340.8/345.6 | Routed64 | 1302.3/1302.8/1304.6 |
| Gain12 | 479.7/480.0/481.4 | Routed8x8 | 1386.0/1387.7/1388.7 |
| Gain16 | 706.4/706.6/707.7 | DirectBus | 381.4/382.1/386.2 |
| Gain20 | 1058.5/1061.2/1065.9 | NestedBus | 395.2/395.8/397.7 |
| Gain24 | 1580.3/1583.2/1588.3 | FixBus | 411.6/411.8/412.1 |
| Gain32 | 3407.3/3411.1/3420.8 | NestedFixBus | 423.9/424.1/425.1 |

Gain32 frontend template instantiation self time fell from 1355 to 1044 ms, with 10434 attempts
across the command in both builds. All eight network wall medians changed by less than 0.5%.

## Release comparison: dependent template fingerprints

Same checkout, host and flags, with fingerprints added to the pointer identity build. Release CLI SHA-256
`23c155d45edea6d3e8e007a3c77ffe7b40d79ad694f5f4b499718cc9b34af700`.
All 160 depth and network compiles passed. Unprofiled wall min/median/max in ms:

| Depth case | Wall ms | Network | Wall ms |
|---|---:|---|---:|
| Gain0 | 220.1/220.4/224.2 | Flat64 | 778.1/778.7/781.3 |
| Gain4 | 260.1/260.2/263.5 | Rack8x8 | 882.8/883.8/891.8 |
| Gain8 | 337.3/338.1/339.6 | Routed64 | 1299.0/1299.8/1301.0 |
| Gain12 | 468.6/468.9/470.6 | Routed8x8 | 1384.6/1385.2/1386.5 |
| Gain16 | 670.1/671.1/672.4 | DirectBus | 379.6/380.3/383.3 |
| Gain20 | 964.4/966.1/966.5 | FixBus | 410.0/410.2/410.3 |
| Gain24 | 1368.2/1369.0/1382.2 | NestedBus | 393.7/396.2/398.4 |
| Gain32 | 2603.9/2606.9/2609.2 | NestedFixBus | 422.1/422.8/423.1 |

Gain32 frontend median fell from 2005.5 to 1263.2 ms. Template instantiation self time within the
frontend fell from 1044.0 to 302.6 ms with 10434 attempts across the command. No network suite
median moved by more than 0.5%. Separately, the Debug playground suite passed 1272 cases.

## Release comparison: deferred MIR receiver labels

Same checkout, host and flags, with deferred labels added to the fingerprint build. Release CLI SHA-256
`cd379b283f41c223b52a8754ade2846f93e4ad0d5debc237a169651b95a84935`.
All 160 depth and network compiles passed. Unprofiled wall min/median/max in ms:

| Depth case | Wall ms | Network | Wall ms |
|---|---:|---|---:|
| Gain0 | 218.2/218.4/222.1 | Flat64 | 677.6/678.0/679.3 |
| Gain4 | 250.9/251.1/252.0 | Rack8x8 | 760.4/761.3/770.7 |
| Gain8 | 313.6/314.5/314.7 | Routed64 | 1086.4/1087.7/1091.0 |
| Gain12 | 420.5/421.3/423.1 | Routed8x8 | 1158.7/1159.9/1168.6 |
| Gain16 | 584.3/584.4/589.1 | DirectBus | 356.0/356.7/357.5 |
| Gain20 | 821.0/821.7/824.5 | FixBus | 381.7/382.4/382.7 |
| Gain24 | 1150.9/1152.0/1154.4 | NestedBus | 364.9/365.2/369.7 |
| Gain32 | 2167.0/2176.0/2178.6 | NestedFixBus | 390.6/391.5/396.1 |

Frontend medians dropped from 1263.2 to 872.2 ms on Gain32 and 444.5 to 236.6 ms on Routed8x8.
Separate macOS samples at 1 ms intervals found `StructType::getFunctionClass()` on 10/1894 and
5/988 main-thread stacks respectively. These samples do not include destruction after the call.
The Debug playground suite passed 1272 cases. No new Release playground timings were taken.

## Release comparison: shared type formatting buffer

Keep the change. Matched builds at b2277c122 (working tree before/after the formatter change),
Apple M2 Pro, macOS 15.4 arm64, Release snex_compiler, `--optimizations:O3 --agent`, with
`--wrap-node` for the network suite's handwritten inputs. Release executable SHA-256:

- Before: `aba28e0ef19dfd4a71620a0f373ecc4a65e6a673175cd396dece4aef5222fa53`
- After: `35149e4f0ebb7721400f7cc7eaa0a5401b2cd73065ebc2f5da3b5c496335ee7a`

Five fresh unprofiled CLI processes per row per build, wall min/median/max in ms. Repeated
Gain inputs are independent runs in the baseline and depth suites.

| Suite / input | Before | After |
|---|---:|---:|
| Baseline / Empty | 17.3/17.4/17.5 | 17.3/17.5/17.7 |
| WithAll | 66.8/66.9/67.0 | 66.7/66.9/67.1 |
| WithBoth | 59.3/59.3/59.6 | 59.0/59.3/60.1 |
| WithCore | 32.2/32.4/32.7 | 32.3/32.4/32.9 |
| WithMath | 44.1/44.3/44.4 | 44.2/44.3/44.4 |
| DriveVolume | 225.9/226.5/227.2 | 225.1/225.3/226.2 |
| NestedRanges | 242.9/243.0/243.8 | 241.4/241.8/244.3 |
| Wide16 | 288.6/288.7/289.9 | 284.1/285.0/292.7 |
| Gain0 | 217.4/217.7/219.1 | 216.7/217.0/217.5 |
| Gain1 | 224.1/224.3/224.5 | 223.1/223.3/224.4 |
| Gain2 | 231.3/231.5/232.0 | 230.4/230.7/237.2 |
| Gain4 | 250.4/250.6/252.1 | 248.2/248.9/252.5 |
| Gain8 | 313.9/314.3/316.9 | 305.6/305.8/308.1 |
| Gain12 | 420.2/420.8/426.5 | 399.3/401.2/405.2 |
| Gain16 | 583.0/583.3/587.9 | 541.6/542.2/549.0 |
| Depth / Gain0 | 218.0/219.1/221.7 | 217.0/217.4/220.9 |
| Gain4 | 250.7/251.1/251.7 | 248.5/248.9/252.4 |
| Gain8 | 313.5/314.3/316.8 | 305.9/306.1/306.9 |
| Gain12 | 420.4/420.9/422.0 | 400.2/400.6/401.3 |
| Gain16 | 582.8/583.5/584.2 | 542.2/542.5/543.5 |
| Gain20 | 821.5/821.6/824.3 | 747.9/748.9/766.5 |
| Gain24 | 1150.3/1152.3/1152.9 | 1027.7/1028.9/1032.2 |
| Gain32 | 2169.2/2175.9/2178.7 | 1891.2/1893.2/1903.0 |
| Networks / DirectBus | 355.5/355.8/365.2 | 341.6/342.1/343.9 |
| FixBus | 381.9/383.3/386.3 | 365.4/367.8/369.7 |
| Flat64 | 677.1/677.6/683.5 | 607.6/609.8/611.3 |
| NestedBus | 364.9/365.1/366.1 | 347.8/349.4/353.3 |
| NestedFixBus | 390.8/391.4/392.7 | 371.1/372.3/374.9 |
| Rack8x8 | 760.5/760.9/763.5 | 679.8/680.3/682.0 |
| Routed64 | 1086.0/1086.7/1094.1 | 912.8/915.2/916.9 |
| Routed8x8 | 1157.8/1158.7/1161.4 | 990.4/991.8/993.9 |

In separate Instruments Time Profiler runs on Routed8x8, StructType::toStringInternal appeared
on 406/1163 main-thread samples before, with allocator routines prominent. After passing one
UTF-8 buffer down through nested types and template lists, appendTypeString paths appeared on
235/996 samples. These are inclusive stack observations, not allocation counts or an isolated
measurement of operator<<. Filtering and identifier construction still occur.

Separate `--time-report` runs (median summed selfTime by label, ms) show AST serialization
falling from 414.2 to 248.7 on Routed8x8 and 207.6 to 129.2 on Rack8x8. Template instantiation
now leads both at 319.8 and 257.7 respectively. On Gain32, layouts fell from 444.2 to 310.2,
lookup from 323.0 to 272.5 and serialization from 177.4 to 99.1. Template instantiation still
leads at 486.6. Empty rose 0.1 ms with overlapping ranges; no material control regression.

All 310 measured compiles per build passed. Final SNOB files matched byte for byte for all
31 suite rows. Debug playground passed 1273 cases including recursive formatting and mutable
aliases. These are CLI timings, not Release playground timings or a full DSP parity check.

## Release comparison: MIR-only MemoryReference serialization

Keep both omissions. Same host, checkout, Release CLI and suite flags as above. Before is the
shared-buffer build. SHA-256 after skipping MemberType only, then both MemberType and ObjectType:

- `6f33a95f7deb9c27cb047badb0861b76c150166dc65218ccc5b38c99575cd1d8`
- `2a5e03b09c3d0962b3e600503569f80bac01b163c853af82d541e23dac552f22`

Instruments attributed 125/163 Routed8x8 and 67/83 Rack8x8 AST samples to the two type
formatters in MemoryReference. MIR uses the child address, offset and pointer flag. Only the
private MIR compilation tree omits these properties. Paired, interpreter and public trees stay full.

Cold reload: five fresh `process --input:NAME.snob --js:probe.js --output:out.wav --agent --time-report`
processes per build using the same O3 artifacts and the three-frame stereo signal in README.md.
These are profiled scope min/median/max in ms, not plugin instantiation or CLI wall time.
AST serialization is included in SNOB loading.

| Scope | Full | Skip MemberType | Skip both |
|---|---:|---:|---:|
| Routed8x8 load | 346.7/347.6/348.0 | 287.2/287.9/288.7 | 221.6/222.1/223.6 |
| Routed8x8 AST | 158.6/159.4/159.6 | 99.6/99.8/100.2 | 40.9/41.0/41.1 |
| Rack8x8 load | 219.6/219.8/219.9 | 189.1/189.5/189.7 | 156.1/156.2/156.6 |
| Rack8x8 AST | 82.4/82.4/82.5 | 52.2/52.3/52.4 | 21.7/21.8/21.9 |

Unprofiled CLI compile wall min/median/max in ms, five processes per row:

| Input | Full | Skip MemberType | Skip both |
|---|---:|---:|---:|
| Routed8x8 | 990.4/991.8/993.9 | 872.5/872.8/878.6 | 741.4/742.7/748.3 |
| Rack8x8 | 679.8/680.3/682.0 | 619.3/619.9/622.1 | 553.0/553.2/554.9 |
| Routed64 | 912.8/915.2/916.9 | 813.9/815.9/816.7 | 702.2/702.3/702.9 |
| Gain32 | 1891.2/1893.2/1903.0 | not run | 1802.2/1809.3/1813.1 |

All 80 intermediate network and 310 final suite compilations passed. Final SNOB bytes matched
for all 31 rows. Both variants matched the original eight short network WAVs byte for byte.
Debug playground passed 1274 cases, including public AST metadata after MIR-only compilation.
No missing lowering descriptors observed. The largest control median increase was 0.2 ms (WithBoth).
Frontend compilation now leads standalone Routed8x8 loading at 97.1 ms, then MIR at 56.3 ms.

## Release comparison: template definition copies and work counters

Keep the change. At 518409c96 on the same host and suite flags, compare the preceding MIR-only
build against Release SHA-256 `75f58c06f85b21fd8d73fdb48f560d5a0910508cff644a3de114ad3a0624bdc8`.
Scan by reference, retaining a local copy of the matched concrete callback across recursive
registration. The dependent type already copies its matched definition. No specialization cache.

| Input | Previous wall median | New wall min/median/max (ms) |
|---|---:|---:|
| Routed8x8 | 742.7 | 702.0/703.7/704.5 |
| Routed64 | 702.3 | 670.3/671.2/675.2 |
| Rack8x8 | 553.2 | 528.8/529.5/530.1 |
| Flat64 | 514.0 | 495.9/496.0/499.7 |
| Gain32 | 1809.3 | 1664.7/1672.3/1678.4 |
| Gain16 (depth) | 525.3 | 480.1/481.0/487.7 |
| Empty | 17.4 | 17.5/17.5/18.4 |

Five unprofiled CLI processes per row. Separate standalone profiled reloads using the same inputs
and probe above: Routed8x8 222.1 -> 216.2 ms, Rack8x8 156.2 -> 153.3 ms (medians). The new counters
and nested factory timer add profiling overhead; use unprofiled wall times for overall comparisons.

SNOB loading / frontend compilation in the suite profiles, grouped by the instantiation path:

| Input | Requests | Deferred | Aliases | Factories | Replaced factory results | Factory self ms |
|---|---:|---:|---:|---:|---:|---:|
| Routed8x8 | 1063 | 599 | 1 | 463 | 462 | 24.8 |
| Rack8x8 | 679 | 311 | 1 | 367 | 366 | 19.0 |
| Gain32 | 1508 | 1228 | 1 | 279 | 278 | 24.1 |

Routed8x8 visited 29983 definitions in each search. Final registrations performed 137139 distinct
candidate checks: 919 equivalent results, one same-pointer hit and 142 insertions. Internal factory
registrations are separate. Replacement alone does not establish that construction is skippable:
check merged defaults, initialization, validation and registration side effects before early reuse.
Instruments also sampled documentation binding inside the compiler tool's instantiation path;
do not assume the same cost in a headless plugin.

All 310 measured compiles passed with unchanged instantiation request counts and byte-identical
final SNOB files for all 31 suite rows. Eight short WAV probes matched. Debug playground passed
1274 cases. No post-change Release playground or exported plugin measurements.

## Release comparison: early channel type reuse

Keep the two built-in fast paths. A temporary per-factory probe attributed 230 of the 463 concrete
Routed8x8 reload frontend calls to ProcessData and 230 to FrameProcessor. Neither uses the general
TemplateClassBuilder. After validating the channel argument, reuse only finalized external types
with matching parameters in the same namespace handler. This avoids rebuilding members, binding
docs and registering supporting types and methods again. No new cache or cross-compiler sharing.

Same checkout, host and flags as above. Before is the definition-copy optimization with counters.
After Release SHA-256 `732e5143cbc0923f6d07fbe55a9f4efa0ce443ba94eb9e54dbaf1d67e0e4bfa5`.
Five unprofiled CLI processes per row, ms:

| Input | Previous wall median | New wall min/median/max |
|---|---:|---:|
| Routed8x8 | 703.7 | 495.3/495.7/496.1 |
| Routed64 | 671.2 | 456.3/456.5/461.9 |
| Rack8x8 | 529.5 | 344.0/344.5/347.1 |
| Flat64 | 496.0 | 305.9/306.1/308.9 |
| Gain32 | 1672.3 | 1498.6/1500.5/1512.2 |
| Gain16 (depth) | 481.0 | 344.5/345.0/345.6 |
| DriveVolume | 217.3 | 106.4/106.5/106.6 |
| NestedRanges | 231.4 | 118.7/119.3/120.2 |
| WithAll | 65.6 | 39.6/39.8/39.9 |
| Empty | 17.5 | 17.4/17.4/17.6 |

Standalone profiled SNOB loading with the same probe (five processes, min/median/max ms):
Routed8x8 215.6/216.2/219.0 -> 181.5/181.8/182.1; Rack8x8 152.8/153.3/153.7 -> 123.6/123.7/123.8.
Routed8x8 reload frontend in suite profiles: 230 early hits avoided the nested FrameProcessor
requests, leaving 233 concrete calls, two replaced results and 5.6 ms factory self time (was 24.8).
The number of new registrations remained 142. Gain32 still has 885078 distinct candidate checks.

All 310 measured compiles passed, all 31 final SNOB outputs and eight short WAV probes matched
byte for byte. Debug playground passed 1275 cases including direct factory identity and rejection
of zero channels. These are CLI measurements, not exported plugin startup times.

## Final local passes: line scans and plain type names

Time Profiler on standalone reload showed 36 samples in line scans out of 182 under Routed8x8
compilation, and 53 in matchesPlainName on Gain32. Count LF code units with std::count instead
of decoding each character. For dependent types, skip formatting the "template " display name
for plain queries. Explicit display names still take the full lookup path, and aliases are
checked first in the same registration order. Neither change adds state or an index.

Release medians in ms on the same machine. Standalone loading uses the three-frame probe above,
five fresh processes per executable and input, alternating executable order. CLI wall times use
five plain runs; the first column is the previous pass and only networks ran between changes.

| Measurement | Before | LF count | Both |
|---|---:|---:|---:|
| Routed8x8 CLI | 496 | 436 | 390 |
| Rack8x8 CLI | 345 | 314 | 298 |
| Gain32 CLI | 1501 | - | 1278 |
| Gain16 CLI (depth) | 345 | - | 307 |
| Routed8x8 SNOB loading | 181.7 | 152.8 | 135.6 |
| Rack8x8 SNOB loading | 123.8 | 108.9 | 102.2 |
| Gain32 SNOB loading | 590.7 | 583.0 | 529.2 |

Final networks, depth and baseline runs passed (155 plain and 155 profiled). All 31 final
SNOB files matched the preceding suite outputs byte for byte. WAVs matched across all three
executables for the eight networks and Gain32. Debug playground passed 1275 cases.
Stop here for this round. Deep networks still incur recursive data layout work and linear
lookups. Reprofile before considering any architectural changes in a future round.

## Windows x64 Release merge verification

Compared the saved Windows compiler with a maintainer rebuild of `snex_fft` (`2660523df`)
merged with `snex-compile-performance` (`2e7998e35`) on the same Intel Family 6 Model 158
Stepping 12 host. The saved executable identifies the baseline, not the benchmark checkout's
HEAD. Compiler SHA-256:

- Before: `e2c387d610a4cb0d5bd75b7f32a5b38cf79b071d72f93fea38e9cf7f4ada60d1`
- After: `f31dcde5af74e0818abca44b28ce659702ad0438cf183dc82d545b1033580ea0`

Ran `benchmark_compile.py <exe> --suite <suite>` serially, before then after per suite.
Wall times are medians of five fresh unprofiled processes per row and executable. Speedups
use unrounded medians. Repeated Gain fixtures are independent runs in different suites.

| Suite | Fixture | Before ms | After ms | Speedup |
|---|---|---:|---:|---:|
| baseline | Empty | 98.3 | 91.8 | 1.07x |
| baseline | WithCore | 142.8 | 107.7 | 1.33x |
| baseline | WithMath | 178.8 | 114.5 | 1.56x |
| baseline | WithBoth | 223.1 | 129.6 | 1.72x |
| baseline | WithAll | 247.0 | 138.4 | 1.78x |
| baseline | DriveVolume | 758.3 | 279.9 | 2.71x |
| baseline | NestedRanges | 820.5 | 299.5 | 2.74x |
| baseline | Wide16 | 1013.0 | 345.9 | 2.93x |
| baseline | Gain0 | 710.6 | 273.5 | 2.60x |
| baseline | Gain1 | 747.7 | 279.0 | 2.68x |
| baseline | Gain2 | 770.8 | 286.8 | 2.69x |
| baseline | Gain4 | 875.4 | 307.4 | 2.85x |
| baseline | Gain8 | 1246.1 | 367.5 | 3.39x |
| baseline | Gain12 | 1945.0 | 473.1 | 4.11x |
| baseline | Gain16 | 3165.4 | 631.4 | 5.01x |
| networks | DirectBus | 1548.4 | 384.9 | 4.02x |
| networks | FixBus | 1698.6 | 400.2 | 4.24x |
| networks | Flat64 | 4638.9 | 594.2 | 7.81x |
| networks | NestedBus | 1669.3 | 390.7 | 4.27x |
| networks | NestedFixBus | 1833.5 | 406.9 | 4.51x |
| networks | Rack8x8 | 6063.6 | 642.0 | 9.44x |
| networks | Routed64 | 15766.2 | 739.3 | 21.32x |
| networks | Routed8x8 | 18938.4 | 789.4 | 23.99x |
| depth | Gain0 | 713.8 | 273.6 | 2.61x |
| depth | Gain4 | 879.7 | 307.1 | 2.86x |
| depth | Gain8 | 1245.8 | 369.5 | 3.37x |
| depth | Gain12 | 1954.4 | 478.5 | 4.08x |
| depth | Gain16 | 3183.2 | 638.1 | 4.99x |
| depth | Gain20 | 5148.5 | 866.0 | 5.95x |
| depth | Gain24 | 8085.6 | 1195.5 | 6.76x |
| depth | Gain32 | 18629.4 | 2196.2 | 8.48x |

Five separate `--time-report` runs per row showed the largest Routed8x8 gain in frontend
compilation (14429.5 to 233.0 ms median). Registration fell from 497.3 to 120.1 ms with
eight passes in both builds. MIR compilation fell from 352.4 to 206.0 ms. The Windows
speedups for Routed8x8, Rack8x8 and Gain32 exceeded the corresponding macOS ratios
(20.61x, 8.51x and 6.48x). These are within-host comparisons, not absolute CPU comparisons.

Both compilers passed 155 plain and 155 profiled invocations each. All 31 final SNOB pairs
matched byte for byte. The rebuilt Release playground passed 1275 cases each with interpreter
and JIT at O0 and O3 (5100 passes, zero failures). Windows verification did not repeat the
standalone reload timings or audio probes and did not measure exported plugin startup.
