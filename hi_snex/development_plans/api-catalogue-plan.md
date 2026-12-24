# SNEX API catalogue implementation plan

Status: Always-available built-ins and constants complete. L5 implemented separately from optional library work.
The standalone `--export-api` preview covers 33 catalogue entries, 249 operations, 56 field declarations,
five constants and five aliases. `Globals` groups unqualified symbols and is not a SNEX class.
Completion includes only methods available on the current backend.
Windows Debug: 28 protocol/export tests, 53 diagnostics cases and 3 isolated docs-off checks passed.
The catalogue passed `openapi-spec-validator`. The maintainer checked the original two classes in
an online viewer. Keep OpenAPI as the single interchange format for the future Nuxt site.

The remaining optional libraries and publishing work no longer block L5 in
[the editor protocols handoff](editor-protocols-handoff.md). Coordinate with the maintainer's node
library documentation system before resuming that work.
The goal is to generate `snex_api.json` from the same registrations that supply
completion and hover, without maintaining a separate documentation database.

Follow the [SNEX API documentation guide](../../guidelines/style/snex-api-documentation.md)
for class descriptions, member and method help, and example selection. Review each root class
for usage context during migration, even if its current description passes coverage checks.

## J-C authoring migration

Follow the [Javadoc plan](JAVADOC_PLAN.md) after J-A. Keep fluent declarations as the public interface.
Migrate reviewed prose to marked `@class`, `@method`, `@field` and `@namespace` comments beside the actual
implementation or registration. Attach generated help by public identity during finalization, preferring
exact overloads to shared method help. Explicit fluent fields override extracted help. Keep programmatic
vector metadata, nested warning examples and `snex_docs_NodeLibrary.cpp`'s scriptnode projection intact.

Snapshot `--export-api` and completion/hover before migration. Compare a generic class, overloads and `heap`
before widening coverage. Preserve existing OpenAPI operation IDs, signatures, template defaults, examples,
ordered admonitions, availability and docs-off behaviour. Hizywizard JSON contains prose only; keep the
existing enriched OpenAPI exporter. User-defined SNEX docs follow in J-B. HiseScript is out of scope.

## Design decisions

- Use `ValidatedJSON::MetadataItem` for documentation. Keep `FunctionData` and
  `TypeInfo` authoritative for concrete SNEX signatures.
- Author independent fluent definitions in `snex::docs::ClassName`. Retain generic metadata
  on the registered `TemplateObject`. Only registration and parity checks need compiler types.
  `HISE_INCLUDE_SNEX_API_DOCS` controls migrated documentation, not callable registrations.
- Use ordinary SNEX syntax for generic types: `ElementType&`, `const ElementType&`,
  `FrameProcessor<NumChannels>` and `span<ElementType, Size>`. Template parameter
  names are in scope. Reserve `$` for metadata directives such as `$returnType`
  and `$templateParameters`, not references to template parameters.
- Keep the existing factories, inliners and type resolution. No dummy instances,
  placeholder types, string substitution engine or changes to the SNEX type system.
- Share descriptions, argument names and optional examples. Preserve the existing
  Markdown formatting. Specify native type spellings for standalone export and compare
  them with actual compiler signatures in parity tests.
- Keep catalogue collection separate from OpenAPI formatting. Target OpenAPI 3.0.3
  with `x-snex-*` extensions for information that has no standard representation.

## Data flow

| Registration | Completion and hover | Catalogue |
| --- | --- | --- |
| Concrete classes and functions | Concrete signatures and attached documentation | Fluent class definition |
| Templates | Factory builds concrete `FunctionData`; attach the registered documentation | Same fluent definition, with symbolic types |

For example, the catalogue shows `ElementType& get()`. Completion shows `float& get()`
for `PolyData<float, 16>` and `double& get()` for `PolyData<double, 8>`. The three
views share one description. Instantiating either type must not change the generic tree.

## Phase 1 - PolyData prototype

Prove the registration-to-Zed path before migrating other templates or writing the exporter.

### 1.1 Retain metadata at registration

- [x] Add `ValidatedJSON::MetadataItem::Ptr apiMetadata` to `TemplateObject` in
  `hi_snex/snex_public/snex_jit_FunctionData.h`.
- [x] In `hi_snex/snex_jit/snex_jit_TemplateClassBuilder.{h,cpp}`, accumulate class,
  template parameter and method metadata alongside the existing registrations.
- [x] Transfer the tree in `createTemplateObject()`. Verify it remains accessible via
  `NamespaceHandler::getTemplateClassTypes()` after the builder goes out of scope.

### 1.2 Add registration overloads

- [x] Use `setApiMetadata()` for migrated classes. Leave callable registration independent.
- [x] Use fluent `Class` and `Method` values to build fresh ValidatedJSON trees.
  Non-void methods emit `$returnType` first. Void methods omit it.

### 1.3 Migrate PolyData only

Author the complete PolyData help block in `namespace snex::docs::PolyData` in
`hi_snex/snex_docs/snex_docs_ExternalComplexTypeLibrary.cpp`. Keep the namespace contents
flush left. The matching `snex_library/snex_jit_ExternalComplexTypeLibrary.cpp` references
those definitions rather than repeating the prose:

```cpp
addTypeTemplateParameter("ElementType");
addIntTemplateParameter("NumVoices");
SET_SNEX_DOCS(this, PolyData);
// ...
addFunction(Functions::getFunction);
```

- [x] Migrate all public PolyData methods. Preserve their order, overloads and behaviour.
- [x] Leave the factory responsible for the actual signature and implementation. For example:

```cpp
static FunctionData getFunction(StructType* st)
{
	FunctionData f;
	f.id = st->id.getChildId("get");
	f.returnType = st->getTemplateInstanceParameters()[0].type.withModifiers(false, true);
	f.inliner = Inliner::createAsmInliner({}, getInliner);
	return f;
}
```

### 1.4 Attach documentation during instantiation

- [x] After a factory returns a valid function, apply its registered metadata using the
  existing `FunctionData` validation path. Preserve the convention that a factory can
  return an invalid ID to skip a method.
- [x] Check the public method name, argument count, valid and unique argument names,
  descriptions and void/non-void return contract. Preserve qualified default argument bindings.
- [x] Keep the concrete types supplied by the factory. Do not evaluate symbolic SNEX
  types as JSON values or mutate the shared metadata when attaching documentation.
- [x] Invalid metadata must not remove a callable method or partially rename its arguments.

### 1.5 Display template parameters in shared autocomplete

- [x] Extend the shared template token in `hi_snex/snex_components/snex_DebugTools.{h,cpp}`.
  Show the class description followed by a bullet for each documented template parameter.
  Preserve existing fallbacks for unmigrated types. Do not add a separate CLI formatter.
- [x] Confirm method popups still use concrete signatures and the established parameter,
  return and optional example formatting.

### 1.6 Verify and stop

- [x] In `hi_snex/unit_test/snex_jit_DiagnosticsParserTest.cpp`, inspect the registered
  generic metadata before creating a PolyData instance. Check both concrete instantiations,
  retained `ElementType&`, independent signatures and invalid metadata handling.
- [x] In `tools/snex_compiler/test_lsp.py`, verify the template popup and both concrete
  `get()` signatures and descriptions. Keep the existing documentation checks passing.
- [x] Run the focused Debug workflows from the repository root:

```sh
python tools/snex_compiler/buildandtest.py --build-only
python -B tools/snex_compiler/test_lsp.py -v
python tools/snex_playground/buildandtest.py --test:snex_diagnostics
python tools/snex_compiler/buildandtest.py --test:Timeline
python tools/snex_compiler/buildandtest.py --test:IdentityPlayer --backend:jit --optimizations:O3
```

The Debug build script refreshes the installed Zed SNEX extension's private server copy.
Restart the language server before checking the popup. Request completion on `PolyData`
first, then after each receiver's dot, one at a time:

```cpp
PolyData<float, 16> values;
PolyData<double, 8> preciseValues;

void test()
{
	values.get();
	preciseValues.get();
}
```

Expected: `PolyData` explains both template parameters. `get()` shows `float&` and
`double&` respectively, both with "Accesses the current voice." and the same return help.

**Prototype review complete.**

## Phase 2 - Generalise template metadata

### Registration audit and acceptance cases

Paths below are relative to `hi_snex/`. These are design cases, not migrated declarations.

| Capability | Existing registration | Required behaviour |
| --- | --- | --- |
| Argument default | `snex_core/snex_jit_ComplexTypeLibrary.cpp`: `dyn::referTo(other, size, offset = 0)` | Only offset is optional. The old size default is commented out. |
| All arguments optional | `snex_library/snex_jit_SampleAnalysisLibrary.cpp`: writer `flushElements(count = 1)` | Export an optional request body and a typed integer default. |
| Template default | `snex_library/snex_jit_IndexLibrary.cpp`: `UpperLimit, CheckOnAssign = 0` | Zero is a supplied default, not absence. Only the relevant index variants declare it. |
| Type packs | `snex_library/snex_jit_ContainerTypeLibrary.cpp`: `ParameterClass, ProcessorTypes...`; sample analysis `processor<Analysers...>` | Preserve order and distinguish a pack from a single type, including a pack alone. |
| Method templates | Container `getParameter<Index>()`, `setParameter<P>()`; `snex_jit_ExternalComplexTypeLibrary.cpp`: `ProcessData::as<T>()` | Cover integer and type parameters. The latter is registered via `addTemplateFunction`, not just the struct method list. Use `auto&` for computed references. |
| Overloads | `snex_library/snex_jit_ApiClasses.cpp`: float and double `Math.sin` | Same name and arity. Match by qualified owner, name, template shape and ordered argument types. Validate return separately. |
| Conditional methods | `snex_library/snex_jit_SampleAnalysisLibrary.cpp`: `addMethods` branches on writer and segmented | Document availability and test each public surface separately, not against the union. |

Fluent additions (see the authoring guide for usage):

```cpp
.withArgument("int", "count", "Number of elements written.", 1)
.withIntTemplateParameter("CheckOnAssign", "Check bounds on assignment.", 0)
.withVariadicTypeTemplateParameter("ProcessorTypes", "Nodes in processing order.")
.withInclude("wrap")
```

- Reuse `MetadataItem::optional` and `defaultValue` for literal defaults. Keep the compiler's
  default expression and qualified argument identity untouched. `hasDefaultParameter()` can
  verify presence, not the value of an arbitrary expression. Do not execute it for parity.
- Share parameter authoring between `Class` and `Method`. Keep `$returnType` first for non-void
  methods. Exclude `$templateParameters` from positional validation, completion argument bullets,
  signatures and OpenAPI request bodies. Keep SNEX-specific directives out of the generic exporter
  through an adapter hook. Preserve type spelling and pack information in template extensions.
- Keep unique paths unchanged. For overload sets, derive deterministic operation IDs and path
  suffixes from the declaration, not registration order or argument names. Reject collisions.
  `StructType::setApiMetadata()` compares ordered inputs, defaults and template declarations.
  Reject ambiguous dependent matches rather than reimplementing template resolution. Verify
  dependent types against actual concrete signatures in parity tests.
- `snex_library/snex_ExternalObjects.cpp`: built-ins and index are unconditional. The include
  list is `math`, `core`, `fx`, `data`, `container`, `wrap`, `sample_analysis`. Do not infer the
  include from the namespace or file: FFT wrappers use `wrap`, whereas `Math` is not `math`.
  Keep qualified symbol identity separate from include metadata. `ParameterLibraryBuilder`
  has an implementation but no construction site found in this tree. Verify reachability
  before publishing `parameter::` entries; do not invent `#include <parameter>`.
- [x] Compare fresh catalogue metadata against public registrations for ModValue and
  PolyData<float, 16> and PolyData<double, 8>. Check template names, kinds and order, field and
  method signatures, and negative cases for missing, duplicate and mistyped declarations.
  Argument names reflect live documentation binding; native types come from the compiler.
- [ ] Extend parity checks to other registration paths as they are migrated.
- [x] `python -B tools/snex_compiler/test_stripped.py` builds a separate Debug CLI without
  the migrated definitions, template metadata slot or exporter. It checks visibility, calls,
  defaults and sample prose without deploying to Zed. Timeline and IdentityPlayer JIT O3 also
  passed on the stripped Windows binary. This does not strip legacy inline documentation.

### Implementation checklist

- [x] Support literal argument defaults and integer template defaults in metadata, live help and
  OpenAPI. `snex_docs/OpenAPI.h` is shared by the CLI and diagnostics tests only. Test zero against
  `index::wrapped`, default binding protection, mixed argument lists and optional request bodies.
- [x] Share parameter authoring for classes and methods, including variadic packs and defaults.
- [x] Use `Helpers::classHelp()` for concrete and template examples, include and parameter help.
- [x] `Class::withMember()` and `Class::withMethod()` are independent of compiler factories.
  Use `TemplateObject::setApiMetadata()` for direct registrations and `Method::toMetadata()`
  for individual method factories. Keep implementation-only entries out of the catalogue.
- [x] Exercise reversed registration order, ambiguous signatures, conditional availability,
  namespaced components and template declarations with test-only fixtures.
- [x] Use `withAvailability()` for conditional method prose, not an expression language.

## Phase 3 - Migrate the remaining API

- [x] Batch 1: PrepareSpecs, HiseEvent, sfloat, sdouble and DataReadLock. No visibility changes.
  Shared ramp prose retains precision-specific types. Constructor usage belongs on DataReadLock;
  its only public operation is `isLocked()`. Native function-map, lock parity, ramp1 and
  sdouble_milliseconds checks passed. Popup examples are checked by strict diagnostics only.
- [x] Batch 2: ProcessData, ProcessDataDyn, FrameProcessor and OscProcessData. Compare fixed
  layouts for two and four channels, resolving aliases such as `float4` only for parity tests.
  `as<T>()` is declared independently of concrete specialisations. Cover both cast directions,
  iteration, last-frame write-back and dynamic channel count. No access changes: the dynamic
  cast fixture writes `numChannels` directly. `shouldReset` is reserved, not a reset notification.
- [x] Batch 3: span, dyn and heap. Array methods bind to `FunctionClass` without a `StructType`.
  `toSimd()` is not available in SNEX. Check `referTo`'s required size and optional offset,
  and verify the heap resize warnings against native safety flags. The example uses `setSize()`
  in `prepare()` and reuses the allocation with `copyFrom()` for each channel. Heap element help
  covers recursive storage restrictions, constructors, destructors and zero-only member defaults.
- [x] Batch 4: ExternalData, MonoSample, StereoSample and FFTInfo. Separate single-file and XYZ
  lookup semantics, borrowed audio lifetime, round-robin selection and actual FFT window timing.
  The sample data field uses the underlying `span<block, 2>` spelling for the `ChannelData` alias.
  The separate `data::external` and `data::embedded` templates remain pending.
- [x] Batch 5a: 19 VectorMath methods. `withVectorMath<Op>()` generates backend-tagged hints from
  `isImplemented()` for export and filters them using `resolveBackend()` for completion. Never infer
  selection from `isAvailable()`. Scalar operations have no live hint.
- [x] Batch 5b: all 121 Math signatures and six qualified ranges functions. Bind Math after all
  registrations and filter the unnamed built-in collection by namespace for `ranges::`. Check complete
  signature lists against native registrations and live completion. The older pointer-based block
  helpers keep their native `pointer&` spelling. Math constants and the distinct `ranges::Identity`
  struct are not part of this function batch.
- `Lifecycle.test_range_function_diagnostics` checks all six calls through strict diagnostics. Generated
  skew and step bodies qualify nested `ranges::` calls. `FunctionCall::process()` must skip implicit
  member lookup for the root class (no receiver) and continue to the built-in function collection.
- [x] Batch 6: all eight index templates. Compare fixed and dynamic bounds, default CheckOnAssign,
  both precisions, loop fields and interpolation against concrete completion. `start` and `length`
  are required on `index::looped`, conditional on `index::normalised` and `index::unscaled`, and
  absent on interpolators. The catalogue counts conditional fields once per declaring template.
  Preserve public `assignInternal`, `getFrom` and `setLoopRange`; prefer assignment and subscripting
  in examples. Unsafe indices do not become checked when UpperLimit is zero.
- [x] Built-in closeout: ChannelPtr, ExternalFunctionMap, ExternalFunction and ranges::Identity.
  Math exposes PI, E, SQRT2 and FORTYTWO. Globals contains the context-dependent NumChannels and
  aliases block, float4, ChannelData, FrameData and HiseEventBuffer. Compare constants with native
  registrations and the global aliases with two different channel counts. Completion inventory tests
  exclude `data::` policies: these templates are suggested without the include but strict compilation
  requires `#include <data>`. Defer those with the optional libraries, not the editor work.

Migrate and test each group independently. Include public members, parameter descriptions,
constraints and defaults. Use `auto` or `auto&` with explanatory text for genuinely
computed types rather than reproducing compiler inference.

- [x] 3.1 `span`, `dyn`, `heap`
- [x] 3.2 `ProcessData`, `FrameProcessor`
- [x] 3.3 Index types
- [ ] 3.4 External data templates
- [ ] 3.5 Parameter and container templates
- [ ] 3.6 Wrapper templates
- [ ] 3.7 FFT wrappers and sample analysis templates
- [ ] 3.8 Native library node templates
- [ ] Add automated coverage checks and run the broader playground suite:
  `python tools/snex_playground/buildandtest.py --test:snex_complex_tests`.

**Review gate: inspect representative completions in Zed and the embedded editor.**

## Phase 4 - Collect the public API

- [x] Build the two-class collector in `snex::docs::Helpers::createApi()` independently
  of compiler registration and formatting. No compiler or template instantiation during export.
- [ ] Expand to all libraries. Use `NamespaceHandler::getComplexTypeList()` and
  `getTemplateClassTypes()` in bidirectional parity tests only.
- [ ] Include namespaces, Math and range functions, public members, method overloads,
  template parameters, defaults, required includes, descriptions and examples.
- [ ] Exclude private and implementation-only symbols, duplicate template instances and
  compiler helpers. Preserve stable, qualified identities across libraries and overloads.

## Phase 5 - Generic ValidatedJSON OpenAPI exporter

- [x] `hi_tools/hi_tools/ValidatedOpenAPI.h` builds a JUCE `var` tree without SNEX dependencies.
- [x] Export ordered `MetadataItem::admonitions` as `x-admonitions`. Each entry has `type`
  (`warning` or `hint`), `description` and optional `title`, `example` and `badExample`. Keep notes
  out of schema children, validation and native signature matching.
  Only the CLI serializes with `juce::JSON`. Keep nlohmann confined to the LSP adapter.
- [ ] Extend the preview to cover recursive schemas, properties, arrays, enums, optional and required arguments,
  defaults, descriptions, examples, references, operations and responses.
- [x] Map classes to tags and component schemas, members to properties and methods to
  documentation-only operations. Only overloaded names gain a stable input-based suffix.
- [x] Keep `x-snex-signature`, `x-snex-type`, `x-snex-template-parameters`, `x-snex-availability`
  and `x-snex-include`. Qualified component keys use dots; `x-snex-name` retains the SNEX name.
- [x] Preserve the original type spelling even where there is no equivalent JSON type.
  Keep normal ValidatedJSON evaluation behaviour unchanged.

## Phase 6 - CLI export and validation

```sh
snex_compiler --export-api snex_api.json
snex_compiler --export-api snex_api.json --strict
```

- [ ] Add CLI dispatch, help and regression tests without changing existing commands or exit codes.
- [ ] Generate deterministic output and compare two exports. Verify overload identities,
  schema references, example preservation and generic signatures.
- [ ] In strict mode, report undocumented public types, template parameters, members,
  methods and arguments; placeholder names; invalid return metadata; duplicate signatures;
  and broken references. Include the offending symbol and return a nonzero exit code.
- [ ] Validate standalone code examples without executing them. Keep export independent
  of a running HISE instance, editor, workspace project or fixture scripts.

## Phase 7 - Viewer verification

- [x] Online viewer smoke test complete. Defer custom Nuxt rendering to publication.
  These operations are not HTTP endpoints; disable interactive execution where supported.
- [ ] Inspect navigation, search, overload grouping, template signatures, members,
  cross-references, include requirements and code examples. Adjust the mapping based on
  what the viewers actually display.

**Review gate: maintainer checks the rendered catalogue.**

## Phase 8 - Return to L5

Hover, go-to-definition and document symbols now use shared language intelligence. See the editor
protocols handoff for the outstanding Zed acceptance gate.
Verify in Zed and complete the remaining Milestone 1 checks in the editor protocols handoff.
Stop for review before starting DAP.
