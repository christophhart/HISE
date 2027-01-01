# M0 - Before the hidden root

Source `3d1cdc7e57e8a4fe4b9ef9462d3c7806f86953da` includes `5dcd88148`. Apple Silicon Mac14,12,
16 GiB, arm64, macOS 15.4 (24E248), Xcode 16.3 (16E140), Apple clang 17.0.0 (1700.0.13.3).
Local JUCE `2959db90a` differs from the gitlink `aee60ea13` only in Projucer and its Mac exporter.
Used existing Xcode projects, no regeneration. Compiler C++17 Debug (-O0), Release (-O3). SNEX pass
presets below are independent of the C++ flags and of MIR codegen level 3.

Local evidence: `~/snex-mir-M0.eQcdFl/` on the baseline Mac. Keep the original artifacts for replay;
compiling a new artifact with a changed compiler is not a compatibility test. See the
[caller inventory](M0-callers.md), [ownership audit](M0-storage.md) and [v10 replay](M0-fixtures.md).

See [Release results](M0-performance.md) for the repeated-load benchmark. Its new caller at
`tools/snex_compiler/Source/InstanceBenchmark.cpp:78-82` must migrate with both runtime lookups in M1.
The original `--benchmark baseline` compilation log is `release.log`; it is not an instance measurement.
For Windows transfer, `M0-v10.zip` contains `v10/` with the replay inventory, SHA-256
`c9980169c2d623a18e40ece29cf3c2aaa8811e5dbe09fd9a0adede51a7733296` (archive).

## Debug checks

- `python3 tools/snex_playground/buildandtest.py`: 1275 passed. With
  `--test:snex_fft_tests --solo:native-root-lifetime`: one passed. The complex suite does not own it.
- `python3 tools/snex_compiler/buildandtest.py --build-only` succeeded. From `tools/snex_compiler`,
  `python3 -B -m unittest -v test_cli_additions.CliAdditions -k snob -k drive_volume`: 11 passed,
  one skipped (Python 3.14 independent zstd inspection unavailable). Expanded run using
  `-k callback -k wrapped -k parameter -k deployment -k generic_chain -k snob`: 26 passed, same skip.
- Copy `tools/snex_playground/test_files/inheritance/template_{root_constructor,plain_parameter}.h`
  individually to `.snex` files. Debug compiler `run --backend:jit --function:main --args:12`
  with `--input:<file>` and each of `--optimizations:O0` and `--optimizations:O3` returned 66 and 32
  respectively at both levels. O3 root constructor also logged `Wrong order, swap them` before 66.
- From `tools/snex_compiler`, `python3 -B -m unittest test_mir_forwarding
  test_cli_additions.CliAdditions.test_instance_echo_deployment`: both passed. `echo-verified/` retains
  the 1351-byte v10 InstanceEcho, JS automation and external levels, input and four renders. Source-free
  64-frame WAV SHA-256 `8661599de01387179ed6f8ed87a7100a453f6886b04a9cefcc2c76b81b91f7e2`.
  The independent recurrence checks the wet channels, not just JIT/SNOB agreement. This public fixture
  replaces private StretchPlayer. An exploratory 37/53 variant produced a 37-sample delay on both
  channels before any ABI changes. The accepted fixture uses 37/37 and distinct levels. Investigate
  specialization separately; do not treat the exploratory behavior as an expected result.

## MIR evidence

`mir/` contains scalar, nested, native and complex `.snex` sources and `compile --dump-mir --agent`
outputs at O0 and O3. Before M1, global counter access is labelled data, member prototypes start at
`_this_`, Math.sin has only its native argument, and `makePair` uses `rblk:8` before its source argument.
O0 retains generated calls in the dump but is not a MIR inliner switch: `snex_MirInstructions.cpp:1328`
emits `inline` and `snex_MirObject.cpp:559` selects level 3. `test_mir_forwarding.py` additionally
forces real calls without modifying bundled MIR: 224 dependent updates in each callee exceed
`snex_mir/src/mir.c`'s 200-instruction limit in `process_inlines` (4047-4055). `mir/Forward.mir`
shows Outer -> Inner with adjusted receiver, then Inner -> free compute with a return block and a
global read. Both JIT and source-free load checked against arithmetic, not each other.

## SNOB load boundary (paths relative to hi_snex/snex_snob)

1. `SnobExporter.cpp:40-107` describes the typed source, retains parameters, enums, callback
   requirements, settings and project dependencies, and obfuscates prepared code. No executable
   machine address belongs in the artifact. `SnobArtifact.h:52` requires v10; `SnobArtifact.cpp:428-435,
   474,529-615` validates project identifiers, header/version, encodes metadata and payload, and
   checks decompression on full read. Metadata inspection alone is not loading.
2. `SnobRuntime.cpp:54-103,154-218` reads into a candidate state, checks channel capacity, ABI 1 and
   exactly one void(double) setter per parameter, then specializes prepared source with runtime
   overrides restricted to declared IDs. Stripped debug callbacks still need parseable stubs. Active
   callbacks require one matching class/method, debug flag and signature; missing or ambiguous fails.
3. `SnobRuntime.cpp:219-242` installs optimizations, project provider and callables on the candidate
   scope. Resolve libraries and register objects (including provider registration in
   `../snex_library/snex_ExternalObjects.cpp:56-57`), restore parameter enums, then call
   `compilePreprocessedCode`. Project IDs in metadata do not substitute for local registration.
4. `SnobSourceInterface.cpp:43-82` describes typed global exports, checks realtime safety and derives
   public ABI and register signatures. `checkInterface` compares properties, slots and the set of
   public (id, ABI) pairs with cardinality. `SnobRuntime.cpp:238-248` binds local functions and only
   then publishes the candidate. A future hit must retain validation; local labels and hidden
   physical arguments are not public identity.
