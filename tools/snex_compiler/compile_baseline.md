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
