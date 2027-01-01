# Native-reference compiler system tests

Run from the repository root with the usual playground launcher. These tests require the standalone
playground with SNOB and graph preprocessing enabled. The library family uses in-memory project
sources. The separate CLI deployment tests use temporary projects and fresh processes.

```text
python tools/snex_playground/buildandtest.py --no-cdb --test:snex_system_tests
python tools/snex_playground/buildandtest.py --no-cdb --test:snex_system_tests --solo:standard
python tools/snex_playground/buildandtest.py --no-cdb --test:snex_system_tests --solo:exhaustive
python tools/snex_playground/buildandtest.py --no-cdb --test:snex_system_tests --solo:storage
python tools/snex_playground/buildandtest.py --no-cdb --test:snex_system_tests --solo:templates/paired-lines
python tools/snex_playground/buildandtest.py --no-cdb --test:snex_system_tests --solo:iteration/repeated-frame/mir-inline-loop
```

## Selection

| Selection | Current cases | Contract |
|---|---:|---|
| Default or `smoke` | 9 | Seven scalar triggers plus outer chains and nested wrappers on reloaded SNOB O3 |
| `standard` | 289 | 209 curated cases and 16 pairwise compositions on five backend configurations |
| `exhaustive` | 1076 | All 308 curated cases and 96 generated sources on eight configurations |
| `stress` | 96 | Only the 12 deeper compositions on eight configurations, separate from exhaustive |

A family, `family/fixture` or `family/fixture/config` searches the entire matrix, not just smoke.
Use exact segments. Case is ignored and underscores match hyphens. The suite sets its own backends
and passes; `--backend` and `--O` do not select permutations here.

- `interpreter`: interpreter without optimization passes.
- `mir-o0`, `mir-inline`, `mir-loop`, `mir-inline-loop`, `mir-o3`: no passes, Inlining alone,
  LoopOptimisation alone, exactly those two in that order, or the playground's full O3 pass list.
- `snob-o0`, `snob-o3`: export to memory, destroy the compiler and JIT object, load two runtimes
  and interleave identical input sequences. Neither instance may see the other's writes.
- `shared`: opt-in only for suitable fixtures. Alternate interpreter and MIR calls on the same
  roots, starting with the interpreter. Use at least three calls to check both directions.

Standard uses a fixed covering set, not a random sampler. For the two targeted MIR flags, O0 and O3
cover each selected fixture with each flag off and on. Both iteration fixtures, the alias loop, early return and
nested exits cover all four isolated flag combinations, even when other O3 passes mask them. This is
not pairwise coverage of every compiler pass or every possible source program.

The source cases include reversed declaration order for nested template banks, constructor order
with a shadowed namespace seed, nested loops of unequal widths, aliased reference arguments,
conditional and floating-point reference calls, and cascaded delay histories. For example, replay
`--solo:functions/alias-loop/mir-o0` to check that a reference accumulator retains every iteration.
Before the fix, input `0` returned `97` instead of `217` on MIR O0 and reloaded SNOB O0.

The final baseline also covers nested spans, `dyn` rebinding, wrapped indices, copy and construction
semantics, sibling instances, conditional mutation, loop exits and filter parameter changes. Replay
`--solo:dsp/stereo-ring/interpreter` for dependent local construction and `--solo:control/branch-state/mir-o3`
for the nested self-assignment regression. Both have independent expected sequences.

Run `--solo:libraries` for five cases on eight configurations. `version-isolation` links a pin and
latest with matching private names. `template-specialization` exercises two specializations and a
repeated placement. `instance-reuse` instantiates a second MIR object from the first and interleaves
stateful calls and resets, distinct from the `shared` interpreter/MIR configuration. `wrapped-composition`
replays the local nested-wrapper oracle with an imported node. `graph-equivalence` checks imported
and local DSL trees, drives native mul/add nodes with the lowered parameters, and compares samples
with handwritten SNEX and a formula. This is not a general graph-to-SNEX exporter or live HISE render.

For deployment, run `python -B -m unittest test_project_nodes.ProjectNodes.test_library_voices` from
`tools/snex_compiler` after a Debug compiler build. It checks project discovery, removes library and
consumer sources, then processes the published mono and poly artifacts in separate CLI processes.

Use smoke during normal development, standard for compiler changes and exhaustive before major
integrations. Grow the baseline in response to defects and new language interactions, not to meet a
permutation count. Keep smoke limited to representative triggers.

## Generated compositions

```text
python tools/snex_playground/buildandtest.py --no-cdb --test:snex_system_tests --solo:compositions
python tools/snex_playground/buildandtest.py --no-cdb --test:snex_system_tests --solo:compositions/event-block8-tanh-c2/mir-o0
python tools/snex_playground/buildandtest.py --no-cdb --test:snex_system_tests --solo:stress
python tools/snex_playground/buildandtest.py --no-cdb --test:snex_system_tests --solo:compositions/deep-block8-event-mul-c2/snob-o3
```

[Tests.cpp](compositions/Tests.cpp) instantiates the C++ types at build time and emits the corresponding
SNEX text in memory. There is no generated file or additional build step. The ID is
`compositions/[deep-]outer-inner-leaf-cN/config`. `compositions` alone runs the 768 non-stress cases.
Deep cases are available by exact source ID or `stress`, not included in family or exhaustive runs.

The bounded expression is `Outer<chain<fix<C, add>, Inner<Leaf>>>`. Both wrapper positions choose
`fix`, `frame`, `event` or `block8`. Leaves are `add`, `mul` or `tanh`, with one or two channels.
The first stage biases the input by 0.25. For lengths 5, 16 and 19, the second parameter is 0.5, 1 or
-0.75 respectively. The longer blocks include a note at sample 7. Check every sample against native
C++ and the independent add, multiply or tanh expression. Stress adds a 16-sample outer split to
all stereo cases with an event-wrapped leaf.

Standard uses each outer/inner pair once. For zero-based wrapper indices `i,j`, select leaf `(i+j)%3`
and width `1+(i+j)%2`. Each row and column covers every leaf and width. Sums 0 through 5 cover every
leaf/width pair. Recheck this property when changing the descriptor lists. Normal smoke runs skip
generation, but compiling the playground always instantiates the bounded native product.

Generated failure reports include the SNEX source and replay ID. Each configuration checks that live
compiler type counts return to baseline. Keep minimized examples under [regression](../test_files/regression/)
like `repeated_wrapper_frame.h`, `repeated_wrapper_event.h` and `repeated_wrapper_block.h`.

## Block wrapper tests

```text
python tools/snex_playground/buildandtest.py --no-cdb --test:snex_system_tests --solo:wrappers
python tools/snex_playground/buildandtest.py --no-cdb --test:snex_system_tests --solo:wrappers/outer-chain/snob-o3
python tools/snex_playground/buildandtest.py --no-cdb --test:snex_system_tests --solo:wrappers/nested-slices/interpreter
```

[Wrapper registration](wrappers/Tests.cpp) uses `runCases` with `int test(ProcessData<C>&, PrepareSpecs&)`.
The family supplies SNEX includes and native namespace aliases. Carry the fixture channel count through
library registration, export and reload. Each configuration prepares and processes fresh 5-, 16- and
19-sample blocks using native C++ and the selected backend. SNOB runs both loaded instances. Compare
samples with native output and independent expectations within `1e-6`. Verify caller specs and event metadata.

Pointwise tanh alone cannot prove callback boundaries. `slice-peaks` feeds a descending signal to `core::peak`.
For 19 samples the last frame, event slice and eight-sample chunk start at 18, 8 and 16 respectively.
The event at 16 is ignored. The three peaks, in units of 1/32, must therefore be 1, 11 and 3. The five-sample
case has no events and no fixed-block split. The 16-sample case dispatches two events at time zero and
ignores one at the boundary. All eight fixtures run on eight configurations each.

- `chain-tanh` places three wrappers inside a chain. `outer-chain` instead wraps entire stereo chains,
  checks both final peaks and applies `std::tanh` twice. `mono-chain` nests both wrappers around a mono chain.
- `nested-slices` wraps a handwritten node in both orders. It encodes the prepared block size, event count,
  local timestamp and slice lengths into the audio. The independent sequence checks that a fixed block
  rebases events for its child, an event wrapper consumes them once, and the final short tail survives.

## Add a fixture

1. Write `family/name.h` as plain common-subset C++/SNEX with `int test(int input)` or
   `float test(float input)`. Use ordinary globals, namespaces and functions when relevant. Do not
   put registration, includes, conditional compilation or regression metadata in the fixture.
2. In that family's `Tests.cpp`, include the header inside a unique namespace. Register the same
   relative path without the extension. See [templates](templates/Tests.cpp) and [DSP](dsp/Tests.cpp).
   Native `span` is `snex::Types::span`, not a standard-library substitute. Derive expected values
   independently, not by running the fixture on another backend.
3. For a new family only, include its `Tests.cpp` and call its `run` in the playground-only
   [runner](../../../hi_snex/unit_test/system/SystemTests.cpp). No project regeneration is needed.
4. Rebuild through the launcher and run the fixture by path. The native include and runtime source
   must come from the same checkout. Missing files and files newer than the executable fail the run.
   This timestamp check cannot detect backdated edits or copied binaries; rebuild cleanly if in doubt.

Example registration inside `run(SystemTests& suite)`:

```cpp
suite.check("templates/paired_lines", paired_lines::test, { 100, 1, 0 }, { 3753, 90, 53 }, { { "mir-o3" } });
```

Arguments after the function are inputs, independent outputs, coverage and optional absolute tolerance.
Coverage is `{ smokeIds, shared, flagPairs }`. Use `{}` for no smoke entries, no shared roots and
standard endpoints only. Set `flagPairs` for interactions requiring isolated passes in standard.
`check` compares scalar samples. Use exact integer expectations;
for floats specify a justified absolute tolerance in sample units. Non-finite results fail.

For scalar `check`, the native function runs once per input sequence, not once per backend. Its results are reused as
an immutable reference. Each backend starts fresh and keeps state across calls. Restore mutable native
globals in the family after `check` using their real initializers, as in [storage](storage/Tests.cpp).
Do not replace root initialization with a reset inside the shared function: that hides constructor bugs.

## Reproduce a failure

The runner flushes `Starting test:` and the replay arguments before compilation. A compiler abort
ends the in-process run. Use the last ID in the test log and omit `--no-cdb` on Windows for CDB.
For a numerical mismatch, the summary includes the zero-based step, input, independent expectation,
native value and observed result. Replay the whole sequence, not just the failing sample.

Reduce the source and input sequence to a focused `BEGIN_TEST_DATA` fixture under
[regression](../test_files/regression/). Preserve the exact passes in the reproduction notes, keep
the system test for the interaction, and retain the regression for the minimal compiler defect.
