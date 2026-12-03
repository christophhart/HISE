# SNEX Playground Build and Test Workflow

This directory contains the focused build-and-test loop for SNEX interpreter work.

## Instruction for AI sessions

For work on the SNEX interpreter and this playground test suite, this workflow explicitly overrides the global repository rule that says not to compile or run tests. Agents working on these tests should use `buildandtest.py` to compile the SNEX playground and run its unit tests. This exception is limited to the SNEX playground workflow; it does not authorize building or testing other HISE targets.

## Minimal runner (M0 and M1)

The scoped build exception also permits the separate `tools/snex_minimal_runner`
CLI, built only through this workflow. It does not permit other HISE targets.
The current checkout is the isolated workspace for this milestone. Do not commit
or modify the existing playground project configuration.

```text
python3 tools/snex_playground/buildandtest.py --build-minimal-runner
python3 tools/snex_playground/buildandtest.py --test-minimal-runner
python3 tools/snex_playground/buildandtest.py --lowering-parity
python3 tools/snex_playground/buildandtest.py --portable-verify --exe:tools/snex_minimal_runner/Builds/MacOSX/build/Debug/snex_minimal_runner
```

The build command resaves the runner's own `.jucer` with the bundled Projucer,
then builds its Debug console target. Generated files and the complete
`tools/snex_minimal_runner/build.log` stay inside the checkout. Project-level
`HISE_INCLUDE_SNEX=0` and `HISE_MINIMAL_SNEX_RUNTIME=1` apply to C and C++ units.
The runner accepts `--run --file:path.snob --entry:main --args:4`, plus optional
`--channels:` and `--source:` checks. Exit status is 0 for success, 1 for an
artifact/load/signature failure, and 2 for invalid CLI arguments or unreadable
input. Relative paths resolve from the working directory. This is v1 trusted
binary MIR replay, not the later portable AST validation policy.

On Windows, use the same build command and pass the generated console executable
under `Builds/VisualStudio2026/x64/Debug/ConsoleApp/` to `--portable-verify --exe:`.
M0 passed on macOS and Windows. M1 Windows verification remains pending.
`--lowering-parity` compiles the supported scalar fixtures in the full playground,
exports unchanged v1 artifacts plus trusted `.m1` descriptor sidecars, and checks
binary replay in both executables plus exact MIR text and results from the
shared lowerer in the minimal target. It requires both executables to be rebuilt.
Generated sidecars stay under `tools/snex_minimal_runner/m1_parity/`.
The sidecars and the runner's `--lowering-input:` option are test-only, enabled
by `SNEX_MIR_LOWERING_TESTS`; they are not validated portable artifacts or a v2
format. Existing v1 verification is unchanged. See
`tools/snex_minimal_runner/M1_REVIEW.md` for the dependency inventory, observed
counts, trust boundary, and complete Windows review recipe.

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

To run the tests without CDB so debug assertions can be reported by the test runner instead of breaking in the debugger, use:

```text
python tools/snex_playground/buildandtest.py --no-cdb
```

Select a smaller SNEX test group without running the entire suite:

```text
python tools/snex_playground/buildandtest.py --test:test_files
python tools/snex_playground/buildandtest.py --test:parser
python tools/snex_playground/buildandtest.py --test:integration
python tools/snex_playground/buildandtest.py --test:language
```

Pass `--no-cdb` alongside a group if desired. Use `--backend:JIT` or
`--backend:interpreter` to override the default backend for newly created
compilers, for example `python tools/snex_playground/buildandtest.py
--no-cdb --test:integration --backend:JIT`. Tests that explicitly select a
backend or compare both backends retain that behavior; this is not an
exclusive-backend filter.

The playground executable also accepts
`--unittest --test:test_files`, `--unittest --test:parser` (or `--unittest --parser`),
`--unittest --test:integration`, and `--unittest --test:language`. Without a selector,
`--unittest` runs every SNEX test. The parser group includes the diagnostic parser tests;
`--test:parser_core` and `--test:diagnostics` select those two tests separately.
`test_files` includes the file-based and interpreter safety tests.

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

## Portable MIR artifacts (.snob)

The playground can export one callback-free SNEX source file as a versioned,
zstd-compressed MIR binary, then load it in a separate process without
recompiling the source. These commands also allow a binary written on x64 to
be copied to an Apple Silicon machine for a direct compatibility check:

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

For debug calls, request `--O:NoDebugCalls`. The pass preserves argument side
effects; exporting a program with remaining Console calls is rejected. This
initial implementation conservatively rejects `data`, `container`, and `wrap`
libraries, runtime callables, and detectable unrelocated pointer literals. A successful
x64 run alone does not establish cross-platform compatibility.

### Batch portability check

Use the existing playground executable to generate sibling `.snob` files for
supported `.h` fixtures: `test.h` exports to `test_win.snob` on Windows or
`test_mac.snob` on macOS. Commit the artifacts separately. On Windows,
`--portable-export` first builds the Debug/x64 playground using MSBuild:

```text
python tools/snex_playground/buildandtest.py --portable-export
python tools/snex_playground/buildandtest.py --portable-verify
```

On macOS, build the playground with Xcode first and run:

```text
python3 tools/snex_playground/buildandtest.py --portable-export
python3 tools/snex_playground/buildandtest.py --portable-verify
```

The script finds a playground executable in `Builds/MacOSX` or accepts
`--exe:/absolute/path/to/snex_playground` if Xcode uses a custom build
location. Both modes also accept `--portable-file:regression/for_loop.h` for a
single fixture, relative to `test_files/`. With `--exe:`, the script uses the
specified already-built executable and does not invoke MSBuild. Neither mode
runs the JUCE unit-test suite.

The script reads each fixture's `BEGIN_TEST_DATA` metadata. It accepts scalar
`int`, `float`, and `double` input and output with a `main` or `test` entry,
using `--entry` to call the metadata's named function. It skips expected
compile failures, extra metadata such as `loop_count` or `compile_flags`,
non-scalar inputs and outputs, missing artifacts during verification, and
sources the current exporter rejects. Verification checks both `_win.snob` and
`_mac.snob` when present, reports results by producing platform, and skips
missing suffixes. Each skip and failure is counted; verification exits nonzero
for mismatched results or if no artifacts were checked. Float and double
results use small numeric tolerances. Export writes artifacts only after
successful compilation and leaves existing artifacts untouched when
compilation is rejected. Export and verify on Windows, then export and verify
on macOS after pulling the Windows artifacts. Verify on Windows again after
pulling the Mac artifacts to test both directions. A successful scalar subset
is not evidence that unsupported pointer literals or native imports are portable.

Portable CLI regression tests (using the already-built playground) can be run with:

```text
python3 tools/snex_playground/test_portable_cli.py
```

These cover paths with spaces and hyphens, temporary output names, negative
arguments, zero arguments, and explicit entry-point selection.

Portable export audits pointer provenance during SNEX-to-MIR lowering rather
than guessing from the size of integer literals or packed initialization words.
Non-null pointer immediates, non-null initializer pointer fields, unknown nonzero
initializer storage, and unaudited raw MIR produce `Portable MIR violation`
errors. Numeric storage chunks are allowed regardless of their bit patterns.
See [portable-data-analysis.md](portable-data-analysis.md) for the audited emission
paths, regression coverage, and trust boundary. Before module loading or JIT
compilation, both export and replay apply a DSP policy that rejects calls through
function pointers and computed jumps. Direct calls still require a declared
function or import; the existing native import checks apply. This is defense
in depth, not a memory sandbox: MIR can still address arbitrary memory, and
binary parsing happens before the policy check. Only load binaries from trusted
producers.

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
4. Runs the executable with `--unittest`, under CDB by default on Windows or directly on macOS (and on Windows with `--no-cdb`), with the working directory set to the executable directory.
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
