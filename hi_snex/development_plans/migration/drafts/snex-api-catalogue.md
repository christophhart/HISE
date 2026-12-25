# snex-api-catalogue - SNEX API reference and editor help

North Star: Give editors, websites and tools such as MCP servers one complete, accurate SNEX API reference.

Provide a fully documented API for SNEX for both external & internal code editors as well as other downstream consumers (website docs, MCP server, etc).

This project owns registration coverage, validation, OpenAPI projection and publication handover. Retain
A:1-8 from the API plan, not roadmap A (scriptnode metadata) or production A (MIR instance isolation).
Start by comparing optional registrations with the working preview. Do not restart the two-class prototype.

## What the preview proves

`snex_compiler --export-api snex_api.json` replaces the destination without a running editor, HISE, project
or fixture scripts. The reported builtin snapshot had 33 entries, 249 operations, 56 field declarations,
five constants and five aliases. Counts depend on configuration. `hi_snex/hi_snex.cpp` adds `fx::reverb`
with both API and scriptnode docs plus metadata or graph preprocessing. This is not full node coverage.

Windows Debug reports 28 protocol/export passes, 53 diagnostics cases and three isolated docs-off checks.
`openapi-spec-validator` passed; the maintainer viewed only the original two classes. Under
`tools/snex_compiler/`, `test_lsp.py` compares two exports byte for byte, checks signatures, examples and
selected receivers, and submits examples for diagnostics without execution. `test_stripped.py` checks a
separate binary for command rejection, selected strings, calls, defaults and visibility, not all legacy prose.
`HISE_INCLUDE_SNEX_API_DOCS=0` removes migrated docs and export, never callable registrations.
`HISE_INCLUDE_SCRIPTNODE_DOCS` controls node prose separately from structural facts.

`test_lsp.py:741-846` includes selected wrapper completions and expects base schemas plus `fx.reverb` in
that configuration. `test_builtin_documentation_coverage` checks wire signatures and sends fenced examples
through strict diagnostics, not every host library or instantiation. The stripped Debug CLI omits migrated
definitions, the template metadata slot and exporter without deploying to Zed. Timeline and IdentityPlayer
(JIT O3) also passed on that Windows binary. These are historical results, not release acceptance.

## A:1-2 - preserve the registration contract

The PolyData prototype and template generalization are implemented. Keep these cases as regression criteria.
Paths here are under `hi_snex/` unless qualified otherwise.

- `snex_public/snex_jit_FunctionData.h` retains `TemplateObject::apiMetadata` after the builder in
  `snex_jit/snex_jit_TemplateClassBuilder.cpp` transfers it in `createTemplateObject()`. Fluent `Class`
  and `Method` definitions in `snex::docs` produce fresh `ValidatedJSON::MetadataItem` trees. See
  `snex_docs/snex_docs_ExternalComplexTypeLibrary.cpp` (flush-left `snex::docs::PolyData`). In
  `snex_library/snex_jit_ExternalComplexTypeLibrary.cpp`, register type `ElementType` and integer `NumVoices`,
  then `SET_SNEX_DOCS(this, PolyData)` before `addFunction(Functions::getFunction)`. Preserve order and
  overloads. The factory uses parameter zero's type with `withModifiers(false, true)` and the ASM inliner.
  Share one definition across export and editor via `Class::withMember()` and `Class::withMethod()`;
  use `TemplateObject::setApiMetadata()` for direct registrations and `Method::toMetadata()` for factories.
- `FunctionData` and `TypeInfo` describe actual SNEX wrappers, not underlying C++ methods. Keep factories,
  inliners, skipped invalid IDs and qualified default bindings. `FunctionData::setDocumentation()` validates
  names, arity, descriptions and returns without evaluating JSON. Bad metadata must neither hide a callable
  nor partially rename arguments. Omit implicit object pointers. Put `$returnType` first unless void; omit
  it for void. Use `withReturnType()` accordingly. Check the public name and valid, unique argument names.
  For existing functions, `f.document(summary, { { "$returnType", result }, { "argument", description } },
  example)` uses the same validator. Match defaulted names exactly: bindings are keyed by symbol identity.
  Keep `$templateParameters` out of positional checks, ordinary signature arguments, bullets and request bodies.
  Share template parameter authoring between `Class` and `Method`.
- Keep symbolic SNEX types, not `$` substitutions, dummy instances or a new type system. The catalogue keeps
  `ElementType& get()` while `PolyData<float, 16>` and `PolyData<double, 8>` show `float&` and `double&`.
  Both say "Accesses the current voice." Show both template parameters in shared `snex_DebugTools.cpp` help.
  Neither instantiation may mutate the generic tree. Preserve `const ElementType&`, `FrameProcessor<NumChannels>`
  and `span<ElementType, Size>` literally. Use explained `auto` or `auto&` for genuinely computed types.
- Match qualified owner, name, template shape and ordered inputs, not arity alone (`Math.sin`). Validate
  returns separately. Reject ambiguity, duplicates and mistyped declarations even after registration reversal.
  Compare defaults without executing expressions. Preserve zero in `CheckOnAssign = 0`, ordered type packs
  and method templates such as `ProcessData::as<T>()`. `flushElements(count = 1)` needs an optional body
  and typed integer default. Check each conditional surface independently, not against their union.
  `StructType::setApiMetadata()` checks ordered inputs, defaults and template declarations. Reject ambiguous
  dependent matches; verify concrete signatures rather than duplicating inference. Use `MetadataItem::optional`
  and `defaultValue` for literals; `hasDefaultParameter()` proves presence only. Test mixed lists and protect
  compiler default expressions. Keep `withAvailability()` descriptive, not executable.
- Extend ModValue and PolyData parity in `unit_test/snex_jit_DiagnosticsParserTest.cpp` to each new path.
  Compare both ways via `NamespaceHandler::getComplexTypeList()` and `getTemplateClassTypes()` in checks
  only. Compare native types as well as documentation-bound names, fields and template names, kinds and order.
  Inspect the registered tree after builder destruction but before instantiation; compare fresh definitions
  against both concrete instances. Include missing declarations, namespaced components and conditional fixtures.

### Shared help and replay fixtures

Use `Helpers::classHelp()` for examples, includes and parameter help. In `snex_components/snex_DebugTools.{h,cpp}`
show the class summary then one bullet per documented template parameter. Prefer registered summaries to
C++ generated help; retain unmigrated fallbacks. Use shared `formatCompletionMarkdown()` for Math, ranges and
resolved members, not a CLI formatter. Keep argument and return formatting. `getDocumentation(true)` includes
examples (check `ModValue::getChangedValue` in `handleModulation`); compact `getDocumentation()` omits them.

Historical Debug replay from the repository root:

```sh
python tools/snex_compiler/buildandtest.py --build-only
python -B tools/snex_compiler/test_lsp.py -v
python tools/snex_playground/buildandtest.py --test:snex_diagnostics
python tools/snex_compiler/buildandtest.py --test:Timeline
python tools/snex_compiler/buildandtest.py --test:IdentityPlayer --backend:jit --optimizations:O3
python -B tools/snex_compiler/test_stripped.py
```

The Debug build refreshes the installed Zed extension's private server. Restart the language server; request
completion on `PolyData` first, then each dot separately. Check the signatures above and identical return help.

```cpp
PolyData<float, 16> values;
PolyData<double, 8> preciseValues;

void test()
{
	values.get();
	preciseValues.get();
}
```

## A:3 - builtin history and the next coverage review

Batches 1-6 and closeout include 3.1 arrays, 3.2 processing types and 3.3 indices. Preserve their distinctions:

Find definitions in `snex_docs/snex_docs_*.cpp`: `ExternalObjects` for PrepareSpecs and batch 4,
`ExternalComplexTypeLibrary` for the other external types, `ComplexTypeLibrary` for arrays, `ApiClasses`
for maths and `IndexLibrary` for indices. Keep public visibility unchanged.

1. PrepareSpecs, HiseEvent, sfloat, sdouble and DataReadLock. Put construction on the lock class; expose only
   `isLocked()` as a method. Share ramp prose but not precision-specific types. Native function-map, lock parity,
   `ramp1` and `sdouble_milliseconds` checks passed.
2. ProcessData, ProcessDataDyn, FrameProcessor and OscProcessData. Check two and four channels, casts both
   ways, iteration, dynamic channel count and last-frame write-back. The dynamic fixture writes `numChannels`
   directly. Resolve `float4` only for layout parity. Expose `as<T>()` before first use via shared diagnostics:
   look for `addTemplateFunction` in the external complex library, not just specialised struct methods.
   `shouldReset` is reserved, not a notification.
3. `span`, `dyn` and `heap` bind through `FunctionClass` even without `StructType`. `dyn::referTo` requires
   size; only offset defaults to zero (size default commented out in `snex_core/snex_jit_ComplexTypeLibrary.cpp`).
   Bind templates in `BaseCompiler`, methods via `ComplexType::getFunctionClass()` in `snex_core`. No SNEX
   `toSimd()`. Check native safety flags: only `heap::setSize()` and `heap::makeCopyOf()` are realtime-unsafe
   here. Use `setSize()` in `prepare()` and reuse via `copyFrom()` per channel. Explain recursive storage
   restrictions, constructors, destructors and zero-only member defaults.
4. ExternalData, MonoSample, StereoSample and FFTInfo: preserve borrowed lifetime, XYZ vs single-file lookup,
   round-robin and actual window timing. Spell sample `ChannelData` as `span<block, 2>`. This does not cover
   the `data::` policies.
5. 5a: 19 VectorMath methods export all `isImplemented()` hints; completion uses `resolveBackend()`, not
   `isAvailable()`. Generate via `withVectorMath<Op>()`; no scalar hint. 5b: compare all 121 Math signatures
   and six qualified `ranges::` calls across native registration, completion and export, not just labels.
   Bind Math after all registrations in `snex_library/snex_jit_ApiClasses.cpp`. Filter the unnamed builtin
   collection by namespace for ranges. Keep `pointer&` for legacy block helpers.
   `Lifecycle.test_range_function_diagnostics` checks all six calls. Qualify nested `ranges::` calls in generated
   skew and step bodies. Without a receiver, `FunctionCall::process()` must skip implicit root member lookup
   and continue to the builtin collection.
6. Eight index templates: loop fields required on `looped`, conditional on `normalised` and `unscaled`,
   absent on interpolators. Count `start` and `length` once per declaring template; check concrete completion
   for fixed and dynamic bounds, both precisions, loop fields and interpolation. In `snex_library/` see
   `snex_jit_IndexLibrary.cpp`: test zero against `index::wrapped`, not a blanket default on every variant.
   Zero UpperLimit does not make unsafe indices checked. Keep public `assignInternal`, `getFrom` and
   `setLoopRange`; prefer assignment and subscripting in examples.

Closeout adds ChannelPtr, ExternalFunctionMap, ExternalFunction, `ranges::Identity` and Math constants PI, E,
SQRT2 and FORTYTWO. `Globals` groups symbolic NumChannels and block, float4, ChannelData, FrameData and
HiseEventBuffer. It is not a class or receiver. Compare constants with native registrations and aliases at two
channel counts. The standalone editor's channel count is not a target guarantee.

Coordinate with the maintainer and `snex-scriptnode-metadata` before extending node docs. Audit actual
reachability in `snex_library/snex_ExternalObjects.cpp`, not namespaces or suggestions. Builtins and index are
unconditional. Include list: `math`, `core`, `fx`, `data`, `container`, `wrap`, `sample_analysis`. Keep
`.withInclude("wrap")` separate from qualified identity. Migrate independently (files under `snex_library/`):

- **3.4** `data::external` and `data::embedded`: strict compilation needs `<data>` even if suggested without it.
- **3.5** Parameters and containers: find a construction site for `ParameterLibraryBuilder` before publishing
  `parameter::`; do not invent `<parameter>`. Check `ParameterClass, ProcessorTypes...` and `getParameter<Index>()`.
  See `snex_jit_ContainerTypeLibrary.cpp` for integer method templates including `setParameter<P>()`; check
  parameter connections and distinguish one type from a variadic pack (`withVariadicTypeTemplateParameter`).
- **3.6** Wrapper templates: check controls and callback prototypes.
- **3.7** FFT wrappers use `<wrap>`; check `snex_jit_SampleAnalysisLibrary.cpp` for `<sample_analysis>`.
  Exercise `addMethods` writer and segmented branches separately, including readers, writer `flushElements`
  and the pack alone in `processor<Analysers...>`.
- **3.8** Native nodes: consume shared records, not another fact table.

Automate coverage per group, including public members, parameter descriptions, constraints and defaults.
Review every root for usage context and examples against the authoring guide even when checks pass. Repeat
`python tools/snex_playground/buildandtest.py --test:snex_complex_tests`. Windows Debug passed 173 cases
once `testExternalStructDefinition()` registered its nested span for interpreter lookup by name. That does
not cover new groups. Maintainer review: expanded completions in Zed and shared popups in the embedded editor.

## A:4-6 - extend the exporter, then enforce completeness

**4.** `snex::docs::Helpers::createApi()` in `hi_snex/snex_docs/Helpers.cpp` already collects definitions
without a compiler. Extend public coverage, including namespaces, includes, defaults and availability. Exclude
private helpers, compiler-only operators, lifecycle hooks and duplicate instances. Keep `Math` distinct from
the `math` include. Macros use preprocessor descriptions; user symbols and runtime-injected callables are not
native registrations. Never instantiate templates for export.

**5.** `hi_tools/hi_tools/ValidatedOpenAPI.h` builds a generic JUCE `var`; keep SNEX adaptation in
`hi_snex/snex_docs/OpenAPI.h` (CLI and diagnostics tests only) and serialization in the CLI via `juce::JSON`.
Keep nlohmann in the LSP adapter. Preserve normal JSON evaluation; handle SNEX directives via adapter hooks.
Extend recursive schemas, properties, arrays, enums, required and optional inputs, defaults, descriptions,
examples, references and responses. Map classes to tags and components, members to properties and methods to
documentation operations. Leave unique paths intact. Derive overloaded path suffixes and operation IDs from
input declarations, never argument names or registration order; reject collisions. Keep dotted component keys,
`x-snex-name`, `x-snex-signature`, `x-snex-type`, `x-snex-template-parameters`, `x-snex-include`,
`x-snex-availability`, `x-snex-constants` and `x-snex-aliases`. Preserve ordered `x-admonitions` warnings and
hints with `type`, `description`, optional `title`, backend, `example` and `badExample` (code to avoid).
Keep `MetadataItem::admonitions` out of schema children, validation and native matching. Retain original type
spellings even without JSON equivalents, including pack information in template extensions.

**6.** Dispatch exists in `tools/snex_compiler/Source/Main.cpp`; `snex_ApiExport.cpp` rejects `--strict` today.
Only command plus output path is accepted. Add help and regression tests for the intended invocation
`snex_compiler --export-api snex_api.json --strict` without changing existing commands or exit codes.
Name offending symbols and fail nonzero for missing public type, template parameter, member, method or
argument help, placeholder names, invalid returns, duplicate signatures and broken references.
Validate standalone examples without execution.
Repeat deterministic export, reference, signature and example comparisons. Parser strictness is not this mode.

## A:7-8 and the J-C handover

**7.** Review navigation, search, overload grouping, templates, members, links, imports and examples with the
maintainer before publication. Hand the future Nuxt site one OpenAPI 3.0.3 interchange, not HTTP endpoints;
disable interactive requests where supported. Adjust the mapping to actual viewer results; defer custom Nuxt
rendering to publication. Structural scriptnode catalogue v3 supersedes v2 and is a different format.
**8.** L5 is implemented. Route live acceptance to `snex-external-editor` G1 once. Neither publishing nor
optional coverage gates LSP. This project does not authorize DAP.

After roadmap R and J-A, `snex-javadoc` owns J-C extraction and binding. Keep the fluent interface; bind
reviewed `@class`, `@method`, `@field` and `@namespace` prose beside implementations or registrations by
public identity at finalization. Supply before/after export and completion/hover snapshots for a generic
class, overloads and heap before widening migration. Preserve operation IDs, template defaults, signatures,
examples, ordered admonitions, availability and docs-off behavior. Prefer exact overload
help over shared prose and explicit fluent overrides over generated fields. Keep vector generation, nested
warnings and `snex_docs_NodeLibrary.cpp` projection. Hizywizard JSON carries prose only. Avoid duplicate
authoring; live user help belongs to J-B. No HiseScript migration or bulk C5 ownership here.

## Future document relationships

- `maintains` [tools/snex_compiler/README.md](../../../../tools/snex_compiler/README.md): API export section.
- `maintains` [guidelines/style/snex-api-documentation.md](../../../../guidelines/style/snex-api-documentation.md)
  jointly with J for authoring and review.
- `references` [guidelines/snex/graph-pipeline.md](../../../../guidelines/snex/graph-pipeline.md) for node facts.
- `references` [guidelines/development/snex-heap.md](../../../../guidelines/development/snex-heap.md) for safety.

Sources: [A](../../migration_payload/api-catalogue-plan.md), [J](../../migration_payload/JAVADOC_PLAN.md),
[native API handoff](../../migration_payload/editor-protocols-handoff.md#native-api-documentation),
[inventory](../INVENTORY.md), [Q5](../CLAIM_RESEARCH.md), [landscape](../ARCHITECTURE.md), [roadmap](snex.md).
