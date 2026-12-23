# SNEX CLI launch scenarios, C++ exporter and SnexRunner

All seven phases complete. Native smoke tests and regression sweeps passed on Windows (VS 2026 Debug).

## Implementation status

- Phase 1: the compiler uses the opt-in `hi_snex/snex_cli/snex_Cli.cpp` unity implementation and
  `snex::cli::perform()`. The compiler frontend owns console output, LSP and message-loop shutdown.
- Phase 2: `launch` supports `process` scenarios for source JIT/debug and SNOB. See `tools/snex_compiler/README.md`
  and `test_cli_additions.py`. Each input owns one linked program. Sequential instances restore pre-construction
  global storage at the same addresses, reconstruct native roots and bind fresh JS callbacks. This is not a
  concurrent instance API. The interpreter borrows the same MIR storage.
- Phase 3: URI and metadata resolution live in `snex_Input.cpp`. The embedded branch expects the generated
  project to define `EmbeddedData::getInputs()` from `snex_EmbeddedData.h`. The phase 5 runner verified
  duplicate stems and execution after removal of the original source tree.
- Phase 4: `run` and `process` support `--dump-cpp` on source sessions. The exporter consumes the include-scan
  source snapshot and the compiler's resolved runtime signatures. It emits `snex_objects.cpp`, a `snex2cpp::createFactory()`
  entry point and URI-derived object headers. The CLI suite checks generated text, not native execution.
  Generated adapters passed the phase 5 smoke test. `testHardcodedCallableReset` remains a separate maintainer check.
- Phase 5: `snex_compiler export` generates the project, registry and build script. Use `--wrap-node` for
  wrapped collections or `--wrap-node:patterns` for wrapped members of a mixed collection. The CLI suite runs
  the build script with stand-ins. Maintainer verified the Windows VS 2026 Debug build and smoke test with
  `python tools/snex_compiler/verify_runner.py --output "build/SnexRunner smoke" --build`. Both same-stem raw
  inputs and the wrapped node passed on C++, JIT and interpreter after removal of the source tree.
- Phase 6: added runner `list`, shared function/audio `compare`, launch comparisons and runtime batches.
  Debug compiler CLI and LSP regressions passed (35 each). Maintainer verified the extended Windows Debug
  smoke test: registry, wildcard comparison, fixed native definitions and three-backend scenarios.
- Phase 7: `tools/snex_compiler/verify_sweep.py` passed the two-input, three-scenario compiler sweep with
  12 JIT/interpreter captures and separate process checks including SNOB. The maintainer ran
  `python -B tools/snex_compiler/verify_sweep.py --output "build/SnexRunner sweep" --build`.
  All 18 JIT/C++/interpreter renders passed, including state isolation, compile counts and failure handling.
  The deliberate mismatch produced the expected diagnostics and eight failure-only artifacts.
- Compatibility checks run during source compilation and SNOB authoring. Format 9 stores neither the original
  creation context nor the pragma. Reloading a prepared artifact still uses the unrestricted compiler; carrying
  the policy through runtime specialization remains open pending a SNOB format decision.

## Workflow

```sh
snex_compiler export --input:fx/Filter.snex,fx/Delay.snex --output:build
snex_compiler export "--input:fx/**/*.snex" --output:build --name:FxRegression --build
snex_compiler export --input:Math.snex --output:math --build --build-config:Debug
```

Generate a native console project containing the C++ objects, original SNEX sources, parameter XML and JS metadata.
Keep the compiler, MIR JIT and interpreter in the runner. No original source tree is required at runtime.
External audio and other data files are not bundled. The examples below assume the default executable is on PATH.

```sh
SnexRunner list
SnexRunner process --input:fx/Filter.snex --block-size:512 --wrap-node --backend:cpp
SnexRunner process --input:fx/Filter.snex --block-size:512 --wrap-node --backend:jit
SnexRunner compare --input:fx/Filter.snex --profile --backends:jit,cpp,debug
SnexRunner compare --input:Math.snex --function:calculate --args:42
SnexRunner compare "--input:fx/**/*.snex" --fail-fast --agent
SnexRunner launch "--input:fx/**/*.snex" --config:regression
SnexRunner process --input:fx/Filter.snex --js:AlternativeTest.js
```

### Command surface

- Share parsing, execution, help, JSON (`--agent`) and exit conventions. Advertise only supported commands/backends.
- `snex_compiler`: keep existing commands including SNOB compile/validate and LSP. Add `export` and `compare`.
  Default execution backend: `jit`. A request for `cpp` should explain how to export, never fall back.
- `SnexRunner`: `run`, `process`, `compare`, `launch`, `list`, help and version. Default backend: `cpp`.
  `list` reports embedded URIs and available backends. Infer the input when exactly one object is embedded.
- Support `compare` as a JS launch configuration mode. Keep existing CLI spellings including `--block-size`,
  `--wrap-node`, `--poly`, `--optimizations` and `--profile`.

## Identity, metadata and resources

- Explicit comma-separated input strings are the public URIs. Resolve disk paths separately at export.
  Do not compute a common prefix, reduce paths to stems or fall back to a unique basename.
- Expand `*` and recursive `**` deterministically in alphabetical order. Each result gets exactly the relative URI
  it would have had if spelled out. A pattern matching nothing is an error. Quote patterns in shell examples.
- Allow identical stems in different directories. Isolate generated identifiers, namespaces, header names and
  automatic render destinations so they cannot collide. Never use an unchecked URI as an output path.
- Embed source, XML and JS under the corresponding URIs. C++ and both SNEX backends select the same snapshot.
  No filesystem fallback for missing embedded source. The generated factory must match the full URI.
- `--js:path` replaces the embedded JS from disk, including launch configurations. No merging or fallback if
  missing or invalid. External launch inputs select embedded URIs, not files relative to the external script.
- Keep `--cwd` for filesystem operations, not embedded object selection. Resolve relative resources against the
  working directory for embedded JS and the script directory for external JS. Respect absolute resource paths.
  Missing or unreadable external data, reference audio or test signals abort that invocation with an error.
- Runtime wildcards search the registry, not disk. Expand above command handling and use a fresh runner per input
  for `run`, `process`, `compare` and `launch`. Preserve other arguments and normal per-input JS resolution.
  Aggregate results in text and JSON. Continue after failures unless `--fail-fast`; any failure means non-zero exit.

## Launch scenarios and execution lifetime

Implement scenarios first for `launch` with `mode: "process"`. JS builds the optional `scenarios` array during
configuration discovery using CLI `-M` values. No new scenario flags, matrix syntax, external JSON or persistent cache.
Without `scenarios`, preserve existing behaviour. Audio `compare` shares the process scenario execution model.

### Example

For a stereo gain node with XML parameter `Gain` (0-1), the sibling JS defines both the sweep and test metadata:

```js
var gains = Preprocessors.QUICK == 1 ? [0.25, 1.0] : [0.0, 0.25, 0.5, 0.75, 1.0];
var runs = [];
for (var i = 0; i < gains.length; i++)
    runs.push({ GAIN: gains[i], CASE: i });

var CommandLineConfig = {
    sweep: {
        mode: "process", backend: "jit", optimizations: "O3",
        "block-size": 64, scenarios: runs
    }
};

var gain = Preprocessors.GAIN == undefined ? 1.0 : Preprocessors.GAIN;
var TestSignal = { sampleRate: 44100, data: [[1, 0, -1], [1, 0, -1]] };
var ParameterEvents = [{ ID: "Gain", Timestamp: 0, Value: gain }];
var Listeners = {
    onFinish: function(result) {
        Test.expectSignalEquals(result.data[0], [gain, 0, -gain], 0.00001, "Gain");
    }
};
```

```sh
snex_compiler launch --input:Gain.js --config:sweep -MQUICK=1 --list-configs
snex_compiler launch --input:Gain.js --config:sweep -MQUICK=1 --time-report
```

Expect two independent runs in order, one compilation. Without `-MQUICK=1`, expect five runs including zero.
The same loop can combine file paths, parameter values and unique capture names.

### Discovery and execution contract

- In `snex_LaunchConfiguration.cpp`, evaluate discovery once per launch configuration with CLI definitions and
  existing safe stubs. Snapshot the selected list. `--list-configs` shows the generated array without DSP or
  resource I/O. Ignore configuration reconstructed when evaluating JS for individual runs.
- Before processing, require a non-empty array of flat objects using `-M` key/value rules. Merge per key:
  config metadata < scenario < explicit CLI `-M`. Reject collisions with `-D`. Scenarios cannot change compilation
  settings, runtime specialization, channel capacity or callable signatures.
- In `snex_CommandLineRunner.cpp`, compile source or load a trusted SNOB once per input, not per scenario.
  For multiple inputs run the scenario list in declaration order for each input. A compiled program must support
  fresh instances. If it cannot, fix ownership first; repeated launches or calling `reset()` alone are insufficient.
- For each run, re-evaluate JS with fresh merged `Preprocessors`. Recreate mutable DSP state, JS callbacks,
  external data bindings, simulator and assertions. Run normal prepare/reset/process/teardown. Never retain callbacks
  into a destroyed JS engine. Globals must not leak between runs.
- For audio `compare`, prepare one program per input and backend, then compare fresh instances for each scenario.
  Native objects come from the generated factory. The wildcard loop creates runners per input, not per scenario.
- Preflight output and trace collisions across inputs and scenarios before writing. Reject shared destinations.
  Scripts must supply unique names for JS-managed dumps. Identify input and scenario index on failure, continue
  independent runs unless `--fail-fast`, and return non-zero if any fail. Preserve machine-readable `--agent` output.
  `--time-report` must demonstrate one compilation/load per input and backend.

### Acceptance

Compare each capture with a separate `process` invocation using identical `-M` values. Test source JIT and SNOB
separately. Include a stateful node whose reset does not clear a counter, two different audio files, repeated identical
scenarios, a failing middle case, malformed lists and output collisions.

## Shared CLI and native backend

### Shared invocation boundary

- Keep the CLI first class. Both executables call `snex::cli::perform(const StringArray& args)` with one token
  per argument, starting with the command (no executable name). Reuse the same parser and execution path.
- Return the exit code, structured output (`var`) and formatted console text. Reuse the existing agent result
  object without a JSON round trip. Move printing out of the runner destructor and into the executable frontend.
- Scope mutable execution state and diagnostics to each invocation. Resolve `--cwd` locally, never by changing
  the process working directory. Leave JUCE initialization, message-loop shutdown and LSP outside `perform()`.

### Lookahead only: in-process HISE invocation

A future HISE caller could pass a `StringArray` directly to `perform()` without launching a subprocess. Keep that
possible when making ownership and lifecycle decisions. HISE integration, including IDE build wiring, workbench UI
and REST endpoints, is outside this plan. No separate execution engine or typed request API is required.

### Source resolution and backend selection

- Move shared code from `tools/snex_compiler/Source/` to `hi_snex/snex_cli/` as an opt-in unity include.
  Keep LSP and its entry point in the compiler. Do not add CLI code to ordinary HISE module builds.
- Define `SNEX_CLI_EMBEDDED` project-wide as 1 for the runner, default 0 elsewhere. Concentrate differences in
  URI resolution, command availability, backend selection and factory creation. Avoid a new provider hierarchy.
- In `snex_CommandLineRunner.cpp`, use URI helpers for input identity, sibling metadata, existence and reads.
  Reuse `getUriContent()` for JS, XML text and unit test enum extraction. Update `snex_LaunchConfiguration.cpp`
  to use the same helpers. Keep real file operations for external resources, traces and renders.
- In `hi_snex/snex_public/snex_SnexMetaFactory.cpp`, select `RawStringProvider(code, uri, instanceId)` from
  the registry for embedded JIT/debug sessions. Keep `FileCodeProvider` otherwise. Route `cpp` to the generated
  factory. Keep project generation separate from `SnexSessionExporter` so native code generation remains reusable.
- Preserve raw free functions for `run`, function comparison and ScriptSnexObject. Keep the existing native
  class wrapper for per-instance state. Use `CreateData::context` as the single source of truth. Forward it
  from `SnexSession` through `jit::Compiler` to `BaseCompiler` before parsing. No separate compatibility flag.
  Propagate the same context on SNOB recompilation. Leave standalone compiler use without a context unrestricted.
- In both `RawFunctions` and `ScriptnodeCallbacks`, reject namespace definitions and class-scope `using namespace` during parsing. Allow type
  aliases and qualified names. During semantic resolution reject implicit access to non-static root variables
  and calls to non-static root functions from nested types or static functions. Check resolved owners before
  inlining, including complex root objects. Allow explicit object access, valid static constants and runtime
  proxies. Report source diagnostics in normal compilation, not in the exporter. Test both contexts.
- Keep root-level `ScriptnodeCallbacks` for processing and native export using the same class wrapper and
  compatibility rules as `RawFunctions`. Recommend `--wrap-node` for production. For `WrappedTemplateNode`,
  copy the source into a unique namespace, not the adapter class. Namespace helpers are fine; mutable instance
  state belongs in `template <int NV> struct NodeName`. Support mixed collections.
- For SNEX compilation keep `WrappedTemplateNode` and `ScriptnodeCallbacks::createCodeTransformers()` for the
  voice-specialized instance and root entry points. Native adapters own the corresponding node directly.
  Follow the project DLL mono/poly factory model, selected by `--poly`, independent of channel count.
- Keep existing unwrapped examples and fixtures. Select the contract by execution context, not function name.
- Preserve the six block/frame callback signatures: `ProcessData<1>`, `ProcessData<2>`, `ProcessDataDyn`,
  `span<float, 1>`, `span<float, 2>` and `dyn<float>`. Reuse `HardcodedSnexObject` detection and
  `FunctionCollection::initialise()` in `hi_dsp_library/snex_basics/snex_Callable.*` for the channel mask.
  Verify against SNEX metadata. No extra export-time channel specialization matrix.

### Raw function and scriptnode callback opt-out: `#pragma snexclusive`

- Only `snex_compiler create` generating raw scriptnode callbacks adds this header by default:

```cpp
#pragma snexclusive
// Quick SNEX scratchpad. For production nodes, use snex_compiler create --wrap-node.
// Raw callbacks have C++ export restrictions. Remove the pragma above to check them on the next compile.
```

- Do not add the pragma to `--wrap-node` templates or implicitly opt existing raw files out of checks.
  Removing the pragma restores normal compatibility diagnostics immediately. No separate check command is needed.

- Place `#pragma snexclusive` at the beginning of a raw SNEX source file to declare it SNEX-only. Consume it
  during preprocessing and expose the file's exportability through the compiler/session. Do not rescan source
  in the exporter. The pragma does not change `CreateData::context` or affect `WrappedTemplateNode`.
- Disable only the raw C++ compatibility checks for this file in JIT, interpreter and SNOB compilation and
  recompilation. Keep ordinary SNEX diagnostics. Never carry the opt-out into another file or invocation.
- Reject C++ export of a marked raw file even if its code would otherwise be compatible. Identify the source
  and `#pragma snexclusive` in the error. Fail before publishing any part of a batch export.
- Include the opt-out hint in every raw C++ compatibility diagnostic, for example:

```text
Line 14: Cannot access root variable 'gain' from a nested class.
This construct is incompatible with C++ export.
Add #pragma snexclusive at the beginning of this file if it is intended for SNEX execution only.
```

### Definitions, runtime dispatch and assertions

- Record export-time definitions and optimization settings. JIT/debug inherit them, with runtime `-D` overrides
  allowed. Native definitions are fixed. In `compare`, apply overrides only to JIT/debug and report the effective
  definitions per backend. Do not silently pretend a native-only override took effect.
- Generate stateless namespace-level runtime proxies visible to helpers and nested types. Store bindings on the
  instance. At every external native entry point, including registered methods, parameter and DSP callbacks,
  use `ScopedRuntimeContext<T::RequiresRuntimeContext> context(object);` inside the native adapter. The true
  specialization saves and restores a thread-local context pointer for reentrant calls. The false specialization
  is empty and never touches TLS. Set the flag per object from used, non-stripped runtime calls only.
- External JS may change implementations or add methods. Require every used native callable by class, method and
  signature. Keep `HardcodedSnexObject::buildIndexes()` and generated registration in sync:
  resolve overloads, avoid duplicate wrappers, and propagate a compile failure such as `Can't resolve "Engine.getGain"`
  instead of silently recording -1. No fallback to embedded implementations.
- Use the existing `NoDebugCalls` pass selection (`--optimizations:O3` includes it). Keep the interpreter exception:
  debug callbacks remain enabled there. JIT applies the pass at compile time, native C++ at export time.
  Runtime options cannot restore stripped native calls. Report actual debug-call availability to JS.
- In `hi_dsp_library/node_api/helpers/node_macros.h`, add `SN_RUNTIME_NOOP_VOID_0` through `_3` matching
  dispatch macro signatures, including the unused index. Emit empty inline methods with unnamed parameters.
  In `hi_snex/snex_cpp_builder/snex_jit_SnexSessionExporter.cpp`, select noops per callable only when
  `stripDebugCalls && cb.isDebugCall`. Require void return, omit from index registration and keep real dispatch
  indices contiguous. Preserve the existing source conversion; no extra parsing or call-site rewriting.
- Debug arguments must be side-effect-free. C++ still evaluates arguments unless the compiler can eliminate them.
  Native Debug/Release and SNEX optimization levels are separate. No extra assertion or stripping switch.

## Project generation and builds

- Default `--name:SnexRunner`. Validate the name before using it for project, script and executable names.
  Use an embedded raw XML template derived from `tools/snex_compiler/snex_compiler.jucer`, not a PIP.
  Preserve module dependencies, C++17, platform flags and Debug/Release configurations. Escape placeholder values.
- Read `HisePath`, `UseIPP` and `VisualStudioVersion` from global `compilerSettings.xml`. Follow the platform
  locations in `hi_tools/mcl_editor/code_editor/LanguageManager.cpp`. Absolute `--hise-path` overrides only the root.
  Without settings, require a valid explicit root; default to VS 2026 and IPP off. Diagnose missing prerequisites.
- Generate `<name>.jucer`, `Source/Main.cpp`, embedded registry, `Source/snex_objects.cpp`, generated headers and
  `build.bat` or `build.sh`. Use one unity translation unit for all native objects, as in the project DLL.
- Stop at the first export failure. Stage generation and check collisions before publishing; leave the previous
  export untouched on generation failure. Replace changed content only, remove stale exporter-owned files only,
  reject unrelated collisions and preserve build caches. Track ownership across exports.
- Generate only by default. `--build` runs the script synchronously, Release unless `--build-config:Debug`.
  Scripts remain directly runnable for incremental rebuilds. No separate CLI build command.
- Adapt `hi_backend/backend/CompileExporter.cpp` (`BatchFileCreator` and `compileSolution`) without linking
  `hi_backend`. Run bundled Projucer `--resave`, then MSBuild on Windows or `xcodebuild` on macOS. On Linux
  stop after Makefile generation and print its location. Handle spaces, executable permissions and exit codes.
- Native build failure differs from export failure: retain generated sources for inspection, forward raw compiler
  output without `#line` remapping, return non-zero and preserve the last working executable. Keep agent JSON valid.

## Comparison contract

- `--function` selects return-value comparison; otherwise compare the processed audio in memory. Give each backend
  identical test inputs and scheduling, fresh execution state and the same metadata unless explicitly overridden.
- Defaults: `jit,cpp` in SnexRunner, `jit,debug` in snex_compiler. `--backends` overrides order; first is reference.
- Absolute tolerance `1e-6`, `--tolerance:0` for exact numerical equality. Non-finite values and shape mismatches
  fail. Report maximum absolute error, RMS error and first mismatch with channel/sample or function result.
- `--profile` adds timing using existing profiling facilities. Do not include compilation in execution timings.
  Assertion failures remain failures. Do not require equal assertion counts when debug calls differ.
- By default write audio only on failure when renders exist. Explicit `--output:default` or a path requests all
  renders; `--no-output` suppresses them. Preserve `{backend}` and avoid batch overwrites. Write 32-bit float
  difference WAVs for mismatches against the reference. Include artifact paths in human and agent reports.

## Implementation sequence and verification

1. Extract the shared CLI, `perform()` entry point and build flag. Check command, help, agent and LSP parity.
   Verify consecutive CLI invocations do not share diagnostics or change the process working directory.
2. Separate compiled programs from execution instances. Implement and verify the launch scenario contract above
   for JIT and SNOB before adding another backend.
3. Centralize URI reads and add embedded lookup. Check duplicate stems, external JS overrides, relative audio paths,
   missing resources and execution after moving the runner away from the original sources.
4. Repair native generation and dispatch. Exercise overloaded and missing methods, mixed noop/dispatch classes,
   O0/O3, raw function calls, raw namespace rejection, wrapped processing, mono/poly creation and channel masks.
   Test nested helper calls, reentrant instance switching and no TLS access for pure DSP or stripped-only calls.
   Check raw vs wrapped `create` output, remove the pragma and recompile valid and incompatible raw callbacks.
   Verify the `#pragma snexclusive` hint, opt-out across SNEX backends, rejection of marked files at export,
   and unchanged checks on the next unmarked file.
5. Add export, template, registry and scripts. Check wildcard identity, no-match errors, failed export rollback,
   incremental timestamps, collisions, stale files, paths with spaces and native build failure diagnostics.
6. Add `list`, `compare`, scenario-aware launch and runtime batches. Check exact/near/non-finite results, profiling,
   definition overrides, output policy, aggregate exit status, `--fail-fast` and JSON parity.
7. Exercise input x scenario x backend sweeps against native builds. Verify isolated state, compile counts and
   unambiguous per-scenario comparison artifacts. Follow repository build restrictions: agent-run
   compiler builds are Debug only via the documented workflow. Native runner builds and Release checks are for
   the maintainer unless repository permissions change.
