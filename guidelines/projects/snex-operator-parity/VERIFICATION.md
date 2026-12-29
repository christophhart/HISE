# G - Regression verification

Debug macOS arm64, `python3 tools/snex_playground/buildandtest.py --no-cdb --backend:<backend> --O:<level>`.

| Backend override | O0 | O3 |
| --- | --- | --- |
| interpreter | 1262 cases passed | 1262 cases passed |
| JIT | 1262 cases passed | 1262 cases passed |

Backend overrides apply to compiler defaults. The operator matrix and Half test explicitly select all four modes internally.

`--test:graph_foundation --solo:half-integer` passed. The recreated graph emitted `input / (20000)` through control.cable_expr. Both backends at O0 and O3 matched native C++ for 0, 10000 and 20000 Hz and stereo math.mul samples. This is a playground integration check, not a deployed ScriptFX or exported DLL render.

## Resolved AArch64 leaf return crash

Reproduce with `python3 tools/snex_playground/buildandtest.py --no-cdb --backend:JIT --O:O3 --test:snex_test_files --solo:stress_tests_nested_loops_calls_h`.

The full run and focused run exited -10. macOS reported EXC_BAD_ACCESS in generated code called by FunctionData::callInternal<int, int>. The same focused command failed with -10 in a separate Debug playground build using hi_snex archived from pre-project 4c6621936f and the same surrounding modules and generated project. The test visits 256 combinations of eight nested loops and calls an eight-argument helper. No failing test was removed.

Inlining alone reproduced the crash; all O3 passes except Inlining passed. The crash report showed the expected sum (32640) and count (256), but both LR and PC were 2. MIR can allocate x30 as a temporary. Once the helper was inlined, the AArch64 leaf fast path omitted the frame that saves and restores x30. The fast path now requires the register to be unused. The existing nested loop test passed with Inlining alone and O3, then all four full runs passed.
