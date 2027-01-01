# M0 - Independent SNOB loads (Release, headless)

From the repository root, run serially:

```sh
python3 tools/snex_compiler/buildandtest.py --benchmark instances
```

This builds the existing Release target without regeneration or deployment. The
[driver](../../../tools/snex_compiler/benchmark_instances.py) copies the public
[InstanceEcho](../../../tools/snex_compiler/graph_tests/handwritten/InstanceEcho.snex)
into a temporary directory, runs `compile --input:InstanceEcho.snex --wrap-node --optimizations:O3`
once and starts five fresh `--benchmark-instances <absolute-snob-path>` processes.
The report goes to stdout; the temporary files are removed. No XML export timing.

## Run configuration

- Base `3d1cdc7e57e8a4fe4b9ef9462d3c7806f86953da` plus local M0 fixture and benchmark;
  JUCE checkout `2959db90aa16ae6bc42567b3de42a6a5513b5cc0`. No hi_snex edits.
- Apple M2 Pro, arm64, macOS 15.4 (24E248), Xcode 16.3 (16E140), Apple clang 17.0.0
  (clang-1700.0.13.3). Existing Release target: -O3, LTO, -ffp-contract=off,
  NDEBUG=1, HI_RUN_UNIT_TESTS=0. Existing deployment target 10.11 produced an Xcode warning.
- Stereo wrapped v10 SNOB, ABI 1, inlining on, no project dependencies or runtime callbacks.
  Source SHA-256 `1a4212aa13e017f36e928420cac2bc2cbd4e8ccaa84f022ac76b03b429b3de2c`.
  File sizes: **1,351 bytes SNOB**, **18,266,704 bytes Release CLI** including the harness.
  Neither size measures native JIT code pages.

## Results

Two complete invocations passed; below is the second, not pooled. Each row is a new process.
Times are wall clock. Repeated is the median of loads 2-16 within that process. The final
row is the column median. DSP is ns per stereo frame, including input writes.

| Trial | Cold ms | Repeated ms | Destroy 15 ms | Destroy last ms | Block 64 ns | Frame ns |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| 1 | 15.5762 | 13.2847 | 2.47775 | 0.163833 | 4.30016 | 2.78419 |
| 2 | 15.4811 | 13.3296 | 2.36258 | 0.158666 | 4.31174 | 2.78336 |
| 3 | 15.5497 | 13.3514 | 2.38879 | 0.159833 | 4.29978 | 2.78447 |
| 4 | 15.6055 | 13.3545 | 2.40992 | 0.16225 | 4.30594 | 2.78721 |
| 5 | 15.5495 | 13.3495 | 2.37642 | 0.163334 | 4.30975 | 2.78119 |
| Median | 15.5497 | 13.3495 | 2.38879 | 0.16225 | 4.30594 | 2.78419 |

Memory readings were identical across all five processes (bytes):

| Checkpoint | Live runtimes | Resident | Process high-water mark |
| --- | ---: | ---: | ---: |
| Artifact already read | 0 | 4,243,456 | - |
| First load returned | 1 | 12,615,680 | - |
| Last load returned | 16 | 32,964,608 | 32,964,608 |
| Reverse destruction, before DSP | 1 | 30,670,848 | - |
| After DSP and final destruction | 0 | 30,670,848 | 32,980,992 |

The observed slope from 1 to 16 live was **1.294 MiB per additional runtime**.
This is not a heap allocation size. RSS includes allocator retention, shared mappings,
compiler infrastructure and touched pages. High-water marks include process startup.
The final RSS is not evidence that 16 programs stayed alive or a measure of leaks.
macOS uses Mach task resident size and getrusage; Windows working set and peak working
set are supported by the harness but not measured here.

## Boundaries and checks

- [Harness](../../../tools/snex_compiler/Source/InstanceBenchmark.cpp): the clock surrounds
  `Runtime::load(bytes, 2)` only, excluding file I/O and empty runtime allocation. Cold means
  first local compile in a fresh process, not cold filesystem caches. All 16 loads compile
  the same bytes independently, retaining earlier runtimes. No shared program or explicit
  instantiation API exists in M0. Repeated loads are not an estimate of that future cost.
- [Runtime::load](../../../hi_snex/snex_snob/SnobRuntime.cpp) verifies the interface and
  destroys its stack `jit::Compiler` before each successful return. Thus all post-load
  samples have zero live load-local compilers; compiler teardown is included in load time,
  not individually instrumented. Each runtime retains its own scope and JIT object.
  Destruction columns time runtime release separately, not compiler destruction.
- The first runtime alone runs after the other 15 are destroyed. Direct signature-checked
  block and frame callbacks reached **232.2 and 359.2 million stereo frames/s** respectively.
  Each mode resets, warms up 8,192 frames and times 2,097,152 frames at nominal 48 kHz.
  Constant input (0.5, -0.5), default feedback 0.5, SliderPack (0.25, 0.125). Both modes
  checked the final steady-state sample (0.5, -0.375). Input layout and fill differ by mode.
  No automation, host scheduling, concurrent execution or WAV parity is tested by this microbenchmark.
  These figures describe this one fixture and machine, not a general speedup or a CI threshold.
