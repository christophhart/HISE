# SNEX Playground Build and Test Workflow

This directory contains the focused build-and-test loop for SNEX interpreter work.

## Instruction for AI sessions

For work on the SNEX interpreter and this playground test suite, this workflow explicitly overrides the global repository rule that says not to compile or run tests. Agents working on these tests should use `buildandtest.py` to compile the SNEX playground and run its unit tests. This exception is limited to the SNEX playground workflow; it does not authorize building or testing other HISE targets.

## C++ style and documentation guidelines

These conventions apply to SNEX work performed through this workflow, including
shared MIR code and the minimal runtime. AI sessions must follow them alongside
the repository-wide instructions.

### Code structure and naming

- Use `get` prefixes for getters and `is` prefixes for predicates.
- Add `using namespace juce;` and `using namespace hise;` inside the owning namespace
  and omit redundant `juce::` / `hise::` qualifiers. Do not add global namespace imports
  to feature headers.
- Name APIs after their current purpose, not abandoned implementation stages. Do not
  add version suffixes such as `writeV2` when there is only one supported public API;
  actual file-format versions still belong in format checks and encoding code.
- Add the HISE GPL/commercial licence header to new C++ source and header files, using
  the current year and corrected licence wording. Generators must emit it too.
- Use explicit nested namespace blocks, not `namespace snex::mir_runtime`.
- Put methods before data members in classes and structs.
- Use named `XXXHelpers` structs with static methods instead of anonymous
  namespaces. For class-specific implementation helpers, forward-declare a private
  inner helper struct in the header and define it in the implementation file.
- New feature headers and unity-included implementation `.cpp` files must contain
  no `#include` statements. Module headers and unity aggregation files own the entire
  include hierarchy and its ordering, including generated catalog data. Do not make
  individual headers self-contained by adding dependency includes.
- Put standard-library dependencies such as `<memory>`, `<map>` and `<vector>` in
  the owning module header, not individual implementation files. Standalone executable
  entry points are translation-unit roots and own their required includes.
- Prefer JUCE `ThreadLocalValue` over C++ `thread_local`. Document allocation and
  lifetime constraints where relevant, and keep allocation off the audio thread.
- Add `JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR` to heap-owned classes.

### Formatting

- Use tabs, Allman braces and a maximum line length of 120 characters.
- Separate bracketed control-flow scopes from surrounding statements with empty
  lines, and separate local declarations from subsequent method calls.
- Put unbraced statements on their own indented lines, never after `if`, `else`
  or a loop header on the same line.
- Keep all added text ASCII-only, including comments and documentation. Use straight
  quotes and ordinary hyphens, not smart quotes or em-dashes.

### Header documentation

- Document every explicitly declared method in new headers, including constructors,
  destructors, operators and private methods. Use JUCE-style `/** ... */` comments.
- Start with a direct sentence describing what the method does for its caller.
  Add practical details only where useful: inputs and outputs, ownership, pointer
  lifetime, side effects, failure behavior and threading requirements.
- Make it clear whether outputs change on failure and when returned pointers become
  invalid. Distinguish checking a saved program from loading or executing it.
- Explain unfamiliar concepts before using their names. Avoid unexplained feature
  jargon, implementation-pipeline summaries and comments that merely repeat a name.
- Describe an export API in terms of what it saves, what can be recreated elsewhere
  and what cannot be exported. Do not list its internal conversion stages as a
  substitute for explaining its purpose and limitations.
- Use existing JUCE documentation as a reference for language and depth, for example
  `AudioBuffer` pointer accessors and `MemoryBlock` methods. Small getters need only
  a short description; complex lifetime or failure contracts deserve more detail.

### Durable implementation rationale

- Put durable API concepts in the relevant header comments rather than relying on
  temporary migration plans, audit reports or conversation history.
- Put important implementation rationale beside the relevant `.cpp` code. Explain
  why a non-obvious choice or restriction exists, not what an obvious loop or
  assignment does. For implementation in other languages, keep that rationale
  beside the actual implementation.
- Document the real limits of checks. Do not describe format validation or limited
  address checks as a complete memory-safety guarantee or sandbox.
- Keep source comments useful after temporary reports are deleted. Avoid milestone
  narratives, historical test counts and other transient progress details there.

## Minimal runner and portable AST v2

The scoped build exception also permits `tools/snex_minimal_runner`, built only
through this workflow. It does not permit other HISE targets. This checkout is
the agreed isolated workspace. Do not commit or change the playground project.

```text
python3 tools/snex_playground/buildandtest.py --build-minimal-runner
python3 tools/snex_playground/buildandtest.py --test-minimal-runner
python3 tools/snex_playground/buildandtest.py --test-portable-v2
python3 tools/snex_playground/buildandtest.py --portable-v2-coverage
```

Build the full playground first (`--build-only`). The minimal build command
resaves only its own project with the bundled Projucer, then builds Debug.
Generated output and `tools/snex_minimal_runner/build.log` stay in this checkout.
Project-level `HISE_INCLUDE_SNEX=0` and `HISE_MINIMAL_SNEX_RUNTIME=1` apply to C
and C++ units. The minimal target contains the shared lowerer and MIR scanner,
not the full compiler or interpreter.

Both executables load `.snob` v2 by default. The minimal CLI also accepts
`--validate --file:program.snob`, which decodes, lowers and scans without loading
modules, linking, generating machine code or executing payload code. Malformed
code/receiver tests use that route; CLI framing errors also test early --run failure. All artifacts stay under `tools/snex_minimal_runner/`.

Production export/load now use shared LoweringInput (LINP schema 6) and ordinary
MIR lowering. The restricted converter, binary-MIR artifact APIs/flags and staging
transports have been removed. Scope is functional parity with existing guards,
not a malicious-artifact sandbox or new full memory/lifetime proofs.

M2 is complete: macOS and Windows native verification and both cross-OS consumption
directions pass. The macOS scoped suite, minimal build, 8 smoke tests and 20
production portable tests pass; the maintainer confirmed the Windows suite.
Each native and cross-OS corpus run passes 307 positives in both consumers.
Four unsafe-policy fixtures explicitly reject at the fail-closed opaque index
boundary. Frame interpolation is supported. Of the original 307 sources, 303
execute and four reject; unsupported policies are not admitted for parity. Other fixtures
have individually reported negative-test/scalar metadata dispositions. Unexpected
export/load failures are never skips.
Both cross-OS directions report 307 positives, four expected rejections and zero
failures. Exact repeat-verification commands and report paths are in
`tools/snex_minimal_runner/README.md`. M3's Runtime Callable scope and later
integrations still need a separate architectural roadmap review.
The minimal Windows executable is under
`Builds/VisualStudio2026/x64/Debug/ConsoleApp/snex_minimal_runner.exe`.

## Index MIR sampling experiment

The full playground can dump its ordinary shared-lowerer MIR without going
through portable artifact export:

```text
snex_playground --dump-mir --input:source.snex --output:sample.mir
python3 tools/snex_playground/sample_index_mir.py
```

The generator samples 126 wrapped/clamped configurations with check-on-assignment
false: the original 78 plus 48 generic frame interpolators across span/static,
span/dynamic and dyn/dynamic. Frame helpers share coordinate calculations across
lanes and call the existing scalar interpolation method. It retains ordinary
getFrom reference outputs and produces verified numeric templates plus a catalog. Numeric
markers are checked against independent and combined compilation probes, not
blindly replaced. See `index_samples/README.md` for commands and limitations.
The generated trusted catalog is integrated into production portable lowering.

## Running the workflow

From the repository root, run:

```text
python tools/snex_playground/buildandtest.py
```

On macOS, use `python3` if `python` is not available. The script locates the
checkout from its own path, so it also works when launched from another directory.
It supports Windows and macOS; the corresponding Projucer-generated build project
must already exist. A prebuilt executable is not required.

On macOS, it builds `Builds/MacOSX/snex_playground.xcodeproj` with `xcodebuild`
using the `snex_playground - App` target and Debug configuration. Xcode must be
installed and selected with `xcode-select`. Tests run directly from the executable
inside `Builds/MacOSX/build/Debug/snex_playground.app`. CDB is Windows-only;
`--no-cdb` is accepted on macOS but has no additional effect. Direct runs report
process failures and captured output, not debugger stack traces.

To compile without running the unit tests (for example, before running a focused snippet), use:

```text
python tools/snex_playground/buildandtest.py --build-only
```

Index MIR samples are reused by default. To regenerate the ignored baselines and
verified templates before running tests, use `--regenerate-index-samples` (also
accepted with `--no-cdb` or a test-group selector):

```text
python tools/snex_playground/buildandtest.py --regenerate-index-samples
```

Run this once in a clean checkout before catalog-dependent tests, or when the
index emitter or sample generator changes. It cannot be combined with `--build-only`.
Without this flag, missing or stale local samples are not refreshed automatically.

To run the tests without CDB so debug assertions can be reported by the test runner instead of breaking in the debugger, use:

```text
python tools/snex_playground/buildandtest.py --no-cdb
```

On Windows or macOS, use `--test-release` to run a maintainer-built Release
executable without rebuilding it. The script expects `Builds/VisualStudio2026/x64/Release/App/snex_playground.exe`
or `Builds/MacOSX/build/Release/snex_playground.app`. Rebuild Release separately
after C++ changes; this flag does not compile it.

For example, verify FFT conversion parity before profiling the available native
backends. The profile runs only when explicitly selected. Its CSV output reports
median nanoseconds per bin, separately for each conversion direction. Use
`python3` on macOS and `--no-cdb` on Windows for measurements.

```text
python tools/snex_playground/buildandtest.py --test-release --no-cdb --test:snex_fft_tests --solo:conversion-parity
python tools/snex_playground/buildandtest.py --test-release --no-cdb --test:snex_fft_tests --solo:vector-profile
```

The script passes test options directly to the playground executable. Select a
registered test class, category, or matching subtest:

```text
python tools/snex_playground/buildandtest.py --test:cpp_exporter
python tools/snex_playground/buildandtest.py --test:snex_diagnostics
python tools/snex_playground/buildandtest.py --test:snex_complex_tests --solo:callable-wrapper-usage-count
python tools/snex_playground/buildandtest.py --category:snex_portable
python tools/snex_playground/buildandtest.py --test:index_catalog_parity --solo:wrapped-integer-span-static-false
```

Pass `--no-cdb` alongside these options if desired. `--backend:JIT` and
`--backend:interpreter` override the default backend for newly created compilers;
tests that explicitly compare backends retain their own selection. The new
runner registers the migrated SNEX tests, including the file-based, complex,
and portable-runtime classes. A filtered complex-test run can isolate individual
cases without running the other complex tests.

On Windows, use the default CDB mode when investigating hard crashes; without a debugger, a crash will not include a stack trace. On macOS, use Xcode or LLDB separately if a stack trace is needed. An assertion followed by invalid execution can still crash without a debugger.

Alternatively, on Windows, run:

```text
tools\snex_playground\buildandtest.bat
```

The batch file is a thin launcher for the Python script.

## Standalone editor worker prototype

The standalone editor snapshots the source on the message thread and submits compilation to a dedicated worker. Compilation replaces queued tests and wakes a worker paused before test execution. The selected JIT or interpreter object is tested on the same worker. Use "Pause next test" to park that worker before the next test, and "Resume" to continue; submitting another compile also wakes it. In interpreter mode, click the gutter to attach a breakpoint; a hit pauses the worker before the statement. Hover over a simple variable to inspect its value, or press "Resume" to continue. Conditional and blink-only breakpoints, stepping, and instruction-pointer moves are not implemented yet. Executing native calls cannot be interrupted until the next interpreter statement checkpoint. These controls do not affect the command-line test runner or HISE callbacks.

## Focused SNEX regression snippets

Store small standalone SNEX snippets in `tools/snex_playground/test_files/regression/`. These files provide focused cases for SNEX behavior and can be run directly with the playground executable. The `--file:` path is resolved relative to that regression directory, so use the snippet's filename rather than an absolute path.

For example, to run `nested_inline.h` with one integer argument and function inlining enabled:

```text
tools\snex_playground\Builds\VisualStudio2026\x64\Debug\App\snex_playground.exe --run --file:nested_inline.h --args:4 --O:Inlining --verbose
```

The playground clears the default optimizations for `--run`, so specify the optimizations needed by the case with `--O:`. `--verbose` prints the syntax tree and namespace tree before execution. This is especially useful with `--O:Inlining`: small snippets can isolate inlining behavior, and the syntax tree shows whether calls became `InlinedFunction` nodes. Keep the snippet simple enough that a failure points to one behavior, and include arguments and expected results in its file comments or documentation as appropriate.

Select the compiler backend with `--backend:interpreter` or `--backend:JIT`. The interpreter is the default. Running the same snippet on both backends helps distinguish interpreter issues from problems shared with the JIT. For example, `nested_inline.h` with `--O:Inlining` fails on the interpreter with a null access to the nested `this` argument, but succeeds on the JIT with result `4`:

```text
tools\snex_playground\Builds\VisualStudio2026\x64\Debug\App\snex_playground.exe --run --file:nested_inline.h --args:4 --O:Inlining --backend:JIT --verbose
```

Use the normal `buildandtest.py` workflow to build the playground and run the SNEX unit tests. Focused snippets can also be run individually with `--run` to inspect a specific regression without waiting for the full suite.

## Portable AST artifacts (.snob v2)

The opt-in playground exporter writes a bounded, zstd-compressed canonical AST
and execution metadata. The loader independently validates it before invoking
the shared AST-to-MIR lowerer. Ordinary SNEX/C++ output is unchanged. For example:

```text
snex_playground --compile --input:for_loop.h --output:for_loop.snob
snex_playground --run --file:for_loop.snob --args:4
```

Paths are relative to the working directory. Inputs not found there are also
searched in `test_files/regression/`. `--compile` uses the MIR backend even
though ordinary `--run` defaults to the interpreter. It accepts `--O:Pass,Pass`
and `--channels:2`. `.snob` `--run` does not invoke the SNEX compiler; it uses
the stored channel capacity unless overridden with `--channels:`, and accepts
`--source:file.snex` to reject a stale artifact by its source hash. The
`--args:` values must have the argument types expected by `test()` or `main()`.
Use `--entry:main` or `--entry:test` to select an exported function explicitly.
Errors return a nonzero process status.

For registered debug runtime callables, request `--O:NoDebugCalls` to remove
both calls and their argument evaluation before export. The portable loader can
also disable these calls when loading with the matching callable list. See
`hi_snex/snex_mir_runtime/PORTABLE_AST_V2.md` for format and guard limitations.

### Production corpus and cross-OS verification

```text
python3 tools/snex_playground/buildandtest.py --portable-v2-coverage
python3 tools/snex_playground/buildandtest.py --portable-verify-origin:mac
python3 tools/snex_playground/buildandtest.py --portable-verify-origin:win
```

The first command exports all scalar-metadata fixtures to
`tools/snex_minimal_runner/v2_artifacts/<producer>/` and validates/executes each
in both full and minimal consumers. The other commands consume copied producer
directories without re-exporting. Four expected index rejections are listed with
exact reasons in portable_corpus.json and checked against producer reports. Missing
positive artifacts and unexpected compiler/export/load/result failures are errors,
never policy skips. Every metadata/negative-test exclusion
is listed by pathname in the report. On Windows use `python` instead of `python3`.
See the minimal runner README for the complete Windows checklist.

Portable CLI regression tests (using the already-built playground) can be run with:

```text
python3 tools/snex_playground/test_portable_cli.py
```

These cover paths with spaces and hyphens, temporary output names, negative
arguments, zero arguments, and explicit entry-point selection.

Existing typed pointer emission audits, registered imports and the MIR transfer
policy remain live. Explicit known-allocation starting offsets are checked, not
complete access width, dynamic-index range or lifetime. No per-access DSP checks
or duplicate host signature layer were added. Only use trusted artifacts.

## Interpreter code map

Interpreter implementation lives in `hi_snex/snex_interpreter/`:

- `snex_ExpressionTreeBuilder.cpp` creates interpreter nodes from the compiler syntax tree.
- `snex_InterpreterStatement.cpp` provides statement execution, scope creation/allocation, and recursive data-pointer resolution.
- `snex_InterpreterScope.h` and `snex_InterpreterScope.cpp` define scopes, storage, and `Scope::ResolvedReference` address resolution.
- `snex_InterpreterInlineStatements.cpp` implements `InlinedFunction`, its argument setup, and `InlinedParameter` lookup. Start here for inline-scope and parameter mapping issues.
- `snex_InterpreterDataExpressions.cpp` implements variable/member references, `ThisPointer`, pointer access, and data-address resolution. Start here when a receiver or lvalue address is incorrect.
- `snex_InterpreterExpressions.cpp` handles expression evaluation and function calls.
- `snex_InterpreterControlStatements.cpp` implements function execution and control flow.
- `snex_InterpreterOperators.cpp` implements operator execution.
- `snex_Engine.cpp` and `snex_Engine.h` provide the interpreter engine and top-level compilation/execution integration.

For nested inlining failures, inspect the syntax tree with `--verbose`, then trace the inline argument's scope allocation and reference resolution across `snex_InterpreterInlineStatements.cpp`, `snex_InterpreterDataExpressions.cpp`, and `snex_InterpreterScope.cpp`.

## What the script does

1. Checks that the platform's build project exists.
2. On Windows, locates `cdb.exe` on `PATH` unless `--no-cdb` or `--build-only` is selected, and locates MSBuild using Visual Studio's `vswhere.exe`. On macOS, locates `xcodebuild` on `PATH`.
3. Builds `tools/snex_playground/Builds/VisualStudio2026/snex_playground.sln` in `Debug|x64` mode on Windows, or the macOS Xcode project in Debug mode. Checks that the executable exists after building.
4. Regenerates the ignored index MIR baselines and templates only with `--regenerate-index-samples`, then runs `--unittest` under CDB by default on Windows or directly on macOS (and on Windows with `--no-cdb`), with the working directory set to the executable directory.
5. Captures build and debugger output so successful compiler output and successful test details do not flood the agent session.
6. Prints concise progress states: `Compiling Debug/x64...`, `Compiled OK`, and `Running test suite...`.
7. On build failure, prints compiler error diagnostics. On a test assertion or failure, prints the nearby test report. On an access violation, prints the most recently started test, exception details, and stack frames.
8. Stops the test run after 15 minutes and reports the captured output.

The CDB command breaks on access violations, prints the exception record and a 40-frame stack, then exits. JUCE test failures can also stop the test process before the full suite completes. A nonzero CDB process exit code should be interpreted together with the printed JUCE failure or crash details.

## Working on interpreter tests

### Mandatory hot-path review gate

Before considering any interpreter edit complete, inspect every changed execution-time method, including `perform()`, `getResult()`, `getLValue()`, and `assign()`. For each new calculation, lookup, type check, or function selection, determine whether its inputs are stable during construction or `resolveDataPointers()`. If they are, move the work there and cache the result. Leave only work that depends on runtime values in the execution path. Do this review even when the focused test already passes; a passing test does not waive the gate. In the final report, explicitly state what was moved out of the hot path and what must remain there, or state that no execution-time methods changed. Do not report an interpreter fix as complete without this review.

Keep changes focused on the interpreter and follow the conventions already established in the surrounding code:

- Resolve symbols, pointers, offsets, and other stable data during construction or `resolveDataPointers()`, not during execution.
- Reuse existing helpers and data structures, including `Scope::ResolvedReference`, rather than duplicating their lookup or storage logic.
- Keep runtime paths simple. Do not add a new abstraction or special case until the existing reference, lvalue, and scope mechanisms have been checked.
- Preserve the distinction between an object's storage address and a pointer value stored in a slot. A `ResolvedReference` locates storage; it does not necessarily dereference a pointer stored there.
- Keep behavior changes covered by nearby interpreter tests, especially nested inlined functions, reference parameters, member calls, and span indexing.
- Match the local C++ style: tabs for indentation, Allman braces, ASCII-only text, and targeted changes.

## Failure workflow

If a failure exposes an unimplemented interpreter statement type (for example, `No node for WhileLoop`), stop. Do not implement or register that statement type yourself. Report the missing type and a small reproducer to the maintainer, then wait for them to implement it. Review the maintainer's implementation, including control-flow behavior and the mandatory hot-path review gate, before resuming the test workflow. Do not treat a missing statement type as permission to skip the test or work around the node.

1. Run the script and note the test name shown in its output.
2. For an access violation, inspect the CDB stack from the first interpreter frame downward. The last `Starting test:` line identifies the active JUCE test.
3. For an `Expected`/`Actual` mismatch, use the test name and nearby expectation to locate the failing case. The script may report only the first failure because the runner can abort the current test.
4. Make a minimal change following the interpreter's existing patterns, then rerun the same workflow.
5. Do not treat a successful build as a passing test run. The script reports these independently.

## Machine-specific paths

The script locates the checkout from its own path. Windows uses the
VisualStudio2026 playground build and expects Visual Studio Locator at:

```text
C:\Program Files (x86)\Microsoft Visual Studio\Installer\vswhere.exe
```

On Windows, CDB must be available on `PATH` unless `--no-cdb` or `--build-only`
is selected. On macOS, `xcodebuild` must be available on `PATH`. Update the build
project or tool constants in `buildandtest.py` if those installation paths change.
