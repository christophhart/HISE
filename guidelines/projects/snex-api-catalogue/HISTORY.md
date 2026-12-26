# History - snex-api-catalogue

### Source-reported history

- Source: `hi_snex/development_plans/migration/drafts/snex-api-catalogue.md`. The controlling sequence is A:1-8 from [A](../../../hi_snex/development_plans/migration_payload/api-catalogue-plan.md). Related context: [inventory](../../../hi_snex/development_plans/migration/INVENTORY.md), [Q5](../../../hi_snex/development_plans/migration/CLAIM_RESEARCH.md), [landscape](../../../hi_snex/development_plans/migration/ARCHITECTURE.md) and [roadmap](../../../hi_snex/development_plans/migration/drafts/snex.md).
- The reported builtin snapshot had 33 entries, 249 operations, 56 field declarations, five constants and five aliases. Counts depend on configuration. Windows Debug reported 28 protocol/export passes, 53 diagnostics cases and three isolated docs-off checks. These are historical results, not release acceptance.
- Under `tools/snex_compiler/`, `test_lsp.py` compares two exports byte for byte, checks signatures, examples and selected receivers, and submits examples for diagnostics without execution. `test_lsp.py:741-846` covers selected wrapper completions and expects base schemas plus `fx.reverb` in that configuration. `test_builtin_documentation_coverage` checks wire signatures and fenced examples through strict diagnostics, not every host library or instantiation.
- `test_stripped.py` checks a separate binary for command rejection, selected strings, calls, defaults and visibility, not all legacy prose. The stripped Debug CLI omitted migrated definitions, the template metadata slot and exporter without deploying to Zed. Timeline and IdentityPlayer (JIT O3) also passed on that Windows binary.
- Historical Debug replay from the repository root: `python tools/snex_compiler/buildandtest.py --build-only`; `python -B tools/snex_compiler/test_lsp.py -v`; `python tools/snex_playground/buildandtest.py --test:snex_diagnostics`; `python tools/snex_compiler/buildandtest.py --test:Timeline`; `python tools/snex_compiler/buildandtest.py --test:IdentityPlayer --backend:jit --optimizations:O3`; `python -B tools/snex_compiler/test_stripped.py`.
- A:3 builtin batches 1-6 and closeout form the working baseline. Under `hi_snex/snex_docs/snex_docs_*.cpp`, `ExternalObjects` covers PrepareSpecs and batch 4, `ExternalComplexTypeLibrary` the other external types, `ComplexTypeLibrary` arrays, `ApiClasses` maths and `IndexLibrary` indices.
- Batch 1 covers PrepareSpecs, HiseEvent, sfloat, sdouble and DataReadLock. Construction belongs on the lock class; only `isLocked()` is exposed as a method. Ramps share prose but retain precision-specific types. Native function-map, lock parity, `ramp1` and `sdouble_milliseconds` checks passed.
- Batch 4 covers ExternalData, MonoSample, StereoSample and FFTInfo, including borrowed lifetime, XYZ versus single-file lookup, round-robin and actual window timing. Sample `ChannelData` is `span<block, 2>`. This did not cover `data::` policies.
- Batch 5a exports all `isImplemented()` hints for 19 VectorMath methods via `withVectorMath<Op>()`, without scalar hints. Completion uses `resolveBackend()`, not `isAvailable()`. Batch 5b covers 121 Math signatures and six qualified `ranges::` calls. Math binds after all registrations in `hi_snex/snex_library/snex_jit_ApiClasses.cpp`. Ranges filter the unnamed builtin collection by namespace. Legacy block helpers retain `pointer&`.
- `Lifecycle.test_range_function_diagnostics` checks all six calls. Generated skew and step bodies qualify nested `ranges::` calls. Without a receiver, `FunctionCall::process()` must skip implicit root member lookup and continue to the builtin collection.
- Closeout adds ChannelPtr, ExternalFunctionMap, ExternalFunction, `ranges::Identity` and Math constants PI, E, SQRT2 and FORTYTWO. `Globals` groups symbolic NumChannels and block, float4, ChannelData, FrameData and HiseEventBuffer; it is not a class or receiver. The standalone editor's channel count is not a target guarantee.
- Windows Debug passed 173 complex cases after `testExternalStructDefinition()` registered its nested span for interpreter lookup by name. That result does not cover new groups.

## A.1 - A:1 - Preserve the PolyData registration prototype

The PolyData prototype is implemented. Under `hi_snex/`, `snex_public/snex_jit_FunctionData.h` retains `TemplateObject::apiMetadata` after `createTemplateObject()` transfers it in `snex_jit/snex_jit_TemplateClassBuilder.cpp`. The flush-left `snex::docs::PolyData` definition is in `snex_docs/snex_docs_ExternalComplexTypeLibrary.cpp`. Registration in `snex_library/snex_jit_ExternalComplexTypeLibrary.cpp` adds type `ElementType` and integer `NumVoices`, then `SET_SNEX_DOCS(this, PolyData)` before `addFunction(Functions::getFunction)`. The factory uses parameter zero's type with `withModifiers(false, true)` and the ASM inliner.

## A.2 - A:2 - Preserve generalized template metadata, validation and shared help

Template generalization is implemented. ModValue and PolyData parity fixtures are in `hi_snex/unit_test/snex_jit_DiagnosticsParserTest.cpp`. Shared editor help is in `hi_snex/snex_components/snex_DebugTools.{h,cpp}`.

## 3.1 - A:3.1 - Array registration coverage

Builtin batch 3 covers `span`, `dyn` and `heap` in `hi_snex/snex_docs/snex_docs_ComplexTypeLibrary.cpp`. Templates bind in `BaseCompiler` and methods through `ComplexType::getFunctionClass()` in `snex_core`, including types without `StructType`. The size default for `dyn::referTo` is commented out in `hi_snex/snex_core/snex_jit_ComplexTypeLibrary.cpp`.

## 3.2 - A:3.2 - Processing type registration coverage

Builtin batch 2 covers ProcessData, ProcessDataDyn, FrameProcessor and OscProcessData in `hi_snex/snex_docs/snex_docs_ExternalComplexTypeLibrary.cpp`. The dynamic fixture writes `numChannels` directly.

## 3.3 - A:3.3 - Index template registration coverage

Builtin batch 6 covers eight index templates in `hi_snex/snex_docs/snex_docs_IndexLibrary.cpp`. Native registrations are in `hi_snex/snex_library/snex_jit_IndexLibrary.cpp`.

## 3.4 - A:3.4 - Cover optional data policies

Shared definitions cover both policies for five resource types. Completion suggests them before `<data>`;
strict diagnostics still require the include. Imported template help stays local to the document snapshot.

## 3.5 - A:3.5 - Cover parameters and containers

`snex_ExternalObjects.cpp` now registers `ParameterLibraryBuilder` and lists `<parameter>` independently
of `<container>`. Seven parameter and two container roots share editor and export definitions. The variadic
`get<Index>()` declaration now uses the integer parameter consumed by its inliner.

## 3.6 - A:3.6 - Cover wrapper templates

Nine wrapper definitions include `core::midi`, which needs `<wrap>` for registration and `<core>` for use.
Fixed callbacks describe mono and stereo, not all higher channel specialisations.

## 3.7 - A:3.7 - Cover FFT wrappers and sample analysis

Four FFT wrappers and `FFTCurrentSample` use `<wrap>`. Six sample analysis entries include the storage
constants, reader and writer branches, pass, processor and reader alias. Dynamic native analysers are not enumerated.

For 3.4-3.7 together, the macOS Debug export contained 73 schemas including `fx.reverb` (39 new entries).
`test_lsp.py` passed 50 tests, `test_stripped.py` passed 3 and the playground passed 175 `snex_complex_tests`.

- accepted: The maintainer reported that the expanded catalogue works great and signed off 3.4-3.7
  together. No separate per-editor results were reported. Native node projection remains with 3.8.

## 3.8 - A:3.8 - Project shared native node records into API documentation

`hi_snex/hi_snex.cpp` adds `fx::reverb` with both API and scriptnode docs plus metadata or graph preprocessing. This demonstrates integration, not full node coverage.

## A.4 - A:4 - Extend compiler-free API collection

`snex::docs::Helpers::createApi()` in `hi_snex/snex_docs/Helpers.cpp` already collects definitions without a compiler.

## A.5 - A:5 - Extend the OpenAPI projection

The working projection uses `hi_tools/hi_tools/ValidatedOpenAPI.h` and `hi_snex/snex_docs/OpenAPI.h`. The preview passed `openapi-spec-validator`.

## A.6 - A:6 - Enforce catalogue completeness with strict export

Dispatch exists in `tools/snex_compiler/Source/Main.cpp`. `snex_ApiExport.cpp` currently rejects `--strict`; only the command and output path are accepted.

## A.7 - A:7 - Review the reference viewer and hand over publication

The maintainer viewed only the original two classes, not the expanded catalogue.
