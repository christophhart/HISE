# snex-javadoc - Shared help for SNEX and scriptnode

North Star: Turn Javadoc-style comments into the same inline help for user code and built-in APIs.

The work on the different metadata models surfaced the requirement of a Javadoc style comment parser and this
project implements this in a reusable model that can also be used by HISE developers to provide the same
inbuilt autocomplete facilities for client-written code.

J is agreed design, parked and not implemented. Resume after `snex` completes review R, not simply after
D/E compilation. Recheck editor assumptions then. Complete **J-A -> J-C -> J-B**: prove the format without
consumers, migrate existing builtins under comparison, then bind live comments. Decisions 1-13 below are
contracts, not milestone numbers. Stop for semantic conflicts or failed gates.

`snex-api-catalogue` owns registration, OpenAPI and publishing. `snex-scriptnode-metadata` owns structural
facts and C5 bulk website migration. J-B is required for C5 but does not replace C1 proof or C4.5. H5 in
`snex-interactive-graph` owns embedded editor behavior, not a second binder. No dependency on publishing.
Leave HiseScript, its generator, XmlApi resources and editors untouched. No user-project OpenAPI, new
presentation tools or Markdown file export. Never derive types, signatures, defaults, ranges, units, routing,
callback behavior or capabilities from prose. No audio-thread work or static registration order dependencies.

## J-A - Foundation without consumer changes

### J-A.1 - Generic projection (decision 9)

In `hi_tools/hi_tools/ValidatedJSON.{h,cpp}` add schema-checked conversions in both directions:

```cpp
Result writeValueTree(ValueTree& target, const var& inputData);
Result readValueTree(var& target, const ValueTree& inputData);
```

Validate into temporaries; publish only on success. Use actual input presence, not evaluated defaults.
Keep explicit defaults, primitive types and enum spellings. Scalars and primitive arrays are properties;
objects are named children; record arrays use named containers with ordered children. Never flatten.
Traverse actual array items alongside reused metadata. Respect `ScopedEvaluator` lifetimes and reentry;
no evaluated state across calls or shared mutable evaluation across threads. Reject unsupported values
explicitly. No documentation-specific keys or weakened validation. Binary ValueTree round trips are
authoritative; inspection XML must not drop arrays or be used to infer property types.

### J-A.2 - Shared language and diagnostics (decisions 1-4, 8)

1. `hi_tools` owns `JavadocParser`, shared keys and spans. Emit a JUCE `var` plus original locations and
   `UriError` findings, independent of ValidatedJSON, consumer policy and language. A separate schema checks
   shape; a typed `Documentation` view reads the projected tree for both generated and live records.
2. First paragraph is `description`, later paragraphs `details`. Support `@brief`, implicit details and
   `@description` (alias `@details`). Apply to members too. Strip delimiters and conventional stars while
   preserving Markdown, paragraph breaks and relative indentation. Wrapping and indentation do not set scope.
   Recognize tags only at logical line starts. Require a colon after the entire trimmed name, preserving
   internal spaces (`@param Freq Ratio: text`). Use `@param` for arguments, template and public parameters;
   also `@member`, `@property`, `@output`, `@callback`, `@returns`, repeated `@see` and comma-separated
   `@tags`. Keep kind plus exact canonical ID: `@param Gate:` differs from `@output Gate:`. No `@tparam`,
   type declarations, JSDoc types, positional matching or sanitized guesses. Separate display spelling from
   lookup. `@property` names non-automatable properties; `@output` names modulation outputs. Tags aid search,
   not structural roles. Consumers resolve meaning and parameter order against declarations.
3. Keep repeated `@warning` and `@hint` in order. Only first-line colon followed by whitespace separates
   optional title from body, not `::` or `://`. No bracket titles or nesting. Keep complex examples fluent.
4. Require single backticks for one-line `@example` and triple fences for multiline code. Store optional
   fence language separately and code without delimiters. Preserve all examples through adapters, never
   parse tags inside, diagnose missing or unterminated delimiters.

**8. Recovery and policy.** Keep offending tag/name spans through stripping, normalization and preprocessing.
Return recoverable entries with warnings for unknown tags, malformed names, duplicates and bad examples.
Binders report unknown members, ambiguity and unresolved `@see`. Builtin verification rejects invalid
annotations; callers may promote warnings. No parser strictness switch. Missing builtin help is coverage,
not a user warning. Plain `//` and `/* ... */` stay descriptions without tag validation. Structured
`/** ... */` comments warn by default; never block user compilation or cause DSP recompilation.

### J-A.3 - Exit fixtures

Pin schema and JSON -> tree -> JSON fixtures before generation. Cover missing vs explicit defaults, primitive
and nested record arrays, absent/empty/singleton collections, repeated evaluations, malformed trees and
unsupported functions/buffers with unchanged targets. Check mixed paragraph styles, names with spaces, URLs,
titled warnings, fenced `@warning`, multiple examples, distinct Gate kinds, plain comments and error spans.
Include implementations via module unity sources. Use guarded unity test sources alongside ValidatedJSON
coverage, not header registration. Expose focused tests via an allowed SNEX target as needed. No editor or
builtin registration dependency. Exercise this structured body in J-A; add `@node core.gain` first for J-C:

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

Assert after projection and readback: `Gain` retains its description; untitled hint precedes warning titled
`Headroom`; both code bodies survive, only the second with language `snex`. `@gain` is code. Test `::` and
`://` without false titles. Inject malformed tags before valid entries; check recovery and original spans.
Pin keys in J-A, not from an illustrative JSON example.

## J-C - Builtins before live use

### J-C.1 - Hizywizard and resources (decisions 10-12)

**10. Discovery.** Coordinate Projucer setup for standalone JUCE console `tools/hizywizard/` with the
maintainer. Separate SNEX and scriptnode Hizyfiles share parser, schema, UriError and Zstd, not compiler,
catalogue or backend. No Doxygen, Python or semantic C++ parser. Resolve `ROOT_DIR` relative to config.
Support `INPUT` files/directories, wildcards, patterns, recursion, exclusions, document types, namespace,
output, comments, `=` and `+=`. Scan inactive branches too, without evaluating macros or attaching the next
declaration. Ignore strings, raw strings, ordinary comments and unmarked blocks. Report file/line, reject
duplicate identities, support `WARN_AS_ERROR`. Compare coverage separately against build-specific registrations.

Example Hizyfile at repo root (adjust `ROOT_DIR` for configs under `tools/hizywizard/`):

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

Sort by identity without timestamps, absolute paths or filesystem-order effects. Check `hizywizard -g`,
`hizywizard Hizyfile` and `hizywizard Hizyfile --output:Documentation.json` from different working directories
with suitable config paths. Select format by extension. Exercise disabled branches, duplicate rejection and
warning promotion; an optional factory missing in one build does not invalidate extraction. `--validate`
never writes; `--check` fails on missing/stale output without rewriting. Verify deterministic regeneration,
false markers and path handling. Ship generated sources via guarded unity includes, not separate project
sources or normal build generation.

**11. Lifecycle.** Compress `ValueTree::writeToStream()` output with Zstd. Model lazy loading on
`ApiHelpers::getApiTree()` in `hi_scripting/scripting/api/ScriptingApiObjects.cpp`, decompressing before
`ValueTree::readFromData()`. Validate corruption, tree, integer resource version and unique identities before
publishing one immutable index per catalogue. Test failed decompression, invalid trees, duplicate keys and
wrong versions; require regeneration diagnostics for incompatible data. No old readers,
hot reload or background loader. Resource version is unrelated to catalogue JSON or SNOB. Live help uses reports.

**12. Outputs.** `.bin` compressed tree, `.cpp` embedded bytes and size, `.json` schema data, `.xml` inspection.
Not a second catalogue or OpenAPI. Keep `snex_compiler --export-api` with `ValidatedJSON::OpenAPI` and
`hi_snex/snex_docs/OpenAPI.h`. Scriptnode exports its own enriched catalogue.

### J-C.2 - Automatic attachment (decisions 5-6)

**5. Identity.** First meaningful content of a marked C++ block, on opening or following line, names the
public declaration: `@node core.gain`, `@class PolyData`, `@namespace Math`, `@field PrepareSpecs.sampleRate`,
`@method Math.abs` or `@method Math.abs(float)`. Parser keeps identity opaque. Resolve exact overload before
shared method then fallback. Build lookup signatures from registered types at binding time. Normalize only
insignificant whitespace, preserve type distinctions and diagnose ambiguity. Reuse `OpenAPI.h::overloadSuffix`
type traversal without changing operation IDs. Do not extend `Callable::parseSignature`: it expects a return
type and limits argument vocabulary and count.

**6. Merge.** Bind at finalization in `hi_snex/snex_docs/Helpers.{h,cpp}` and `hi_dsp_library/node_docs/`,
independent of builder order. No per-node registration. Explicit fluent scalars win silently; fill gaps from
comments. Append collections stably, deduplicate tags and links. Keep `withVectorMath`, exceptional nested
help and typed builders. Combine shared and node callback text without altering real overloads, generated
facts or native availability. Any `withJavadoc()` convenience must use this parser and merge path.

### J-C.3-J-C.5 - Comparison and rollout (decision 13)

- **J-C.3:** Snapshot OpenAPI with the API owner before changes. Pilot generic class, overloads and `heap`
  nested fluent examples. Compare structured exports, completion, hover, generic/concrete signatures, IDs and
  backend availability, ordered titled admonitions and docs-off behavior. Preview 33 entries, 249 operations
  and 56 fields is historical, not a fixed gate. `hi_snex/snex_docs/Helpers.cpp:311-356` builds 33 base records;
  `hi_snex/hi_snex.cpp:128-138` adds reverb with both docs flags and either metadata or graph preprocessing.
  Under `tools/snex_compiler/`, `Source/Main.cpp:86-89` guards dispatch; `Source/snex_ApiExport.cpp:8-24`
  takes command and output path only, not `--strict`. Use `test_lsp.py:741-846` for byte-identical repeat
  exports, base schemas plus reverb, signatures, examples, selected completions and example diagnostics
  without execution. This is preview parity, not full optional-library, viewer or strict validation.
- **J-C.4:** Compare `fx.reverb` process overloads, `control.xfader` choices, `envelope.ahdsr` Gate kinds
  and shared callbacks. Withhold Width prose pending DSP review. Extend `metadata::Documentation`, renderer
  and `CatalogueJSON.cpp` for rich help round trips. Under `hi_dsp_library/` start at `node_docs/docs/Fx.cpp`,
  `node_docs/metadata/{Control,Envelope}.cpp`; `dsp_nodes/FXNodes.cpp:93-96` assigns damping in `reverb::setWidth`.
  Review changes to the v3 contract separately. Preserve `node_docs/CatalogueJSON.cpp:215-221` v3 validation
  and `hi_snex/unit_test/snex_GraphFoundationTests.cpp:1110-1153,1308-1319` pilots and v2 rejection.
- **J-C.5:** After maintainer pilot review migrate remaining reviewed SNEX prose beside implementation or
  registration. Preserve `snex_docs_NodeLibrary.cpp`, programmatic exceptions and fallback. Verify legacy
  readers before removing text. This is not C5. Require clean regeneration, no unexplained differences or
  dropped help, unchanged DSP, ABI and callables. Exercise `HISE_INCLUDE_SCRIPTNODE_METADATA`,
  `HISE_INCLUDE_SCRIPTNODE_DOCS` and `HISE_INCLUDE_SNEX_API_DOCS` independently. No prose in stripped builds;
  preserve frontend/DLL defaults. `tools/snex_compiler/test_stripped.py:31-68` checks command rejection
  and selected strings, not full stripping.

## J-B - Live help (decision 7)

1. **J-B.1:** Extend declaration capture in `hi_dsp_library/dsl/` (`dsl_Parser.cpp`, `GraphAST.cpp`,
   `dsl_Model.cpp`). Parser supplies identity, not extraction directives or a text rescan. Preserve plain
   descriptions, node Comment, offsets, graph isolation, aliases, template scope and recovery.
2. **J-B.2:** Explicit `@param Volume:` wins. Otherwise recursively inherit the first direct matched target
   on the linked public interface. For `Volume <=> @gain.Gain`, removing explicit text should show Gain help
   at `@stage.Vo`. Stop at transformations, ordinary `=>` and raw links. Guard cycles and unresolved links.
   Never change range/default/unit matching. Keep factory help, exclusive candidates and edit spans. Test
   completion and hover on user-defined receivers; a frequency input must not inherit transformed time help.
   Use `@` for a `define` placement; a `using` prototype remains reusable.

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
3. **J-B.3:** Bind SNEX classes, fields, methods and functions through symbol metadata and existing reports.
   Reuse `hi_snex/snex_components/snex_GraphCompletion.cpp`, `snex_DebugTools.cpp` and ordinary providers.
   MCL and LSP stay thin. No new timer or server. Keep graph guards and ordinary SNEX fallback.
4. **J-B.4:** Publish precise warnings via debounced diagnostics. Compare embedded and LSP results for nested
   and multiple matches, transformations, unresolved symbols, overloads, malformed comments and documented
   vs undocumented declarations. Edits refresh without stale help, unrelated candidates, compilation failures
   or F5. F5 remains explicit DSP compilation. Require live UI review.

Maintainer owns Projucer, Hizywizard builds until separately approved, HISE, stripped configurations and live
acceptance. Record results, deliberate differences and gaps. The original interactive handoff is missing;
reconcile H5 directly with the editor owner. Preserve the deployed Release Zed executable and maintainer
scratch `tools/snex_compiler/graph_tests/clone.snex`. Follow `CLAUDE.md`; no agent HISE builds or unit tests.
For permitted playground work use `python3 tools/snex_playground/buildandtest.py --no-cdb` from the root.
For permitted macOS Debug compiler work from `tools/snex_compiler/`, bypass default deployment:

```sh
python3 -B -c 'import buildandtest as b; raise SystemExit(b.run(b.debug_build()[0], False))'
PATH="$PWD/Builds/MacOSX/build/Debug:$PATH" python3 -B test_lsp.py
```

Record outstanding maintainer checks at each handover. Documentation alone does not close implementation.

## Future document relationships

- `maintains` [guidelines/style/snex-api-documentation.md](../../../../guidelines/style/snex-api-documentation.md)
  for authoring changes with `snex-api-catalogue`. Do not replace current instructions before migration.
- `references` [tools/snex_compiler/README.md](../../../../tools/snex_compiler/README.md) for export parity checks.
- `references` [guidelines/snex/graph-pipeline.md](../../../../guidelines/snex/graph-pipeline.md) for live binding.

Context: [J decisions](../../migration_payload/JAVADOC_PLAN.md), [roadmap](snex.md), [ownership](../ARCHITECTURE.md),
[inventory J](../INVENTORY.md) and [Q5 preview evidence](../CLAIM_RESEARCH.md).
