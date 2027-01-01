# snex_compiler build and benchmark workflow

From the repository root, build the existing Projucer project with:

```sh
python tools/snex_compiler/buildandtest.py --build-only
```

Use `python3` on macOS. With no arguments or `--build`, the script also builds only.
It performs an incremental Debug build, streams compiler diagnostics, and checks that
there is an executable at the expected location. It does not regenerate projects,
build HISE, or select Release unless `--benchmark` is supplied.

- Windows: Visual Studio 2026 with C++ tools. The script locates MSBuild with `vswhere.exe`
  or on PATH and builds `Builds/VisualStudio2026/snex_compiler.sln` for Debug/x64.
  Output: `Builds/VisualStudio2026/x64/Debug/ConsoleApp/snex_compiler.exe`.
- macOS: Xcode with `xcodebuild` available. The script builds the `snex_compiler - ConsoleApp`
  target in `Builds/MacOSX/snex_compiler.xcodeproj`. Output: `Builds/MacOSX/build/Debug/snex_compiler`.

On macOS, the script passes `-jobs N` to `xcodebuild` using `HISE_BUILD_JOBS` first, then the Xcode
preference `IDEBuildOperationMaxNumberOfConcurrentCompileTasks`. If neither is a positive integer,
Xcode schedules automatically. The limit applies per build, not across simultaneous builds.
For example: `HISE_BUILD_JOBS=4 python3 tools/snex_compiler/buildandtest.py --build-only`.

If the project is missing, resave `tools/snex_compiler/snex_compiler.jucer` in Projucer first.

When the SNEX dev extension is installed, successful Debug builds also refresh its private
`extensions/work/snex/bin/` copy under `%LOCALAPPDATA%/Zed` or `~/Library/Application Support/Zed`.
Restart the language server to use the update. Zed no longer needs the compiler on PATH.
CLI tests still use the original build output.

## Release compilation benchmarks

For SNEX performance work, agents may run the following from the repository root:

```sh
python3 tools/snex_compiler/buildandtest.py --benchmark networks
python3 tools/snex_compiler/buildandtest.py --benchmark depth
python3 tools/snex_compiler/buildandtest.py --benchmark baseline
python3 tools/snex_compiler/buildandtest.py --benchmark instances
```

Each invocation incrementally builds the existing Release compiler target and runs one suite
using the explicit executable path (`Release` instead of `Debug` in the paths above). Run suites
serially. The script skips Zed deployment. Compilation suites print a temporary report directory;
`instances` prints results to stdout and removes its temporary fixture. Add `--dry-run`
to inspect both commands without building or benchmarking. See [measurements](compile_baseline.md).
`--benchmark` cannot be combined with `--test` or `--build-only`. Debug remains the default.

`instances` exports InstanceEcho once, removes the source and checks two simultaneous runtimes against
independent delay histories in both destruction orders for explicit siblings and automatic hits.
It runs six fresh processes per mode in all six orderings of independent loads (reuse disabled), explicit
instantiation and automatic reuse. Each process holds 16 live objects and checks code and root identity.
The report includes load and destruction times (ms), RSS, peak and MIR code storage (bytes), block and
frame processing (ns per stereo frame) and parameter calls (ns). See the [M0 baseline](../../guidelines/projects/snex-mir-instance-pointers/M0-performance.md)
and [M5 Windows replay](../../guidelines/projects/snex-mir-instance-pointers/M5-verification.md).
The [M6 results](../../guidelines/projects/snex-mir-instance-pointers/M6-verification.md) distinguish
fully validated automatic hits from explicit construction without parsing an artifact.

## Optional HISE project context

Run from a directory containing `project_info.xml`, or select it with `--cwd`. No parent directories,
input paths or HISE settings are searched for a project. Without the marker, normal standalone defaults
apply and `{PROJECT_FOLDER}` is unavailable. Filesystem hosts can call `snex::cli::perform(args, directory)`
without changing the process working directory. Nested commands inherit the project.

```sh
snex_compiler create --output:'{PROJECT_FOLDER}Filter.snex' --js
snex_compiler process --input:'{PROJECT_FOLDER}Filter.snex' --output:default --export-metadata
snex_compiler compile --input:'{PROJECT_FOLDER}Filter.snex'
```

The token selects a resource folder, not the project root. Project defaults also apply to ordinary
relative and absolute inputs. Explicit paths still work. Current mappings:

| Resource | Location under the project |
|---|---|
| Network source, XML and compiled node wildcard | `DspNetworks/Networks` |
| `create --js`, JS wildcard and metadata fallback | `DspNetworks/Tests/Metadata` |
| JS audio input wildcard, e.g. `TestSignal.file = "{PROJECT_FOLDER}drums.wav"` | `AudioFiles` |
| `--output:default` renders and WAV output wildcard | `DspNetworks/Tests/renders` |
| `--export-metadata` JSON, named after the actual WAV | `DspNetworks/Tests/Replay` |
| Bare CSV filenames in `--trace` and `File.dumpCSV` | `DspNetworks/Tests/dumps` |
| `export` without `--output` | `DspNetworks/Tests/Binaries/<name>` |

Explicit `--js` wins, then sibling JS, then the matching filename in `Tests/Metadata`. Unprefixed JS
resources remain relative to the script. Use a directory component such as `./trace.csv` to override the
CSV default. Compiled and expanded files still default to siblings of the source.

`--agent` reports `project.name` (directory name) and `project.root`. For native export the generated
`.jucer` path is `projectFile` in project mode and `project` in standalone mode. `launch --list-configs`
still returns just the configurations. Run `python3 tools/snex_compiler/test_project_context.py` after a Debug build.

### Inspecting the project

`snex_compiler project` reports the project name, root, version and one entry per logical node.
It neither executes metadata scripts nor creates DSP or rebuilds files. Run it at the project root or
pass `--cwd:/path/to/project`. Outside the root it can suggest a parent directory but never activates it.
Combine the following flags, optionally with `--agent` for JSON (`project` and `nodes`).

| Flag | Details |
|---|---|
| `--public-interface` | Parameters, external data, callbacks, channel support, polyphony and modulation |
| `--dependencies` | Direct and reverse IDs, host requirements, missing dependencies and cycle diagnostics |
| `--compile-settings` | Stored and resolved settings, using published parents for inherited values |
| `--status` | Paths, compatibility, diagnostics, freshness, rebuild reasons and cache statistics |
| `--verbose` | All four categories |
| `--filter:<glob>` | Match an ID or DspNetworks-relative path case-insensitively, with optional `.snob` extension |
| `--outdated` | Only nodes needing a rebuild |
| `--errors` | Only nodes with diagnostics |

```sh
snex_compiler project --filter:'Networks/F*' --dependencies --status
snex_compiler project --filter:'ThirdParty/*' --public-interface --agent
```

`snex_compiler project --verbose --agent` also reports `project.sourceLibraries` (valid public IDs)
and `project.sourceLibraryIssues` (discovery errors) for the selected project's `DspNetworks/Libraries`.
This lists source files by library ID without parsing bodies, publishing nodes or checking imports.
Private siblings are not public IDs. Node filters do not restrict this project-wide summary.

Filters do not remove edges to unselected nodes. The only inspection write is the discovery cache,
`DspNetworks/Tests/.snex-cache.json`. Project commands refresh changed records on success. Use
`--clear-cache` to discard the cached metadata and discover again without forcing compilation.

### Publishing voice variants

In project mode, `create`, `compile` and `process` treat SNEX files directly inside `DspNetworks/Networks`
as voice-templated nodes (`template <int NV> struct Filter`). No `--wrap-node` is required there. Keep
standalone root-function experiments outside this directory. `compile --poly` implies wrapping even outside
project mode. It is not supported for network XML.

```sh
snex_compiler compile --input:'{PROJECT_FOLDER}Filter.snex' --poly
snex_compiler validate --input:'{PROJECT_FOLDER}Filter.snob'
snex_compiler validate --input:'{PROJECT_FOLDER}Filter_poly.snob'
```

`compile --poly` builds and checks both specializations before publishing either one. The normal destination
is mono; its `_poly.snob` sibling is polyphonic. An explicit `--output` sets the mono destination. The
`_poly` suffix is reserved. The compile report and optional dumps describe the requested polyphonic variant.
`validate` reads the exact file named. Publishing a wrapped node without `--poly` retires its previous
polyphonic sibling. Unrecognized `_poly` files are not silently overwritten or deleted. Both files are
staged before replacement, with a mono backup for rollback on failure. Two filesystem renames are not
crash-atomic; do not publish the same node concurrently.

### Build settings and dependency compilation

`create --js` generates a top-level literal. Keep the declaration independent of Javascript expressions:

```js
var BuildConfig = {
    NumChannels: 2,
    Optimizations: "O2",
    Preprocessors: {},
    Polyphonic: false
};
```

Explicit `--channels`, `--optimizations` and numeric `-D` values override the node's settings. Omitted
fields and individual definition keys inherit from the parent, then compiler defaults. Definitions are
available to normal metadata code as `Preprocessors.NAME`. `-M` remains metadata-only. `Polyphonic`
controls this node's publication, not that of its dependencies. Wrapping is not a BuildConfig option.

When a required project node is missing or stale, the compiler resolves its children first and builds
from project source. No initial manual publication is necessary. A failed rebuild stops the operation;
the previous artifact stays on disk but is not used as a fallback. Resolve conflicting inherited settings
on a shared dependency by declaring them in that dependency's BuildConfig. ThirdParty is read-only.

For SNEX dependencies with includes, both `project --status` and dependency builds compare the linked
source against the published SNOB hash. Changing a private implementation or selecting a different
release can invalidate a dependency without touching its consumer. Missing required includes must be
resolved before rebuilding. Published binaries with no project source remain usable without library files.

### Using a project node

With project context active, `project::Filter<NV>` selects the wrapped `Filter.snob` from the top level
of `DspNetworks/Networks` or `DspNetworks/ThirdParty`. No include or wildcard is required. A polyphonic
consumer prefers a compatible `Filter_poly.snob` and accepts a mono-only node. A broken or orphaned
polyphonic variant is an error, not a request for mono fallback. Rebuild older artifacts in format 10.

Declare owners as persistent node members. Each instance has its own DSP state. Forward references to
helpers rather than constructing a node inside a callback. For example, inside a voice-templated parent:

```cpp
project::Filter<NV> filter;
void prepare(PrepareSpecs ps) { filter.prepare(ps); }
void reset() { filter.reset(); }
void process(ProcessData<2>& data) { filter.process(data); }
```

The host supplies opaque instances. The standalone compiler does not load project DLLs. A parent SNOB
contains direct logical dependency IDs, not the child artifacts. Keep those artifacts available when loading it.

## Validate and test a standalone library

```sh
snex_compiler test-library --input:tools/snex_compiler/fixtures/LibraryTests.snexlib
```

The [example](fixtures/LibraryTests.snexlib) reports `Library tests passed: 3/3; assertions: 4/4`.
No consumer, audio export or JavaScript metadata is needed. With no runs, validation alone succeeds.
A compile error or failed assertion returns a nonzero exit code. Use `-DNAME=1` for conditional compilation.

Write `run name();` in `#lib` to invoke a root `void name()` function, including production functions.
`#test` / `#endtest` conditionally includes code without adding a scope. Calls share state and execute
in declaration order alongside cable runs. Imported tests are excluded. The old cable statement keyword
`test` has been replaced by `run` in both `#lib` and `#graph`. See
[standalone library tests](../../guidelines/snex/graph-dsl.md#standalone-library-tests).

## Test scalar cable chains

Run the [included example](fixtures/Cables.snex) from the repository root:

```sh
snex_compiler test-cables --input:tools/snex_compiler/fixtures/Cables.snex
```

You can also pass your own `.snexlib` file. No audio export or JavaScript metadata is needed:

```cpp
#graph <Cables>
const sweep normal {0.0, 0.5, 1.0};
using Inverter = { 1.0 - input };
/** Check both the linear and decibel values. */
run normal => Inverter => {1.0, 0.5, 0.0}? => { $gain -> $db } => {0.0, -6.02, -100.0} ~0.01?;
run normal => Inverter => ?;
#endgraph
```

The JIT compiles one network per active cable `run` statement. Bare `?` prints the observed sweep, without increasing the
assertion count. Failures report the measurement location and return a nonzero exit code, as does a file
with no active cable runs. This command ignores handwritten suites. Use `-DNAME=1` for conditional tests. See [cable tests](../../guidelines/snex/graph-dsl.md#cable-tests-and-observations).

## Convert between graph DSL and network XML

```text
snex_compiler convert --input:MyNetwork.xml
snex_compiler convert --input:MyNetwork.xml --output:Test.snex
snex_compiler convert --input:MyNetwork.xml --stdout
snex_compiler convert --input:MyNetwork.xml --output:Test.snex --force --agent
snex_compiler convert --input:Test.snex --output:Reconstructed.xml
snex_compiler convert --input:Test.snex --stdout
```

`convert` defaults to a sibling with the opposite extension. Explicit output must use that extension.
For `.snex`, exactly one `#graph` must be active after preprocessing (use `-DNAME=1` to select branches).
The network ID comes from the graph name or, for anonymous graphs, the input file stem, never the output path.
Existing files require `--force`. `--stdout` writes only the converted document, never a file; do not combine it
with `--output`. Diagnostics for `--stdout` go to stderr. `--agent` requests JSON diagnostics. Failures
return nonzero and leave existing output intact. This is a validated snapshot of supported XML, not a
source recovery tool. Use `compile` for network deployment, `--dump-source` for generated templates,
and `expand` for preprocessing existing source.

## Graph compiler handoff (development)

```sh
snex_compiler expand --input:tools/snex_compiler/graph_tests/GraphDemo.snex -DHI_QUALITY=1
```

`expand` is shorthand for `expand-graph`. Set a breakpoint in `scriptnode::dsl::Compiler::compile` in
`hi_dsp_library/dsl/dsl_Compiler.cpp`. Inspect `input.source` and `catalogue`. Switch the
flag to 0 to see the other branch. The preprocessor handles directives, numeric `-D` substitutions and
source offsets. Only active graph bodies reach this function, once per block in source order.

An anonymous `#graph` uses the source filename stem. Use `#graph <Effect>` to name it explicitly.
Each block has one `export`. Direct export promotes the existing interface (`export Voice;`,
`export @instance;` or `export core.oscillator -> core.gain;`). A structured export defines a new one:

```cpp
#graph <Effect>
import Trimmer;
export
{
    Graph:Trimmer[@level] -> math.tanh;
    Parameters:{ Volume <=> @level.Level; };
};
#endgraph
```

`import Trimmer;` requires a same-source `template <int NV> struct Trimmer` with `SNEX_NODE(Trimmer);`.
Declaration order relative to the graph does not matter. Imports are graph-local; unused ones warn.
The diagnostic parser discovers node declarations before graph resolution. No graph-to-graph imports
or execution of embedded SNOBs yet.

`using` (prototype or alias), `define @id` (one instance) and `template` (parameterized prototype)
accept `= expression;` or a body with `Graph:` and local properties. Place a defined instance exactly
once using `@id` (for example `define @level = core.gain; export @level -> math.clear;`). Bare names
invoke prototypes, not instances. Declare constants before use:

```cpp
const value N = 4;
using Count = N;
const range MIDI { 0 .. 127, Interval:1 };
const range Bipolar<X> = -X .. X;
const operator Multiply<G> { *= G };
const expr Sat<G> { Math.tanh(input * G) };
```

Only literal values are allowed in `const value`. Operators and formulas require braces. Use `Range:MIDI`
in a parameter record or `=> MIDI =>` for a normaliser. `Value` fields can be written directly on nodes
with that parameter. `Multiply<Count>` becomes a math node in audio and a PMA in a cable. Anonymous
`{ *= 4 }` and `{ Math.abs(input) }` work too. Formula checks are structural, not SNEX compilation.

`Parameters` and `Connections` belong to a network or container. Public `ExternalData` belongs to the network.
Substitute one of these files in `graph_tests/` in the command above to inspect the linker:

- `DirectExport.snex`: promote a template interface through an alias.
- `Imports.snex`: two instances of one embedded type, an external slot binding and matched controls.
- `Constants.snex`: aliases, property literals, parameterized ranges and interval overrides.
- `InlineExpressions.snex`: audio primitives, PMA scaling, normalisers and formulas.
- `Matching.snex`: inline and named `<=>` chains inherit range, default and display unit right to left.
  `=>` stops inheritance. `Value` is independent. A `Freq2Ms` converter exposes its Hz input, not its ms output.
- `WetDry.snex`: inline offline controls, ordered switch outputs and modulation fan-out.
- `Feedback.snex`: frame processing and a routing send connected to a receive.
- `ScopedFeedback.snex`: two delay lines, cross-instance feedback, matched gain and a numeric midpoint.
- `ExternalSlots.snex`: local control IDs, public table indices and shared filter data.
- `ParameterRecords.snex`: inherited target ranges, scalar overrides, matched fan-out and descending ranges.

- `TemplateComposition.snex`: nested `Twice<Twice<T>>`, scoped dry/wet instances and a caller-supplied cable.
- `Oversampling.snex`: fixed and dynamic wrappers, physical factors, filter selection and matched exponent labels.
- `EnvelopeEndpoints.snex`: Gate input and output on one envelope, with CV and Gate wired in reverse order.
- `ChoiceBindings.snex`: compact mode aliases, numeric choice labels and a disconnected switch slot.
- `ComponentEndpoints.snex`: `empty`, `?`, named Gate output, whitespace-free IDs and a cable-only template.
- `TemplateEndpoints.snex`: pass a node as `Ratio<@player>` to select `Target.FreqRatio` inside
  the template. Bare formals can still accept already selected endpoints. Expansion diagnostics carry
  declaration locations in the CLI callstack and LSP related information.
- `RawCables.snex`: `|=>` shares an unscaler per occupied output slot. `{ 0 .. 12 }` uses
  `control.minmax2norm`, not the legacy normalised pass-through.
- `Conversions.snex`: typed ranges, `{ $hz -> $ms }`, formula contracts and expression arguments.
  Known unit mismatches produce warnings, not implicit conversions. The CLI reports them before the
  generation placeholder. LSP syntax analysis skips generation. Neither applies suggested edits.
- `templates/`: one self-contained graph for each of the 15 builtin `TemplateNodeFactory` registrations.

With Debug `snex_compiler` on PATH, run:

```sh
python -B tools/snex_compiler/graph_tests/check_templates.py
```

This checks the XML against structural expectations from `StaticNodeWrappers.cpp`, then runs the emitted
DSL through `convert` again and compares parsed network trees, not source text or audio. Templates expand
away before serialization. `Imports.snex` is checked only in the forward direction because XML does not
carry embedded SNEX declarations. The clone draft is not yet a supported fixture.

Run `convert` in a HISE project to expand [DSL library imports](../../guidelines/snex/graph-dsl.md#source-libraries)
from `DspNetworks/Libraries/` into network XML. For example, `snex_compiler convert --input:Main.snex --stdout`
uses the project at the current working directory. A `--cwd` project also works. The XML contains fresh node
placements, not the import statements, reusable templates or implementation source for wrapped nodes.

For [wrapped library nodes](../../guidelines/snex/graph-dsl.md#wrapped-snex-nodes-in-source-libraries),
use `#include <nlib>` and `nlib::N1<NV>` in handwritten source. The project-aware CLI resolves the public
interface before compilation. Use a DSL compatibility entry for exact pins or renamed types, not a
versioned angle include. `expand` on handwritten source writes the linked implementation as well.
For example, an error in a private `Value.snex` included inside an exported namespace should point to
`Value.snex`, not the consumer line where the compiler inserted the namespace. Use the file and line;
columns can shift when linking rewrites type names.
See [library lookup tests](test_project_context.py) and [voice processing tests](test_project_nodes.py).

For [native namespace exports](../../guidelines/snex/graph-dsl.md#native-snex-namespace-exports),
run the raw example with `snex_compiler run --input:Test.snex --function:test --backend:jit`
from the project root (expected output: `3`). Add `--dump-cpp` to inspect the linked namespaces
before `struct RawProgram`. The include by itself does not require `#pragma snexclusive`.
The [native parity fixture](fixtures/native_parity/README.md) compares included types to builtins.

Use `convert` to inspect the network XML or explicitly convert XML back to structural DSL. Normal graph
compilation returns a network tree and source mappings, not executable SNEX. For active graphs, `expand`
reports `sn_graph error: SNEX generation not implemented` without writing a file. For ordinary SNEX or inactive
blocks, expansion writes a sibling `.snexpanded` file
(or `--output:path`) without compiling or wrapping. Keep the input stem when using `--wrap-node` later.
The focused playground suite is `python tools/snex_playground/buildandtest.py --test:graph_foundation`.

## Compiler timing

Use `--time-report` with `compile`, `run` or `process` to time the command on its calling thread.
This is independent of `--profile`, which measures runtime callbacks.

```sh
snex_compiler process --input:Player.snex --time-report
snex_compiler compile --input:Player.snex --time-report --agent
```

Repeated scopes under the same parent are grouped. In `--agent` output, each `profiles` entry has a
phase name (`errorMessage`), ancestor names (`callstack`, outermost first), `calls`, inclusive `duration`
and exclusive `selfTime` in milliseconds, and `percentage` of total command time. Self time includes
uninstrumented work. Do not sum inclusive times across levels. Argument parsing and report formatting
are outside the timed command. Debug timings are for checking coverage, not performance comparisons.

Optional `counters` in each `--agent` profile row accumulate work directly on that path (absent means
zero). `instantiate template class` calls count requests, not unique types. `aliasRequests` and
`dependentTypes` distinguish aliases and deferred types from concrete `template class factory` calls.
`templateClassChecks` and `factoryLookupChecks` count definitions visited during the two searches.
Registration records `newType`, `samePointer`, `equivalentType` (different object, equal type) and
`distinctTypeChecks` (candidate comparisons excluding pointer identity). `replacedFactoryResults`
counts concrete results replaced by an equivalent type at the final registration. Factories may also
register types internally. `channelTypeReuse` counts early returns of finalized `ProcessData` and
`FrameProcessor` types. Filter by `callstack` to separate SNOB loading from export. For comparisons
with older reports, include the new factory self time alongside instantiation self time.

## Compare backends and batch inputs

```sh
snex_compiler compare --input:Calc.snex --function:test --args:3 --tolerance:0
snex_compiler compare "--input:fx/**/*.snex" --profile --no-output --agent
SnexRunner list --agent
SnexRunner compare --input:Node.snex --backends:jit,cpp,debug --output:default
SnexRunner launch "--input:fx/*.snex" --config:sweep --fail-fast
```

- `run`, `process`, `launch` and `compare` accept comma-separated inputs and quoted glob patterns.
  `*` matches within a path component, `**` recurses. The compiler searches disk, the runner only its registry.
  Each match uses its own sibling metadata unless overridden. Any failure makes the batch exit non-zero.
  `--agent` returns ordered `runs` with input and exit code. Use `--fail-fast` to stop at the first failed case.
- `compare` runs the same input on each backend. Defaults: `jit,debug` in the compiler and `jit,cpp` in the runner.
  The first is the reference. Use `--function` for a numeric result, otherwise supply process metadata for audio.
  `-D` and optimization overrides affect JIT and interpreter only. The report shows effective definitions per backend.
- Absolute tolerance defaults to `1e-6`. Non-finite results, different audio shapes and failed assertions fail the
  comparison. `--agent` reports `passed`, `reference` and ordered `backends` with `maxError`, `rmsError` and, on
  mismatch, `firstMismatch`. For scenarios, see each `scenarios[i].backends`. `--profile` adds `executionMs`
  excluding compilation. `--time-report` also covers setup, compilation and teardown.
- By default only failing audio cases write WAVs. `--output:default` or a template such as
  `--output:out/{input}-{scenario}-{backend}.wav` writes all renders. `--no-output` wins over both.
  A numerical mismatch also writes a float32 candidate-minus-reference WAV. Reports include `outputFile`
  and `differenceFile` when written. Existing files are never overwritten.

## Export a standalone SnexRunner project

```sh
snex_compiler export --input:Calc.snex --output:build
snex_compiler export "--input:fx/**/*.snex" --wrap-node --output:build --name:Filters
snex_compiler export --input:Calc.snex,Node.snex --wrap-node:Node.snex --output:build --build --build-config:Debug
```

- `export` generates a Projucer project and `build.bat` or `build.sh`. Default name: `SnexRunner`.
  Without `--build` it does not run Projucer or a native compiler. `--build-config` defaults to Release.
  Run the script directly to rebuild. On Linux the script stops after Makefile generation.
- The compiler reads `HisePath`, `UseIPP` and `VisualStudioVersion` from HISE's `compilerSettings.xml`.
  `--hise-path:` accepts an absolute source root. Without settings, supply this path; VS 2026 and no IPP are assumed.
- Explicit input tokens are the public URIs. Quote `*` and `**` patterns; each expands in alphabetical order.
  Use `--wrap-node` for all wrapped inputs or `--wrap-node:patterns` for a subset of a mixed export.
  Raw functions and complete unwrapped scriptnode callbacks use the class wrapper. Remove `#pragma snexclusive`
  before exporting a raw scratchpad. `--dump-cpp` is useful for inspecting individual generated adapters.
- The project embeds SNEX (including parameter declarations) and JS (or `--js:path`), definitions and optimization settings.
  External audio and data are not bundled. At runtime use `--cwd` for embedded JS resources or supply
  `--js:path` to replace the script and resolve resources relative to that file.
- Use a dedicated output folder. `.snex-export.json` tracks generated paths and content hashes. Re-exporting
  preserves unchanged files and build caches, rejects unrelated or edited files and removes stale generated files.
  A build failure retains the sources. With `--agent`, see `buildOutput` and `buildExitCode` for diagnostics.
- The runner defaults to `cpp`. Use `--backend:jit` or `--backend:debug` to compile the embedded SNEX instead.
  Runtime `-D` and optimization overrides require a SNEX backend. Omit `--input` for single-input exports.

### Maintainer smoke test

After the Debug compiler build, from the repository root on Windows or macOS:

```sh
python -B tools/snex_compiler/verify_runner.py --output "build/SnexRunner smoke" --build
```

This exports two identically named raw sources in different folders and one wrapped node. The generated
build script builds Debug. After deleting the temporary source tree, the harness checks both raw return values
and processes the node on C++, JIT and interpreter. It also checks `list`, wildcard comparison, fixed native
values under `-D` overrides and a three-scenario audio comparison. Omit `--build` for generation only.
The ordinary CLI suite exercises the script with stand-ins, not a native runner build.

### Stateful backend sweep

Use a separate output directory so the sweep does not replace the smoke test project:

```sh
python -B tools/snex_compiler/verify_sweep.py --output "build/SnexRunner sweep" --build
```

Without `--build`, this runs the JIT/interpreter sweep, checks separate JIT, interpreter and SNOB renders,
then exports a project. With `--build`, it also runs the Windows or macOS Debug runner after deleting the
source tree. Only two external WAV inputs are recreated in a fresh working directory.

The fixture uses raw and wrapped nodes named `Meter.snex`, two audio blocks per case and three scenarios
(A, B, A). The test checks each sample against an independent calculation and a separate `process` render,
checks compile and native binding counts, and verifies assertion failure continuation and `--fail-fast`.
The native pass deliberately changes a compile-time definition for JIT and interpreter. Only case B should
fail, producing three renders and one candidate-minus-reference WAV per input. The harness verifies the
files and exits successfully only if these expected failures are reported correctly.

## C++ compatibility and export preview

`create` generates a raw callback scratchpad starting with `#pragma snexclusive`. This opts the file out of
C++ export and the associated checks, not ordinary SNEX diagnostics. Remove the pragma and compile again to
check compatibility. For production nodes use `create --wrap-node` and pass `--wrap-node` when processing.

Raw functions and raw callbacks become members of a generated class. Do not define namespaces or use
class-scope `using namespace` directives in these files. Nested types and static functions cannot implicitly
access non-static root variables or call non-static root functions. Pass state explicitly instead. Runtime
callables such as `Engine.getSampleRate()` are available inside helpers via the active native instance.
Wrapped node templates can use namespace-level helpers.

```sh
snex_compiler run --input:Calc.snex --function:test --args:2 --dump-cpp
snex_compiler create --output:Filter.snex --wrap-node --js
snex_compiler process --input:Filter.snex --wrap-node --dump-cpp --agent
```

`--dump-cpp` previews the generated unity file and object header, then executes the selected SNEX backend.
It does not build or execute native C++. With `--agent`, read the `cpp` field. Source sessions only.

## Templates, definitions and named launches

`create --js` writes compact SNEX and Javascript by default. Add `--verbose` for documented templates.
Both start with `var RuntimeTargets = {};` so no modulation providers are required by the generated example.
Parameter automation uses the exact runtime `ID` instead of `Index`; the listener receives the ID string too.
The CLI writes declared defaults before prepare/reset. Only scheduled changes notify `onParameterChange`;
a timestamp-zero event overrides the default before the first sample.

### Event callbacks

Use `e.isNoteOff()` to identify a release even when its velocity is nonzero. `e.getTimestamp()` and
`e.getTimeStamp()` both return a sample offset. Use `e.setType(HiseEvent::Controller)` for an ordinary
CC. Like HiseScript MessageHolder, controller numbers 128 and 129 select pitch bend and aftertouch;
pitch bend values use all 14 bits. See the [event example](../snex_playground/test_files/regression/event_message_holder.h).

### Compile a scriptnode network (prototype)

Copy [DriveVolume.xml](../snex_playground/network_fixtures/DriveVolume.xml) to a scratch directory.
With the Debug compiler on PATH, run from that directory:

```sh
snex_compiler validate --input:DriveVolume.xml --agent
snex_compiler compile --input:DriveVolume.xml --optimizations:O3 --dump-source:Inspect.snex
snex_compiler validate --input:DriveVolume.snob --agent
```

`validate` on XML generates, compiles and checks the artifact in memory without writing a SNOB.
`compile` writes a sibling `.snob` unless you pass `--output:Other.snob`. The XML root ID selects the
wrapped node even if the filename differs. No `--wrap-node` is required. `--dump-source:path.snex`
writes the generated source for inspection on all three commands with XML input. Use a separate path:
the dump replaces its destination and is not required for compilation or reload. Compiler line numbers
refer to this generated source, not XML lines. `--agent` reports structured errors or artifact metadata.

For a stereo test, save this as `DriveVolume.js` next to the files:

```js
var TestSignal = {sampleRate:48000, data:[[0.25, 0, -0.5], [-0.5, 0, 0.25]]};
```

```sh
snex_compiler process --input:DriveVolume.xml --backend:jit --optimizations:O3 --output:source.wav
snex_compiler process --input:DriveVolume.snob --output:reloaded.wav
```

The second render needs the test signal but neither the XML nor the source dump. Use `--backend:debug`
on XML to run the SNEX interpreter. Match the signal width to `CompileChannelAmount` (1 or 2, default 2).
Conflicting `--channels` on compile/validate and `--poly` on network XML are rejected. Only the
[verified chain profile](../../guidelines/snex/runtime.md#generated-wrapped-networks-development)
is supported. Parameter XML is not a network. Unsupported nodes, connections and data modes fail
rather than silently disappearing. This does not compile arbitrary `#graph` blocks.

From `tools/snex_compiler`, run `python3 -B -m unittest test_cli_additions.CliAdditions -k xml_`.
The deployment tests remove XML and dumps before fresh-process SNOB inspection and rendering.

### Generated network builder checks (development)

From the repository root run
`python3 tools/snex_playground/buildandtest.py --test:snex_complex_tests --solo:network`.
Compare the [generated source](../snex_playground/network_fixtures/DriveVolume.snex) with the
[DLL header](../snex_playground/network_fixtures/DriveVolume.h). Both fix the first child's channel
count. The generated `#parameters <DriveVolume>` block defines the public interface; connections and
constructor defaults reference `Parameters::Drive` and `Parameters::Volume`. The DLL header declares
the same indices in `instance::Parameters` as `static constexpr int` constants. Tests compare parsed
parameter metadata with the XML and check initialization without host setters. They also cover
mono and stereo generation, wrapped stereo compilation on both backends, gain
smoothing, explicit `HasTail` and `SuspendOnSilence` overrides, rejected inputs and DLL header comparisons.

Generated SNEX shares the DLL generator's named type declarations. For example, `Volume<NV>` forwards
`Drive<NV>` and the public `DriveVolume` struct inherits `DriveVolume_impl::DriveVolume_t_<NV>`.
A template alias can mix fixed numbers of `int` and `typename` parameters. Its target can reorder or
repeat them, or refer to enclosing struct template parameters. Defaults and parameter packs are not
supported on aliases. Run `python3 tools/snex_playground/buildandtest.py --test:snex_complex_tests --solo:template-alias`
for the language cases.

[NestedRanges.xml](../snex_playground/network_fixtures/NestedRanges.xml) exercises fan-out across a
nested chain. Compare [generated SNEX](../snex_playground/network_fixtures/NestedRanges.snex) with
[DLL output](../snex_playground/network_fixtures/NestedRanges.h). The public `Amount` maps 0..1 to
-24..24 dB before `tanh` and -24..0 dB afterward. The same test repeats with a -10..10 source range.
The playground also loads two independent DriveVolume instances from the same generated SNOB bytes
and interleaves their frames with different gain settings. The CLI tests above cover source-free reload.

### Handwritten DriveVolume deployment check

From `tools/snex_compiler`, run `python3 -B -m unittest test_cli_additions.CliAdditions.test_instance_echo_deployment`
for the [InstanceEcho](graph_tests/handwritten/InstanceEcho.snex) stateful stereo fixture. The test generates a
48 kHz input, supplies two wet levels from a slider pack and automates feedback at samples 656 and 1280.
It checks the O3 JIT against an independent delay recurrence and compares source-free SNOB renders at
block sizes 1, 64 and 128. This checks sequential deployment, not concurrent program sharing.

From `tools/snex_compiler`, run `python3 -B -m unittest test_cli_additions.CliAdditions.test_drive_volume_deployment`.
The test uses the [handwritten chain](graph_tests/handwritten/DriveVolume.snex), not generated SNEX.
It compares mono and stereo O3 JIT and SNEX interpreter renders at block size 64 with fresh processes
loading the same source-free SNOB at block sizes 1 (frames), 64 and 128. Compare 24-bit PCM samples
exactly across runs and allow 0.00002 absolute error against the double-precision gain/tanh model for
float ramp accumulation and output quantization.

For an independent interpreted HISE capture use [the reference graph](graph_tests/DriveVolume.snex),
48 kHz, 2049 frames, 64-sample blocks split at events. Repeat signed 16-bit stereo pairs `(8192,-16384)`,
`(-4096,1024)`, `(0,4096)`, `(16384,-8192)`; use the left channel for mono. Start with Drive +6 dB,
Volume -6 dB, reset both gains to unity and smooth for 10 ms. At zero-based frame 641 set Drive to +12 dB;
at 1280 set Volume to -12 dB then send note 60 on (velocity 96); at 1537 send note 60 off (velocity 0).
The CLI test checks initial reset and listener order, not a second reset during processing or HISE parity.

```sh
snex_compiler create --output:Player.snex --js --parameters:Gain:0.25 --verbose
snex_compiler process --input:Player.snex -DQUALITY=2 -DENABLED -MSAMPLE="samples/piano.wav"
```

Repeat `-DNAME=value` for finite integer or double constants visible to SNEX and Javascript. `-MNAME=value`
accepts numbers or strings and is visible only to Javascript. Bare names mean 1. Both use `Preprocessors.NAME`
in Javascript. Do not define the same name twice or use both prefixes for the same name. Only external `-D`
values appear in the `preprocessors` field of `validate` output. Rebuild older SNOBs for format version 9.

### Self-contained node parameters

`create --parameters:Gain:1` writes a `#parameters` block in the source. Sibling parameter XML is ignored.
Place the block at file scope, before or after the node. Omit `<Filter>` to use the filename stem.

```cpp
#parameters <Filter>
const range Time { 0 .. 100 .. 2000 $ms };
export
{
    AttackTime[Time, ID:"Attack Time", DefaultValue:20];
    Gain[0 .. 1 $gain, DefaultValue:1];
};
#endparameters
```

The block targets `SNEX_NODE(Filter)`. This marker also makes a handwritten struct usable as a container
child. `DECLARE_NODE` is a compatibility spelling. Parameterless children need no `setParameter` method.
A chain can start with a channel-generic child: the compiler deduces `C` separately for each call to
`process(ProcessData<C>&)` and `processFrame(span<float, C>&)`. See the
[mono/stereo example](../snex_playground/test_files/regression/chain_generic_channels.h).

Use `Parameters::AttackTime` (0), `Parameters::Gain` (1) and
`Parameters::NumParameters` (2) inside the node. Wrapped nodes can declare or publicly inherit
`template <int P> void setParameter(double value)`. See [DriveVolume](graph_tests/handwritten/DriveVolume.snex)
for constructor-bound chain parameters. Unwrapped files use `void setParameter0(double value)` etc. A missing
`DefaultValue` warns and uses the snapped normalised midpoint. Out-of-range defaults are errors.
Local value/range constants and aliases do not escape the block. Graph wiring, `Value` and unscaled
inputs are not supported here. Omit the block for parameterless nodes.

`compile` embeds the definitions and semantic units in the SNOB. `validate --agent` lists `parameterIds`
and `parameterUnits` for the main node in declaration order. `parameterEnums` maps each node type,
including helpers, to its ordered identifiers. The array index is the enum value and the array length
is `NumParameters`. Unwrapped parameters use `global` (a colliding struct is shown as `::global`).
Programs without parameter enums report `{}`. Processing the artifact no longer requires the source.

### Processing callbacks

`process --block-size:1` uses `processFrame`; larger blocks use `process`. A node may implement
one, both or neither audio callback. The selected callback must support the test signal's channel
count. An exact mono or stereo overload takes precedence over a dynamic overload. Frame processing
supports mono and stereo signals only. The CLI does not synthesize missing callbacks.

`compile --agent` and `validate --agent` report `blockChannelMask` and `frameChannelMask` from
the SNOB's typed exports. Each mask combines mono (1), stereo (2) and dynamic (4); zero means no
callback for that mode. Cable bindings remain separate exports, not inferred from these masks.

Ordinary definitions are fixed at export. Numeric `RUNTIME_` definitions can be overridden on load:

```sh
snex_compiler compile --input:Filter.snex -DRUNTIME_MODE=1 --optimizations:O3
snex_compiler validate --input:Filter.snob --agent
snex_compiler run --input:Filter.snob --function:test --args:2 -DRUNTIME_MODE=2
```

Use comma-separated values for multiple scalar arguments, for example `--args:-2,1.5f,4.0`.
Format 9 embeds prepared UTF-8 SNEX source, not a native layout or lowered AST. Only load trusted files.
SNOB consumers require `HISE_INCLUDE_SNEX=1`, `HISE_INCLUDE_SNOB=1` and the SNEX preprocessor (on by
default). `HISE_HEADLESS_SNEX_COMPILER=1` keeps loading and local compilation but omits source export.

Comments and inactive authoring branches are removed. Variable names are shortened conservatively; this
is not encryption. The importer skips preprocessing when `runtimePreprocessors` is empty. Otherwise the
exported numeric values are defaults; `RUNTIME_SAMPLE_RATE` and `RUNTIME_MAX_BLOCKSIZE` fall back to
44100 and 512. Use `#if`, `#elif` and `#else` for deferred branches. Define ordinary macros outside
such branches. A specialization must preserve all public functions, parameter bindings and node properties.

The shared zstd dictionary is built into both sides. `python3.14 -B tools/snex_compiler/train_snob_dictionary.py`
benchmarks candidate sizes on held-out public playground fixtures. `--write 1024` deliberately replaces the
shared dictionary and requires rebuilding both sides and regenerating artifacts. Do not use proprietary inputs.

For project nodes, `setExternalData(const ExternalData& ed, int index)` receives a zero-based index within
`ed.dataType`, both at initialization and when a slot changes. For example, `NumTables = 2` and
`NumSliderPacks = 1` give table indices 0 and 1 and slider pack index 0. Use `ed.dataType` to distinguish
Table (0), SliderPack (1), AudioFile (2), Filter (3) and DisplayBuffer (4). In simulator metadata, a
SliderPack's first signal supplies both the number of sliders and their values.

Add a `CommandLineConfig` object to a metadata file. Example for `Player.js`:

```js
var CommandLineConfig = {
    "default": {
        "mode": "process",
        "backend": "interpreter",
        "metadata": { "SAMPLE": "samples/piano.wav" }
    },
    "compare": {
        "mode": "compare",
        "input": ["a/Player.snex", "b/Alternative.snex"],
        "backends": "jit,debug",
        "profile": true,
        "block-size": "fruity-loops",
        "seed": 42,
        "preprocessors": { "QUALITY": 2 },
        "metadata": { "SAMPLE": "samples/piano.wav" }
    }
};

// Replace the generated ExternalData declaration if selecting samples by filename.
var ExternalData = [{ DataType: "AudioFile", index: 0, file: Preprocessors.SAMPLE }];
```

```sh
snex_compiler launch --input:Player.js --list-configs
snex_compiler launch --input:Player.snex
snex_compiler launch --input:Player.js --config:compare -DQUALITY=1 -MSAMPLE="samples/bass.wav"
```

- Use `process`, `run`, `compare`, `compile` or `validate` as the mode. Use the target command's option names without
  `--`. Presence flags take booleans. Explicit CLI values override named settings, including individual definitions.
- `--config` defaults to `default`. Supply a source or a `.js` entry point. A JS entry looks for a sibling
  `.snex` then `.h` unless `input` selects another source. `--js:path` selects metadata explicitly.
- Resolve configuration `input` paths relative to the JS file. Each input uses its own parameter declarations and the same JS.
  Arrays run sequentially with independent runtimes. A failed run does not skip the rest, but the batch exits
  non-zero. Use unique output names, e.g. `--output:default` with distinct input stems. Do not share a trace path.
- Discovery evaluates top-level Javascript with inert host methods and only CLI-supplied definitions. Do not
  depend on generated signal contents or config-only values to construct `CommandLineConfig`. Actual runs
  evaluate the file again with all definitions and working host methods. `--list-configs` prints JSON only.

### Export a replay reference

```sh
snex_compiler process --input:Probe.snex --block-size:256 --output:reference.wav --export-metadata
```

With a fixed block size, `--export-metadata` writes a float32 WAV instead of the usual 24-bit PCM and a JSON
sidecar with the actual WAV stem. The output report includes `metadataFile`. The sidecar contains `SampleRate`,
`BlockSize`, `NumChannels`, `NumSamples`, `EventRaster`, `ParameterEvents` and `HiseEvents`. It describes the
host context and scheduled events, not the input audio or JS. Supply identical input separately. Random block
sizes cannot be replayed from a single block size. Use the running HISE context for integration references.

### Compile once, process several scenarios

A `process` or audio `compare` configuration can generate its `scenarios` array during discovery. Put this in the
sibling JS of a mono gain node with a `Gain` parameter:

```js
var gains = Preprocessors.QUICK == 1 ? [0.25, 1.0] : [0.0, 0.25, 0.5, 0.75, 1.0];
var runs = [];
for (var i = 0; i < gains.length; ++i)
    runs.push({ GAIN: gains[i] });
var CommandLineConfig = { sweep: { mode: "process", scenarios: runs } };
var gain = Preprocessors.GAIN == undefined ? 1.0 : Preprocessors.GAIN;
var TestSignal = { sampleRate: 44100, data: [[1, 0, -1]] };
var ParameterEvents = [{ ID: "Gain", Timestamp: 0, Value: gain }];
var Listeners = { onFinish: function(result) {
    Test.expectSignalEquals(result.data[0], [gain, 0, -gain], 0.00001, "Gain");
} };
```

```sh
snex_compiler launch --input:Gain.js --config:sweep -MQUICK=1 --list-configs
snex_compiler launch --input:Gain.js --config:sweep -MQUICK=1 --time-report --agent
snex_compiler launch --input:Gain.js --config:sweep --output:captures/{input}-{scenario}.wav
```

- Use a non-empty array of flat metadata objects. Explicit `-M` overrides scenario values, which override config
  `metadata`. Keys must not collide with `-D`. Do not vary compiled settings or runtime callable signatures.
- Each input compiles or loads once. Each scenario gets fresh DSP globals, native objects, JS and external data.
  A shared compilation failure stops that input. Otherwise launch continues after failures unless `--fail-fast`.
- Scenario indices start at zero. Use `{scenario}` for unique render paths. Shared output and trace destinations
  are rejected before execution. Use unique names for JS-managed files too.

After a Debug build, run `python -B tools/snex_compiler/test_cli_additions.py -v` from the repository root.

## Builtin Javadoc binding checks

From the repository root with both Debug tools on PATH:

```sh
python tools/hizywizard/buildandtest.py --suite binding
hizywizard tools/snex_compiler/tests/javadoc/Hizyfile
python tools/snex_compiler/buildandtest.py --build-only
snex_compiler --test-javadoc
```

`tests/javadoc/Builtins.h` is scanned, never compiled. Regenerate the fixture after editing it.
`--test-javadoc` reads `tools/snex_compiler/Builds/JavadocFixture.bin` relative to the working
directory or accepts an explicit binary path as its next argument. It requires a Debug CLI with
SNEX API docs, scriptnode metadata and scriptnode docs enabled. The tests inject a resource locally
into the real builders, not the production catalogues. They cover overload inheritance, explicit
call order, diagnostics, callback projection, structural facts and scriptnode JSON reload.
A separate production round trip checks the original three pilots, processor reset behavior and
exact parameter IDs such as `jdsp.jcompressor.Treshold` against registered facts and generated help.
Regenerate with `hizywizard tools/hizywizard/Scriptnode.hizy` before rebuilding after any `@node` edit.
Run `python -B tools/snex_compiler/test_lsp.py -k reverb -k openapi` to check reset help in both projections.
With the graph preprocessor enabled, the same command checks live declaration capture, original
source ranges, recovery, network comments and public parameter help inheritance using in-memory
graph and parameter blocks. Run `python -B tools/snex_compiler/test_lsp.py -k parameter_help`
for the corresponding completion and hover checks.
With the SNEX preprocessor enabled, `--test-javadoc` also checks live declaration identity and
original tag spans. Run `python -B tools/snex_compiler/test_lsp.py -k live_snex` for user-written
classes, fields, methods, overloaded functions and mixed graph/SNEX edits.
Run `python -B tools/snex_compiler/test_lsp.py -k javadoc` for precise warning ranges, edits
and validation. Live documentation warnings use LSP severity 2 and do not block compilation.

For export parity, run `snex_compiler --export-api` to different files before and after the change
and compare their bytes separately. Synthetic test prose must never appear in either export.

## Export the API catalogue (preview)

```sh
snex_compiler --export-api snex_api.json
```

The preview exports `PrepareSpecs`, `HiseEvent`, `sfloat`, `sdouble`, `DataReadLock`, `ModValue`,
`PolyData`, `ProcessData`, `ProcessDataDyn`, `FrameProcessor`, `OscProcessData`, `span`, `dyn`, `heap`,
`ExternalData`, `MonoSample`, `StereoSample`, `FFTInfo`, all 121 `Math` overloads, six `ranges::` functions
and eight `index::` templates. It also covers `ChannelPtr`, `ExternalFunctionMap`, `ExternalFunction`
and `ranges::Identity`. The first shared scriptnode record, `fx::reverb`, adds the native class,
setters and callbacks (including both channel overloads). Use `#include <fx>` for native completion;
graph hover on `fx.reverb` uses the same attached help without requiring an import. Qualified schema keys use dots (`index.wrapped`); `x-snex-name` retains
`index::wrapped`. Conditional loop fields have `x-snex-availability` and are not required.
For overloaded functions, use `x-snex-signature` to display the declaration rather than the suffixed path.

The preview also exports optional data policies, parameter connections, containers, wrappers, FFT controls
and sample analysis. Check `x-snex-include` rather than inferring the library from the type name.
For example, `wrap::fft_analyser` comes from `<wrap>`, not `<sample_analysis>`. Handwritten SNEX
supports serial `container::chain`, not `container::split`. The old split prototype processed serially.
The prototype `core::midi` registration was also removed. Native scriptnode `container.split` and
`control.midi` are unaffected. Data policies appear in completion even
before `<data>` is included, but strict compilation requires it. Other optional templates follow the
current document's imports. The catalogue shows mono and stereo fixed callbacks; actual overloads depend
on the compiler channel count. Segmented analysis methods require `Segmented` set to 1.

```cpp
#include <data>
#include <sample_analysis>

data::external::table<0> firstTable;
int segmentCount(AnalysisReader<float, 0, 1>& reader)
{
    return reader.getNumSegments();
}
```

`x-snex-constants` contains the four numeric `Math` constants and, on `Globals`, the compile-time
`NumChannels` constant. `Globals` also lists the five built-in type aliases under `x-snex-aliases`.
Use these global names without a prefix. Context-dependent values are not fixed by the exporter.
The OpenAPI 3.0.3 paths are documentation, not HTTP endpoints. Disable interactive requests in viewers. The command replaces the destination
file and requires neither a project nor a running language server. `--strict` is not implemented yet.

Warnings and hints appear as Markdown blockquotes in completion and as an ordered `x-admonitions`
array in OpenAPI. Each entry has a `type` and `description`, with optional `title`, `example` and
`badExample`. Render `badExample` as code to avoid, not as a usage example.
Vector Math hints also carry `backend` (`xsimd`, `ipp`, `accelerate` or `juce`). The catalogue lists
all optimized implementations, even those unavailable locally. Completion shows only the one selected
by the current compiler build, or no optimization hint for a scalar kernel.

`snex::docs::Helpers::createApi()` builds the same definitions used by completion, without
creating a compiler. `ValidatedJSON::OpenAPI` produces a `juce::var` tree; the CLI writes UTF-8
with `juce::JSON::toString`. The LSP wire parser is independent. `HISE_INCLUDE_SNEX_API_DOCS=0`
omits the migrated definitions and exporter, not the methods. It defaults off for frontend and
project DLL builds. Older inline documentation is not yet covered by this switch.

`HISE_INCLUDE_SCRIPTNODE_DOCS` controls scriptnode help independently of structural graph metadata.
Native node documentation requires both documentation flags. The structural node catalogue uses JSON
schema version 4 with structured documentation. Regenerate older snapshots: v2 and v3 are rejected.
Its version is independent of OpenAPI.

`python -B tools/snex_compiler/test_stripped.py` builds an isolated Debug CLI with both switches off,
checks that the exporter and sample prose are absent, and verifies native calls, defaults and
visibility through the language server. It does not replace the ordinary Debug executable or
Zed server. Verified on Windows. See the [catalogue plan](api-catalogue-plan.md) and
[authoring guide](../../guidelines/style/snex-api-documentation.md) before adding a class.

## Language server development

`snex_compiler --lsp` starts the standalone JSON-RPC server over stdio. Use the flag alone. Stdout is
reserved for protocol frames. The server accepts full document updates with UTF-16 positions. It parses
unsaved editor text after 200 ms of inactivity. If there are no blocking parser errors, a separate compiler
checks function bodies after 500 ms of inactivity. Save flushes both stages. The server publishes the first
strict error without discarding the recoverable symbol tree.

Validation stops before function compilation and root constructors. It uses two channels and the stock CLI
callable signatures. Fixture scripts are not executed, so names supplied only by JavaScript (such as `Probe`
in `Timeline.snex`) may be unresolved.

When the client's `initialize.rootUri` points to a local folder containing `project_info.xml`, files under
that root can complete public project library names in DSL `import` and SNEX `#include <...>` positions.
For example, request completion after `import analog:` for exact pins. Angle includes use the latest release.
The server does not search parent folders or assign the project to untitled or out-of-root documents.
Hover and definition use the selected release for graph exports, wrapped types and native members. See
[the two-release example](../../guidelines/snex/graph-dsl.md#try-library-navigation-in-hise).
Open an ambiguous private file via definition to carry the owning release. Direct opens do not guess.
Only the document being queried overlays saved library sources. `textDocument/didSave` and
`workspace/didChangeWatchedFiles` refresh saved project libraries. Without a notification the next editor
query or pending diagnostics check picks up changes. This includes transitive edits to the same release;
no language-server notification executes library tests. The standalone strict syntax pass is
skipped for author and linked documents that require project resolution; use the compiler for validation.

Request completion explicitly or type `.` or `::`. Completion uses the recoverable parser even after strict
validation fails. Clients supporting snippets can tab through function arguments and template parameters.
Lookup supports locals, simple receivers and qualified names, not arbitrary chains such as `analyser.get<0>().`.

Hover uses the full, case-sensitive identifier under the pointer and shows signatures and available
completion documentation. Go-to-definition targets declarations in the open snapshot, not files on disk.
Graph navigation also supports find-all-references. Hover concrete `=>`, `<=>` and `|=>` operators to inspect
units, scaling, known ranges, provenance and fan-out. Conversion completion uses catalogue signatures.
There is no speculative instantiation of generic templates or numerical interval propagation.
Diagnostics expand the compiler's standard node markers before checking inherited parameter setters.
If declaration inspection fails, the diagnostic includes the underlying error rather than reporting a missing setter.

Restart the Zed language server after the Debug build. Highlighting separately requires committing the
regenerated `tree-sitter-snex/src` in the external extensions checkout, pinning that revision in
`zed-snex/extension.toml` and reinstalling the dev extension.
Overloaded calls can return several declarations. Built-ins have documentation but no source location.
A macro expansion that changes columns can prevent navigation: projected names must match the source.
Document symbols include nested declarations, with a flat list for clients without hierarchy support.
All three features use the same recoverable snapshot as completion, without waiting for validation.

Build first, then test the exact Debug executable with no running HISE or editor:

```sh
python tools/snex_compiler/buildandtest.py --build-only
python tools/snex_compiler/test_lsp.py -v
```

The harness does not rebuild or search PATH for `snex_compiler`. A normal client sends `shutdown`, waits
for the null result, then sends `exit`. Exit without shutdown, unexpected EOF and broken framing return 1.

## Run FFT examples

```sh
python tools/snex_compiler/buildandtest.py --test:IdentityPlayer --backend:jit --optimizations:O3
python tools/snex_compiler/buildandtest.py --test:TransportPlayer --backend:jit --optimizations:O0
```

`IdentityPlayer` requires a stereo WAV at `examples/wave_files/beat.wav` by default.
`TransportPlayer` generates its own input. Use block sizes above 1:
the FFT player does not implement frame processing. See [examples/Readme.md](examples/Readme.md).

## Run a focused example

```sh
python tools/snex_compiler/buildandtest.py --test:Timeline
python tools/snex_compiler/buildandtest.py --test:Timeline --backend:jit --block-size:fruity-loops --seed:42
python tools/snex_compiler/buildandtest.py --test:simulator/Timeline --backend:jit --optimizations:O3
```

`--test` selects one `.snex` file by unique name or path relative to `examples/`.
The script builds first, then invokes `process` with the exact Debug executable, not
an installation on PATH. It stops on build failure and propagates the build or CLI exit code.
Defaults: `--backend:debug --optimizations:O0 --block-size:64`. O3 changes SNEX passes,
not the native build configuration. Do not use Debug timings for performance comparisons.

Add `--dry-run` to resolve paths and print commands without building or running examples.
Use `--help` for all options. See [examples/Readme.md](examples/Readme.md) for running
examples separately with an existing executable.
