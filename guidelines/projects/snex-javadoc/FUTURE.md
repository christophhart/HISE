# Outstanding work - snex-javadoc

### Outstanding notes

- External resume gate: await completion of `snex` review R and recheck editor assumptions; D/E compilation alone is insufficient. See [roadmap](../../../hi_snex/development_plans/migration/drafts/snex.md).
- J-B is required for `snex-scriptnode-metadata` C5 but does not replace C1 proof or C4.5. C5 remains the external bulk website migration, distinct from J-C.5. See [ownership](../../../hi_snex/development_plans/migration/ARCHITECTURE.md) and [inventory J](../../../hi_snex/development_plans/migration/INVENTORY.md).
- The original interactive handoff is missing. Reconcile H5 directly with the `snex-interactive-graph` editor owner; embedded editor behavior stays with H5. See [ownership](../../../hi_snex/development_plans/migration/ARCHITECTURE.md).
- Coordinate future maintenance of [guidelines/style/snex-api-documentation.md](../../style/snex-api-documentation.md) with `snex-api-catalogue` for authoring changes after migration.

## J-A.1 - Generic ValidatedJSON projection

Implement decision 9 in `hi_tools/hi_tools/ValidatedJSON.{h,cpp}`. Add schema-checked conversions in both directions:

```cpp
Result writeValueTree(ValueTree& target, const var& inputData);
Result readValueTree(var& target, const ValueTree& inputData);
```

Implement transactional projection using actual input presence and actual array items alongside reused metadata. Respect `ScopedEvaluator` lifetimes and reentry. Include implementations through module unity sources.

### Acceptance

- Publish targets only after successful validation; unsupported values must fail explicitly without changing targets.
- Preserve explicit defaults, primitive types, enum spellings, hierarchy and array ordering through binary ValueTree round trips.
- Exercise the projection fixtures in J-A.3.

## J-A.2 - Shared Javadoc language and diagnostics

Implement decisions 1-4 and 8 in `hi_tools`: `JavadocParser`, shared keys and source spans, a separate shape schema and the typed `Documentation` view over projected trees.

Implement paragraph and tag parsing, named annotations, ordered admonitions, example delimiters, source-location preservation and recoverable `UriError` findings. Pin the shared keys in J-A rather than deriving them from illustrative JSON. Keep the foundation independent of consumers, editors and builtin registration.

### Acceptance

- Return recoverable entries with precise original offending tag/name spans for unknown tags, malformed names, duplicates and invalid examples.
- Preserve Markdown, relative indentation, distinct annotation kinds, example bodies and optional fence languages.
- Exercise the language and recovery fixtures in J-A.3.

## J-A.3 - Foundation exit fixtures

Requires the projection (J-A.1) and parser (J-A.2). Neither alone proves a round trip.

Pin schema and JSON -> tree -> JSON fixtures before generation. Add guarded unity test sources alongside ValidatedJSON coverage, not header registration. Expose focused tests through an allowed SNEX target as needed, without editor or builtin registration dependencies.

Exercise this structured body in J-A; prepend `@node core.gain` as the first meaningful content for J-C:

````cpp
/** @brief Applies a gain factor with smoothing.
 *  @description The gain is specified in decibels.
 *  @param Gain: The gain in decibels.
 *  @hint Set smoothing to zero for immediate changes.
 *  @warning Headroom: Positive gain may cause clipping.
 *  @example `core.gain[Gain:-6]`
 *  @example
 *  ```snex
 *  define @gain = core.gain;
 *  @gain { Folded:true; };
 *  export @gain;
 *  ```
 *  @see math.mul
 *  @tags gain, volume, attenuation
 */
````

### Acceptance

- Cover missing versus explicit defaults, primitive and nested record arrays, absent/empty/singleton collections, repeated evaluations, malformed trees and unsupported functions/buffers with unchanged targets.
- Check mixed paragraph styles, names with spaces, URLs, titled warnings, fenced `@warning`, multiple examples, distinct Gate kinds, plain comments and error spans.
- After projection and readback, `Gain` retains its description; the untitled hint precedes the warning titled `Headroom`; both code bodies survive, only the second with language `snex`. Treat `@gain` as code.
- Verify `::` and `://` do not create false titles. Inject malformed tags before valid entries and verify recovery and original spans.

## J-C.1 - Hizywizard discovery, generated resources and lifecycle

Requires the J-A.3 foundation exit fixtures before generating builtin resources.

Implement decisions 10-12. Coordinate maintainer-owned Projucer setup for the standalone JUCE console `tools/hizywizard/`. Create separate SNEX and scriptnode Hizyfiles sharing the parser, schema, UriError and Zstd.

Implement configuration parsing, marked-block discovery, diagnostics, deterministic output selection by extension and validation/check modes. Resolve `ROOT_DIR` relative to the config. Support `INPUT` files/directories, wildcards, patterns, recursion, exclusions, document types, namespace, output, comments, `=` and `+=`.

Example Hizyfile at repo root; adjust `ROOT_DIR` for configs under `tools/hizywizard/`:

```ini
PROJECT_NAME = Scriptnode
ROOT_DIR = ./
INPUT = hi_dsp_library/dsp_nodes \
        hi_dsp_library/node_api
FILE_PATTERNS = *.h *.hpp *.cpp
RECURSIVE = YES
EXCLUDE = hi_dsp_library/dsp_nodes/experimental
DOCUMENT_TYPES = node
OUTPUT_FILE = hi_dsp_library/node_docs/generated/Documentation.cpp
NAMESPACE = scriptnode::docs::javadoc
WARN_AS_ERROR = YES
```

Implement compressed resources and lazy loading modeled on `ApiHelpers::getApiTree()` in `hi_scripting/scripting/api/ScriptingApiObjects.cpp`. Ship generated sources via guarded unity includes. Arrange maintainer build verification.

### Acceptance

- Check `hizywizard -g`, `hizywizard Hizyfile` and `hizywizard Hizyfile --output:Documentation.json` from different working directories with suitable config paths.
- Exercise disabled branches, false markers, path handling, duplicate rejection, file/line reporting and `WARN_AS_ERROR`. Missing optional factories in a particular build must not invalidate extraction.
- Verify deterministic regeneration independent of timestamps, absolute paths and filesystem order. `--validate` never writes; `--check` fails on missing or stale output without rewriting.
- Test failed decompression, invalid trees, duplicate keys and wrong integer resource versions. Incompatible data must produce regeneration diagnostics before any index is published.

## J-C.2 - Automatic builtin identity resolution and attachment

Requires J-C.1 resources. Both comparison pilots (J-C.3 and J-C.4) need this attachment path, not each other.

Implement decisions 5-6. Resolve marked C++ block identities against registrations at binding time. Reuse `OpenAPI.h::overloadSuffix` type traversal without changing operation IDs.

Bind at finalization in `hi_snex/snex_docs/Helpers.{h,cpp}` and `hi_dsp_library/node_docs/`, independently of builder order. Implement the shared merge path, including any `withJavadoc()` convenience, and binder diagnostics for unknown members, ambiguity and unresolved `@see`.

### Acceptance

- Resolve exact overloads before shared methods and fallback; preserve type distinctions and diagnose ambiguity.
- Explicit fluent scalars win silently; comments fill gaps. Append collections stably and deduplicate tags and links.
- Preserve `withVectorMath`, exceptional nested help, typed builders, real overloads, generated facts and native availability when combining shared and node callback text.

## J-C.3 - SNEX builtin comparison pilot

Snapshot OpenAPI with the API owner before changes. Pilot a generic class, overloads and `heap` nested fluent examples. Compare structured exports, completion, hover, generic/concrete signatures, IDs, backend availability, ordered titled admonitions and docs-off behavior.

Use [tools/snex_compiler/README.md](../../../tools/snex_compiler/README.md) for export parity checks and `tools/snex_compiler/test_lsp.py:741-846` for preview coverage. Record deliberate differences and verification gaps for maintainer pilot review.

### Acceptance

- Compare byte-identical repeat exports, base schemas plus reverb, signatures, examples, selected completions and example diagnostics without execution.
- Account for differences in the pilot's structured help and API behavior, including docs-off configurations.

## J-C.4 - Scriptnode rich-help comparison pilot

Compare `fx.reverb` process overloads, `control.xfader` choices, `envelope.ahdsr` Gate kinds and shared callbacks. Extend `metadata::Documentation`, the renderer and `CatalogueJSON.cpp` for rich-help round trips.

Under `hi_dsp_library/`, start at `node_docs/docs/Fx.cpp` and `node_docs/metadata/{Control,Envelope}.cpp`. Withhold Width prose pending DSP review. Review changes to the v3 contract separately and record pilot differences for the maintainer.

### Acceptance

- Preserve `hi_dsp_library/node_docs/CatalogueJSON.cpp:215-221` v3 validation.
- Preserve the pilots and v2 rejection in `hi_snex/unit_test/snex_GraphFoundationTests.cpp:1110-1153,1308-1319`.
- Compare rich-help round trips for the named pilot cases without changing structural facts.

## J-C.5 - Reviewed SNEX prose rollout and compatibility gate

After maintainer review of both J-C.3 and J-C.4, migrate remaining reviewed SNEX prose beside implementation or registration. Preserve `snex_docs_NodeLibrary.cpp`, programmatic exceptions and fallback. Verify legacy readers before removing text.

Coordinate authoring changes to [guidelines/style/snex-api-documentation.md](../../style/snex-api-documentation.md) with `snex-api-catalogue`; do not replace current instructions before migration. Obtain maintainer verification of stripped configurations. This rollout is not C5.

### Acceptance

- Require clean regeneration, no unexplained differences or dropped help, and unchanged DSP, ABI and callables.
- Exercise `HISE_INCLUDE_SCRIPTNODE_METADATA`, `HISE_INCLUDE_SCRIPTNODE_DOCS` and `HISE_INCLUDE_SNEX_API_DOCS` independently.
- Verify no prose in stripped builds and preserve frontend/DLL defaults.

## J-B.1 - Live graph declaration capture

J-C.5 must pass before live binding starts. J-B.2 needs these captured declarations. J-B.3 can proceed independently of graph capture after J-C.5.

Implement the graph declaration-capture portion of decision 7 in `hi_dsp_library/dsl/` (`dsl_Parser.cpp`, `GraphAST.cpp`, `dsl_Model.cpp`). Use parser-supplied identity rather than extraction directives or a text rescan. Refer to [guidelines/snex/graph-pipeline.md](../../snex/graph-pipeline.md) for live binding.

### Acceptance

- Preserve plain descriptions, node Comment, offsets, graph isolation, aliases, template scope and recovery.

## J-B.2 - Live public-parameter help inheritance

Bind explicit parameter help and recursive inheritance through the first direct matched target on the linked public interface. Guard cycles and unresolved links. Keep factory help, exclusive candidates and edit spans.

Use `@` for a `define` placement; a `using` prototype remains reusable. Exercise this declaration:

```cpp
/** A gain stage.
 *  @param Volume: Adjusts the output level in decibels.
 */
define @stage
{
    Graph: core.gain[@gain];
    Parameters: { Volume <=> @gain.Gain; };
};
export @stage;
```

### Acceptance

- Test completion and hover on user-defined receivers. Explicit `@param Volume:` wins; removing it for `Volume <=> @gain.Gain` shows Gain help at `@stage.Vo`.
- Stop inheritance at transformations, ordinary `=>` and raw links. A frequency input must not inherit transformed time help.
- Preserve range/default/unit matching.

## J-B.3 - Live SNEX symbol binding and provider integration

Bind SNEX classes, fields, methods and functions through symbol metadata and existing reports. Reuse `hi_snex/snex_components/snex_GraphCompletion.cpp`, `snex_DebugTools.cpp` and ordinary providers. Integrate with thin MCL and LSP consumers.

### Acceptance

- Preserve graph guards and ordinary SNEX fallback without introducing a new timer or server.

## J-B.4 - Debounced diagnostics and live UI acceptance

Requires both graph help inheritance (J-B.2) and SNEX provider integration (J-B.3).

Publish precise warnings through debounced diagnostics. Compare embedded and LSP results and obtain maintainer live UI review. Record outstanding maintainer checks and deliberate differences at handover.

### Acceptance

- Compare nested and multiple matches, transformations, unresolved symbols, overloads, malformed comments and documented versus undocumented declarations.
- Edits refresh without stale help, unrelated candidates, compilation failures or F5. F5 remains explicit DSP compilation.
- Require live UI review.
