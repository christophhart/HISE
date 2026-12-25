# Outstanding work - snex-api-catalogue

### Initialization review

- The source groups A:1-2 under one implementation report rather than assigning separate detailed boundaries. The prototype and template generalization are represented separately in source order. Colon-form A labels are retained in titles because they are not valid identity strings.
- A:3 names 3.1-3.8 independently but does not assign separate roadmap IDs to builtin batches 1, 4, 5 or closeout. Their history and remaining cross-batch comparisons are retained without creating additional milestones.

### Outstanding notes

- A:3 builtin review also calls for comparing all 121 Math signatures and six qualified `ranges::` calls across native registration, completion and export, not just labels. Compare constants with native registrations and aliases at two channel counts.
- A:8 is an external acceptance handover, not another local LSP implementation. L5 is reported implemented. Route live acceptance once to `snex-external-editor` G1 via the [native API handoff](../../../hi_snex/development_plans/migration_payload/editor-protocols-handoff.md#native-api-documentation).
- After [roadmap](../../../hi_snex/development_plans/migration/drafts/snex.md) R and J-A, `snex-javadoc` owns J-C extraction and binding under [J](../../../hi_snex/development_plans/migration_payload/JAVADOC_PLAN.md). Keep the fluent interface. Bind reviewed `@class`, `@method`, `@field` and `@namespace` prose beside implementations or registrations by public identity at finalization. Supply before/after export and completion/hover snapshots for a generic class, overloads and heap before widening migration.
- J-C compatibility includes operation IDs, template defaults, signatures, examples, ordered admonitions, availability and docs-off behavior. Prefer exact overload help over shared prose and explicit fluent overrides over generated fields. Retain vector generation, nested warnings and `snex_docs_NodeLibrary.cpp` projection. Hizywizard JSON carries prose only. Avoid duplicate authoring; live user help belongs to J-B.

## A.1 - A:1 - Preserve the PolyData registration prototype

- Retain the prototype as a regression fixture rather than restarting the two-class implementation.
- Recheck registered metadata lifetime, concrete signatures and shared editor help as registration coverage expands.

### Acceptance

- Inspect the registered tree after builder destruction and before instantiation. Compare fresh definitions with both concrete instances; neither may mutate the generic tree.
- The catalogue shows `ElementType& get()`. `PolyData<float, 16>` and `PolyData<double, 8>` show `float&` and `double&` respectively, both with "Accesses the current voice." Show both template parameters in shared help.
- After the Debug build refreshes the installed Zed extension's private server, restart the language server. Request completion on `PolyData` first, then each dot separately in `PolyData<float, 16> values; PolyData<double, 8> preciseValues; void test() { values.get(); preciseValues.get(); }`. Check signatures and identical return help.

## A.2 - A:2 - Preserve generalized template metadata, validation and shared help

- Extend parity checks to each new registration path. Compare both ways through `NamespaceHandler::getComplexTypeList()` and `getTemplateClassTypes()` in checks only.
- Verify native types as well as documentation-bound names, fields and template parameter names, kinds and order. Include missing declarations, namespaced components and conditional fixtures.
- Retain shared help and validation regression coverage as the catalogue grows.

### Acceptance

- Reject ambiguous, duplicate and mistyped declarations even after registration reversal. Exercise same-arity overloads such as `Math.sin`, dependent matches and independently configured conditional surfaces.
- Check mixed default lists, exact defaulted names, zero in `CheckOnAssign = 0`, ordered type packs, `ProcessData::as<T>()` and protected compiler default expressions. `flushElements(count = 1)` needs an optional body and typed integer default.
- Bad metadata must not hide a callable or partially rename its arguments. Verify concrete signatures rather than duplicating inference.
- Preserve literal `const ElementType&`, `FrameProcessor<NumChannels>` and `span<ElementType, Size>` spellings.
- Verify examples in `getDocumentation(true)` using `ModValue::getChangedValue` in `handleModulation`; compact `getDocumentation()` omits examples.

## 3.1 - A:3.1 - Array registration coverage

- Retain array parity and documentation in the expanded coverage review. Check constructors, destructors, recursive storage restrictions, zero-only member defaults and realtime usage examples.

### Acceptance

- `dyn::referTo` requires size; only offset defaults to zero. Do not expose a SNEX `toSimd()`.
- Compare native safety flags: only `heap::setSize()` and `heap::makeCopyOf()` are realtime-unsafe here. Show `setSize()` in `prepare()` and reuse via `copyFrom()` per channel.

## 3.2 - A:3.2 - Processing type registration coverage

- Retain processing type parity and review the shared diagnostics path for template methods before first use. Inspect `addTemplateFunction` in the external complex library, not just specialised struct methods.

### Acceptance

- Check two and four channels, casts both ways, iteration, dynamic channel count and last-frame write-back. Resolve `float4` only for layout parity.
- Expose `as<T>()` before first use. Describe `shouldReset` as reserved, not a notification.

## 3.3 - A:3.3 - Index template registration coverage

- Retain index parity and review examples and concrete completion across the supported variants.

### Acceptance

- Loop fields are required on `looped`, conditional on `normalised` and `unscaled`, and absent on interpolators. Count `start` and `length` once per declaring template.
- Check fixed and dynamic bounds, both precisions, loop fields and interpolation. Test zero against `index::wrapped`, not as a blanket default. Zero UpperLimit does not make unsafe indices checked.
- Keep public `assignInternal`, `getFrom` and `setLoopRange`; prefer assignment and subscripting in examples.

## 3.4 - A:3.4 - Cover optional data policies

- Start by comparing optional registrations with the working preview. Audit reachability in `hi_snex/snex_library/snex_ExternalObjects.cpp`.
- Migrate `data::external` and `data::embedded` independently of the existing external data types. Automate group coverage and review usage context and examples.

### Acceptance

- Strict compilation requires `<data>` even when suggestions appear without it.

## 3.5 - A:3.5 - Cover parameters and containers

- Find a construction site for `ParameterLibraryBuilder` before publishing `parameter::`. Do not invent `<parameter>`.
- Audit `hi_snex/snex_library/snex_jit_ContainerTypeLibrary.cpp` for integer method templates and parameter connections. Migrate reachable surface and automate group coverage.

### Acceptance

- Check `ParameterClass, ProcessorTypes...`, `getParameter<Index>()` and `setParameter<P>()`. Distinguish a single type from a variadic pack using `withVariadicTypeTemplateParameter`.

## 3.6 - A:3.6 - Cover wrapper templates

- Compare reachable wrapper templates with the preview, migrate missing registrations and automate group coverage.

### Acceptance

- Check controls and callback prototypes. Keep `.withInclude("wrap")` separate from qualified identity.

## 3.7 - A:3.7 - Cover FFT wrappers and sample analysis

- Audit `hi_snex/snex_library/snex_jit_SampleAnalysisLibrary.cpp` for `<sample_analysis>`. Migrate FFT wrappers and reachable sample analysis registrations, with independent coverage checks.

### Acceptance

- FFT wrappers use `<wrap>`.
- Exercise `addMethods` writer and segmented branches separately, including readers, writer `flushElements` and the pack alone in `processor<Analysers...>`.

## 3.8 - A:3.8 - Project shared native node records into API documentation

- Coordinate with the maintainer and `snex-scriptnode-metadata` before extending node docs. Consume shared records rather than building another fact table.
- Audit actual reachability, automate native node API coverage and review usage context and examples against [guidelines/snex/graph-pipeline.md](../../snex/graph-pipeline.md).

## A.4 - A:4 - Extend compiler-free API collection

- Extend public registration coverage, including namespaces, includes, defaults and availability. Compare the collected definitions with independently reachable surfaces.
- Exclude private helpers, compiler-only operators, lifecycle hooks and duplicate instances.

### Acceptance

- Keep `Math` distinct from the `math` include. Use preprocessor descriptions for macros. Do not classify user symbols or runtime-injected callables as native registrations.
- Export without instantiating templates.

## A.5 - A:5 - Extend the OpenAPI projection

- Extend recursive schemas, properties, arrays, enums, required and optional inputs, defaults, descriptions, examples, references and responses.
- Preserve SNEX metadata and deterministic operation identity while expanding coverage. Recheck the mapping against viewer results.

### Acceptance

- Map classes to tags and components, members to properties and methods to documentation operations. Leave unique paths intact. Derive overloaded path suffixes and operation IDs from input declarations, never argument names or registration order; reject collisions.
- Retain dotted component keys, `x-snex-name`, `x-snex-signature`, `x-snex-type`, `x-snex-template-parameters`, `x-snex-include`, `x-snex-availability`, `x-snex-constants` and `x-snex-aliases`. Preserve original type spellings even without JSON equivalents and pack information in template extensions.
- Preserve ordered `x-admonitions` warnings and hints with `type`, `description`, optional `title`, backend, `example` and `badExample` (code to avoid).

## A.6 - A:6 - Enforce catalogue completeness with strict export

- Add strict export, command help and regression tests for `snex_compiler --export-api snex_api.json --strict`. Maintain the API export section of [tools/snex_compiler/README.md](../../../tools/snex_compiler/README.md).
- Validate standalone examples without execution. Repeat deterministic export, reference, signature and example comparisons. Parser strictness is distinct from this mode.

### Acceptance

- Name offending symbols and fail nonzero for missing public type, template parameter, member, method or argument help, placeholder names, invalid returns, duplicate signatures and broken references.
- Preserve existing commands and exit codes. Compare two exports byte for byte and check references, signatures and examples.

## A.7 - A:7 - Review the reference viewer and hand over publication

- Review navigation, search, overload grouping, templates, members, links, imports and examples with the maintainer before publication.
- Adjust the mapping to actual viewer results and hand the future Nuxt site one OpenAPI 3.0.3 interchange. Defer custom Nuxt rendering to publication.

### Acceptance

- Present documentation operations, not HTTP endpoints. Disable interactive requests where supported.
- Keep the OpenAPI interchange separate from structural scriptnode catalogue v3, which supersedes v2.
