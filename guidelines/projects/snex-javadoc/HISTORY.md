# History - snex-javadoc

### Source-reported history

The different metadata models surfaced the need for a reusable Javadoc-style parser that can provide the same autocomplete facilities for client-written code and builtins. The agreed J design was parked before implementation.

Source: `hi_snex/development_plans/migration/drafts/snex-javadoc.md`. Context: [J decisions](../../../hi_snex/development_plans/migration_payload/JAVADOC_PLAN.md), [roadmap](../../../hi_snex/development_plans/migration/drafts/snex.md), [ownership](../../../hi_snex/development_plans/migration/ARCHITECTURE.md), [inventory J](../../../hi_snex/development_plans/migration/INVENTORY.md) and [Q5 preview evidence](../../../hi_snex/development_plans/migration/CLAIM_RESEARCH.md).

## J-C.3 - SNEX builtin comparison pilot

### Implementation reflection

#### Discoveries

- Moving only the first heap warning preserved the ordering of interleaved nested good/bad examples. The mixed generated/fluent path produced identical hover, completion and OpenAPI data.

<!-- end implementation reflection -->

Preview evidence reported 33 entries, 249 operations and 56 fields, not a fixed acceptance gate. `hi_snex/snex_docs/Helpers.cpp:311-356` builds 33 base records; `hi_snex/hi_snex.cpp:128-138` adds reverb with both docs flags and either metadata or graph preprocessing.

Under `tools/snex_compiler/`, `Source/Main.cpp:86-89` guards dispatch; `Source/snex_ApiExport.cpp:8-24` takes command and output path only, not `--strict`. Existing `test_lsp.py:741-846` coverage is preview parity, not full optional-library, viewer or strict validation. See [Q5 preview evidence](../../../hi_snex/development_plans/migration/CLAIM_RESEARCH.md).

- implemented: Migrated eight records covering PolyData, three Math.abs overloads and heap. Hizywizard 14/14, integration 24/24 and LSP 10/10 passed. All 15 completion and 5 hover comparisons matched. Byte-identical OpenAPI preserved 75 schemas and 535 operation IDs. Docs-off guards inspected but compilation remains unverified.

- accepted: Maintainer signed off and confirmed HISE compilation. Documentation-disabled compilation was not separately confirmed.

Snapshot OpenAPI with the API owner before changes. Pilot a generic class, overloads and `heap` nested fluent examples. Compare structured exports, completion, hover, generic/concrete signatures, IDs, backend availability, ordered titled admonitions and docs-off behavior.

Use [tools/snex_compiler/README.md](../../../tools/snex_compiler/README.md) for export parity checks and `tools/snex_compiler/test_lsp.py:741-846` for preview coverage. Record deliberate differences and verification gaps for maintainer pilot review.

### Acceptance

- Compare byte-identical repeat exports, base schemas plus reverb, signatures, examples, selected completions and example diagnostics without execution.
- Account for differences in the pilot's structured help and API behavior, including docs-off configurations.


- Sync progress: Maintainer confirmed compilation. Docs-off configuration verification and explicit pilot sign-off remain outstanding.

## J-C.4 - Scriptnode rich-help comparison pilot

### Implementation reflection

#### Discoveries

- The graph compiler and editor use in-memory registrations. No in-tree production loader of serialized v3 catalogues was found. External snapshots require regeneration.

#### Deviations

- After separate review the maintainer chose v4-only over preserving v3. Related paths outside the registered pilot catalogue remain fluent to avoid invalid generated links.

<!-- end implementation reflection -->

`hi_dsp_library/dsp_nodes/FXNodes.cpp:93-96` assigns damping in `reverb::setWidth`, motivating the hold on Width prose.

- accepted: Maintainer signed off the scriptnode rich-help pilot and v4-only catalogue. HISE build and unit test results were not separately reported.

Compare `fx.reverb` process overloads, `control.xfader` choices, `envelope.ahdsr` Gate kinds and shared callbacks. Extend `metadata::Documentation`, the renderer and `CatalogueJSON.cpp` for rich-help round trips.

Under `hi_dsp_library/`, start at `node_docs/docs/Fx.cpp` and `node_docs/metadata/{Control,Envelope}.cpp`. Withhold Width prose pending DSP review. The maintainer approved the v4-only cut after separate contract review. Record pilot differences for the maintainer.

### Acceptance

- Use strict v4 validation in `hi_dsp_library/node_docs/CatalogueJSON.cpp` without a compatibility reader or dual export.
- Preserve the pilots and reject both v2 and v3 atomically in `hi_snex/unit_test/snex_GraphFoundationTests.cpp`.
- Compare rich-help round trips for the named pilot cases without changing structural facts.

## J-C.5 - Reviewed SNEX prose rollout and compatibility gate

### Implementation reflection

#### Discoveries

- The parser preserves physical line wraps, unlike adjacent C++ string literals. Fold plain discovered SNEX paragraphs only, leaving details, examples and explicit text intact. Byte comparison also caught trailing example blanks and a reordered index::clamped hint, now kept fluent.

#### Follow-ups

- Maintainer to exercise HISE_INCLUDE_SCRIPTNODE_METADATA, HISE_INCLUDE_SCRIPTNODE_DOCS and HISE_INCLUDE_SNEX_API_DOCS independently and verify no prose in stripped builds. Defaults and unity guards inspected only.

<!-- end implementation reflection -->

`tools/snex_compiler/test_stripped.py:31-68` checks command rejection and selected strings, not full stripping.


- accepted: Maintainer signed off, confirming a successful build and unchanged SNEX autocomplete documentation. Independent flag combinations and stripped frontend/DLL builds were not separately confirmed.

After maintainer review of both J-C.3 and J-C.4, migrate remaining reviewed SNEX prose beside implementation or registration. Preserve `snex_docs_NodeLibrary.cpp`, programmatic exceptions and fallback. Verify legacy readers before removing text.

Coordinate authoring changes to [guidelines/style/snex-api-documentation.md](../../style/snex-api-documentation.md) with `snex-api-catalogue`; do not replace current instructions before migration. Obtain maintainer verification of stripped configurations. This rollout is not C5.

### Acceptance

- Require clean regeneration, no unexplained differences or dropped help, and unchanged DSP, ABI and callables.
- Exercise `HISE_INCLUDE_SCRIPTNODE_METADATA`, `HISE_INCLUDE_SCRIPTNODE_DOCS` and `HISE_INCLUDE_SNEX_API_DOCS` independently.
- Verify no prose in stripped builds and preserve frontend/DLL defaults.

## J-A.1 - Generic ValidatedJSON projection

### Implementation reflection

#### Discoveries

- Array evaluation reuses one element schema. Projection walks actual rows instead of evaluatedValue and clones primitive arrays to avoid sharing mutable storage.

#### Dogfooding friction

- The initial interview batch returned No writable interview step. Asked in chat instead and saved the confirmed decisions via milestone review, losing structured question entry.

<!-- end implementation reflection -->

- accepted: Maintainer signed off on the generic projection. Binary round-trip fixtures remain scheduled for J-A.3.

### Interview progress
- Decision: Confirmed 1B, 2A, 3A. Named object and record-array roots map directly to trees without synthetic wrapper properties. Element schema IDs provide readable, verifiable record types. Reject mixed storage shapes in projection before evaluation to avoid unsafe dispatch without changing shared validation.
- Review: Support named object and record-array roots only. Use the root schema ID as the tree type and each record's element schema ID as its required child type. Reject mixed storage shapes before evaluation, retaining primitive alternatives and leaving existing validator behavior unchanged. Preserve decision 9 transactional and binary round-trip requirements; exercise fixtures in J-A.3.
<!-- end interview progress -->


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

### Implementation reflection

#### Discoveries

- UriError stores a start position rather than a full token range. Report findings pair it with half-open spans; an optional mapper resolves both original boundaries without embedding locations in serialized help.

<!-- end implementation reflection -->

- accepted: Maintainer signed off on the parser, schema, typed view and diagnostics. Runtime verification remains with J-A.3.

### Interview progress
- Decision: Confirmed 1A, 2A, 3A: shared member schema, declaration-level rich tags, first-wins recovery to keep existing help stable.
- Review: Use one ordered members collection keyed by kind and exact ID. Only description and details attach to members. Rich tags belong to the declaration. First duplicate wins with a warning at the later occurrence.
<!-- end interview progress -->


Implement decisions 1-4 and 8 in `hi_tools`: `JavadocParser`, shared keys and source spans, a separate shape schema and the typed `Documentation` view over projected trees.

Implement paragraph and tag parsing, named annotations, ordered admonitions, example delimiters, source-location preservation and recoverable `UriError` findings. Pin the shared keys in J-A rather than deriving them from illustrative JSON. Keep the foundation independent of consumers, editors and builtin registration.

### Acceptance

- Return recoverable entries with precise original offending tag/name spans for unknown tags, malformed names, duplicates and invalid examples.
- Preserve Markdown, relative indentation, distinct annotation kinds, example bodies and optional fence languages.
- Exercise the language and recovery fixtures in J-A.3.


## J-A.3 - Foundation exit fixtures

### Implementation reflection

#### Discoveries

- The standalone runner verified both parser fixtures and native projection checks without a SNEX harness. JSON cases load at runtime, so new cases need no rebuild.

#### Friction

- The first Hizywizard build exposed untracked binaries and generated IDE files. Reusing the snex_compiler ignore rules kept generated artifacts out of version control.

<!-- end implementation reflection -->

- accepted: Maintainer signed off after the Windows Hizywizard build and 5/5 passing checks.

Requires the projection (J-A.1) and parser (J-A.2). Neither alone proves a round trip.

Bring the standalone JUCE console skeleton in `tools/hizywizard/` forward from J-C.1. Coordinate maintainer-owned Projucer setup and builds. Use this runner rather than a temporary SNEX harness. No editor, builtin registration, discovery or generation dependencies.

Write external fixtures first under `tools/hizywizard/tests/parser/`. Each JSON file supplies `input` lines, `expected` structured data and `warnings` with original line and token expectations. `hizywizard --test` runs all suites; `hizywizard --test:parser` selects parser fixtures. Load cases at runtime so fixture edits need no rebuild. Compare parsed data and diagnostics, validate the schema and check JSON -> ValueTree -> binary -> ValueTree -> JSON equality. Report failing cases and exit nonzero on failure.

Keep focused C++ checks for native functions, buffers, evaluator reentry, exact JUCE var types and other cases JSON cannot represent. Use guarded unity sources for HISE unit tests, never header registration.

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

### Implementation reflection

#### Friction

- The session retained the original CLAUDE.md restrictions after build permissions were updated on disk. A handoff was requested so the next session could pick up the new permissions and run the TDD cycle.

#### Discoveries

- JUCE accepted a truncated ValueTree inside a valid Zstd frame. The loader now verifies canonical reserialization before publishing the index; the generation suite covers this regression.

<!-- end implementation reflection -->

- archive: Added eight CLI integration fixtures covering extraction, false positives, disabled branches, duplicate identities, overloads, recursive paths and exclusions, warning promotion and deterministic generation. Fixture structure checks passed; the expected 5/13 red baseline remains unverified. Production CLI implementation is pending.

- archive: Added tools/hizywizard/buildandtest.py with incremental Debug builds, suite selection, --no-build, quiet summaries and full logs. Updated CLAUDE.md and README. Argument handling verified; actual build and test execution remains pending.

- accepted: Maintainer confirmed HISE builds correctly and requested sign-off. Hizywizard Debug passed 13/13 tests and both generated catalogue checks passed.

Requires the J-A.3 foundation exit fixtures before generating builtin resources.

Implement decisions 10-12 in the `tools/hizywizard/` console established in J-A.3. Reuse its fixture runner for discovery and generation checks. Create separate SNEX and scriptnode Hizyfiles sharing the parser, schema, UriError and Zstd.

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

### Implementation reflection

#### Discoveries

- Byte parity caught swapped example code/language and a punctuation difference from bypassing MetadataItem::parse. Added a fluent/inline example regression test and restored the existing metadata normalization path.
- Resolving scriptnode @see during individual node insertion rejected forward references to undocumented nodes. Validate generated links after all families register; tests cover both missing and later registered targets.

#### Friction

- Windows Git autocrlf made both regenerated C++ resources fail byte checks after checkout. Scoped eol=lf to the two generated files and verified both with --check.

<!-- end implementation reflection -->

- accepted: Maintainer confirmed HISE builds and requested sign-off. Hizywizard 14/14 and Debug snex_compiler integration 24/24 passed. Generated resource checks passed and repeat OpenAPI exports matched the pre-change baseline byte for byte.

Requires J-C.1 resources. Both comparison pilots (J-C.3 and J-C.4) need this attachment path, not each other.

Implement decisions 5-6. Resolve marked C++ block identities against registrations at binding time. Reuse `OpenAPI.h::overloadSuffix` type traversal without changing operation IDs.

Bind at finalization in `hi_snex/snex_docs/Helpers.{h,cpp}` and `hi_dsp_library/node_docs/`, independently of builder order. Implement the shared merge path, including any `withJavadoc()` convenience, and binder diagnostics for unknown members, ambiguity and unresolved `@see`.

### Acceptance

- Resolve exact overloads before shared methods and fallback; preserve type distinctions and diagnose ambiguity.
- Explicit fluent scalars win silently; comments fill gaps. Append collections stably and deduplicate tags and links.
- Preserve `withVectorMath`, exceptional nested help, typed builders, real overloads, generated facts and native availability when combining shared and node callback text.


## J-B.1 - Live graph declaration capture

### Implementation reflection

#### Discoveries

- TokenIterator retains lastComment across tokens and omits the closing block delimiter. A token-local start pointer preserves existing readers while allowing graph capture to reject stale prose and map annotations through Input::locationAt.

#### Deviations

- Maintainer refinement supersedes plain-comment attachment for live graph and SNEX code. Direct shared parser calls still accept plain prose. Filtering in the common tokenizer prevents commented-out code from becoming public help.

<!-- end implementation reflection -->

- implemented: Implemented parser-based graph declaration capture with original source offsets, graph isolation and non-blocking findings. Updated authoring guidance and regression fixtures. HISE build and manual UI verification remain outstanding.

- archive: Implemented global documentation filtering in TokenIterator.h. Ordinary comments clear pending documentation. Debug build succeeded; 43/43 binding checks and 13/13 focused LSP tests passed.

- accepted: Live graph declaration capture

J-C.5 must pass before live binding starts. J-B.2 needs these captured declarations. J-B.3 can proceed independently of graph capture after J-C.5.

Implement the graph declaration-capture portion of decision 7 in `hi_dsp_library/dsl/` (`dsl_Parser.cpp`, `GraphAST.cpp`, `dsl_Model.cpp`). Use parser-supplied identity rather than extraction directives or a text rescan. Refer to [guidelines/snex/graph-pipeline.md](../../snex/graph-pipeline.md) for live binding.

### Acceptance

- Preserve plain descriptions, node Comment, offsets, graph isolation, aliases, template scope and recovery.


## J-B.2 - Live public-parameter help inheritance

### Implementation reflection

#### Discoveries

- Projected parameter help after placement and indexing but before cable mutation, using the linker's scoped input lookup. This keeps @stage.Vo completion available even though the partially typed target cannot bind. Gain currently provides generated factory range/default help, not authored prose.
- Diagnostics::prepare can return an error-only report without a root scope. Guarding function-level consumers rather than the editor callback preserves the original diagnostics.

#### Friction

- An outer prototype with Graph: Inner[@i]; alone can lose its outer public input when placed. The graph compiler rejects @stage.Volume in that shape. Graph: chain:Inner[@i]; preserves both interfaces for nested help verification. Placement behavior remains with snex-graph-dsl.

<!-- end implementation reflection -->

- accepted: Live public-parameter help inheritance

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

### Implementation reflection

#### Discoveries

- DiagnosticCompletionToken already renders Symbol::documentation for both editors. Populating that field during scope lookup avoided provider or server changes. Binding children before enclosing types keeps direct field comments ahead of @member defaults.
- The lexical closeLocation can extend past a following graph to the next visible SNEX token. Function call analysis must use the recorded closing brace in original source, not that lexical range.

<!-- end implementation reflection -->

- accepted: Maintainer confirmed the mixed-source diagnostics fix works. Publishing Javadoc warnings remains in J-B.4.

Bind SNEX classes, fields, methods and functions through symbol metadata and existing reports. Reuse `hi_snex/snex_components/snex_GraphCompletion.cpp`, `snex_DebugTools.cpp` and ordinary providers. Integrate with thin MCL and LSP consumers.

### Acceptance

- Preserve graph guards and ordinary SNEX fallback without introducing a new timer or server.


## J-B.4 - Debounced diagnostics and live UI acceptance

### Implementation reflection

#### Discoveries

- Token-based highlighting shortened @tags and multi-word parameter names. Optional explicit lengths preserve parser spans for both editors. UriErrorLogger assigns sourceType itself; editor-bound warnings must arrive with None even though parser findings carry Diagnostics.

#### Follow-ups

- Embedded MCL rendering, refresh without F5 and DSP inactivity on comment edits require maintainer UI review. Debug CLI fixtures exercise the shared warning payload and LSP publication but not the embedded editor.

<!-- end implementation reflection -->

- accepted: Maintainer confirmed the embedded editor behavior works and signed off live UI acceptance.

Requires both graph help inheritance (J-B.2) and SNEX provider integration (J-B.3).

Publish precise warnings through debounced diagnostics. Compare embedded and LSP results and obtain maintainer live UI review. Record outstanding maintainer checks and deliberate differences at handover.

### Acceptance

- Compare nested and multiple matches, transformations, unresolved symbols, overloads, malformed comments and documented versus undocumented declarations.
- Edits refresh without stale help, unrelated candidates, compilation failures or F5. F5 remains explicit DSP compilation.
- Require live UI review.


## _lifecycle - Project transitions

- 2026-12-29: Active -> Completed
