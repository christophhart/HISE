# J - Shared documentation for SNEX and scriptnode

Status: **parked**. Design agreed, implementation not started. Prioritize the [D/E feature sprint](SCRIPTNODE_NETWORK_TO_SNOB_PLAN.md).
Resume after the [R review gate](SNEX_META_PLAN.md#r---prototype-review-and-experimental-guard-retirement)
for production hardening before C5, in order **J-A -> J-C -> J-B**. Recheck editor assumptions then.
This document owns the 13 interview decisions. J-A, J-C and J-B are work packages, not question numbers.
Paths in code spans are repository-relative unless a working directory is stated.

- [SNEX roadmap](SNEX_META_PLAN.md): J precedes bulk C5 authoring. J does not replace C4.5 or DSP work.
- [Scriptnode metadata](SCRIPTNODE_METADATA_PLAN.md): structural catalogue, C1-C4 pilots and C5 migration.
- [SNEX API catalogue](api-catalogue-plan.md): signatures, fluent builders, export and parity tests.
- [Interactive plan](INTERACTIVE_GRAPH_PLAN.md) and [handoff](INTERACTIVE_GRAPH_HANDOFF.md): H5 editor consumers.

Do not change HiseScript, its API generator, XmlApi resources or editor integration in J. Revisit only after
SNEX work concludes. The existing HiseScript API tree is a reference, not a migration target. Also deferred:
user-project OpenAPI generation, bulk website import (C5), new presentation tools and Markdown file export.

## Data flow and ownership

```text
C++ /** @node ... */ etc. -> Hizywizard discovery --+
SNEX / graph declaration -> existing parser -------+-> JavadocParser -> var + source locations + UriErrors
                                                        |
                                        ValidatedJSON documentation schema
                                            |                       |
                                      JSON document           ValueTree
                                                              |        |
                                    builtin: Zstd resource <--+        +-> live document
                                               |                            |
                                      indexed read-only tree                |
                                               +---- Documentation view ----+
                                                             |
                                      bind to real declarations and merge fluent help
                                               |                            |
                                    SNEX metadata / OpenAPI       scriptnode catalogue / editors
```

Documentation describes facts; it never declares callable signatures, types, defaults, ranges, units,
capabilities, callback behaviour, parameter order or routing. Keep all existing structural registrations,
validation, code generation and DSP behaviour. Do not construct a second builtin catalogue. No parsing,
allocation, indexing or serialization on the audio thread. No static registration order dependencies.

## Decisions 1-4 - Language and data

**1. JSON first.** A shared `JavadocParser` in `hi_tools` emits a JUCE `var` with predefined keys. It knows
neither ValidatedJSON nor SNEX, scriptnode or the consumer's warning policy. Keep source spans alongside
entries for diagnostics, not in presentation text. Share key constants. A separate ValidatedJSON schema
checks shape. A thin typed `Documentation` view over the projected ValueTree serves generated and live
records alike. Bind member names only when the consumer has a real declaration. User source supplies its
identity via the language parser; it does not need extraction directives.

**2. Descriptions.** First paragraph = `description` (short help); subsequent paragraphs = `details`.
Ordinary wrapping does not start a paragraph. Support `@brief` and `@description` explicitly, with `@details`
as an alias of `@description`. Allow a brief followed by implicit details. Apply the paragraph rule to member
help too. Preserve Markdown, paragraph breaks and relative code indentation. Strip comment delimiters and
conventional leading stars without eating Markdown. Indentation never changes tag scope.

| Syntax | Meaning |
|---|---|
| `@param Freq Ratio: text` | Argument, template parameter or exposed graph parameter |
| `@member name: text` | Class member |
| `@property name: text` | Non-automatable node property |
| `@output name: text` | Named modulation output |
| `@callback name: text` | Node-specific callback help |
| `@returns text` | Return value help |
| `@warning text`, `@hint text` | Ordered, repeatable admonitions |
| `@example` | Repeatable delimited code, see decision 4 |
| `@see core.gain` | Related declaration, repeatable |
| `@tags gain, volume` | Search terms, not structural roles |

Recognize tags at the start of logical documentation lines, not embedded in prose. Named entries require a
colon after the complete name; trim edges, preserve internal whitespace. No `@tparam`, type declarations or
JSDoc `{type}` syntax. The consumer disambiguates parameters from its declarations. Keep member kind and ID
separate: `envelope.ahdsr` has both `@param Gate:` and `@output Gate:`. Match canonical IDs exactly, never
by position or guessed sanitized names. Keep display spelling and language-specific lookup separate.

**3. Admonitions.** `@warning Realtime safety: Never allocate on the audio thread.` uses an optional title.
Only a first-line colon followed by whitespace separates title from text, not `::` or `://`. Same for hints.
No bracket titles, nested tags or indentation-based syntax. Keep complex nested good/bad examples in fluent
builders (notably `heap`). Preserve existing titled admonitions and their order through export.

**4. Examples.** Require single backticks for single-line code and triple backticks for multiline code.
Allow a language identifier on the opening multiline fence. Store code without delimiters, with the language
separate. No tag interpretation inside examples, including graph IDs that look like tags. Diagnose missing
or unterminated delimiters. Preserve multiple examples; do not silently discard all but one in adapters.

````cpp
/** @node core.gain
 *  @brief Applies a gain factor with smoothing.
 *  @description The gain is specified in decibels.
 *
 *  @param Gain: The gain in decibels.
 *  @param Smoothing: The smoothing time in milliseconds.
 *  @param ResetValue: The initial gain after reset.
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

Illustrative parser output, not a frozen wire schema. Pin the exact schema and fixtures in J-A before J-C:

```json
{
  "description": "Applies a gain factor.",
  "parameters": [{"id": "Gain", "description": "The gain in decibels."}],
  "admonitions": [{"type": "warning", "title": "Headroom", "description": "Avoid clipping."}],
  "examples": [{"code": "core.gain[Gain:-6]"}],
  "tags": ["gain", "volume"]
}
```

## Decisions 5-8 - Binding and diagnostics

**5. Identity.** Use public names, not implementation type spellings. Extraction directives are the first
meaningful content of a `/** ... */` block. Accept the directive on the opening line or after a newline.

| Directive | Identity |
|---|---|
| `@node core.gain` | Qualified factory path |
| `@class PolyData` | Public SNEX class |
| `@method Math.abs` | Shared overload help |
| `@method Math.abs(float)` | Specific overload |
| `@field PrepareSpecs.sampleRate` | Public field |
| `@namespace Math` | Namespace |

Use exact overload, then shared method, then existing fallback. Treat the identity as opaque in the parser.
Generate lookup signatures from registered type metadata at binding time. Normalize insignificant whitespace
consistently, retain significant type distinctions, and diagnose ambiguous matches. Reuse the type traversal
in `hi_snex/snex_docs/OpenAPI.h::overloadSuffix` without changing exported operation IDs. Do not extend
`Callable::parseSignature`: it expects a return type and a limited argument vocabulary and count.

**6. Automatic attachment.** Bind by public identity during finalization, independent of builder call order.
No per-node documentation registration. Explicit fluent scalar fields win silently over extracted text;
missing fields use extracted help. Append collections in stable order, deduplicating related links and tags.
Keep programmatic helpers such as `withVectorMath`, exceptional nested admonitions and typed builders.
Merge generic callback help with node-specific behaviour without replacing the real overload signature.
Preserve generated ranges, units, defaults and native availability independently of the prose. An explicit
`withJavadoc()` convenience, if needed, uses the same parser and merge path, not another storage format.

**7. Graph inheritance.** An explicit `@param` wins. Otherwise direct `<=>` inherits target help recursively;
for multiple matched targets use the first. Stop at transformations, ordinary `=>` and raw connections. Do
not copy downstream time help onto a frequency input. Guard cycles and unresolved links during recovery.
Resolve against the linked public interface, not just factory names. Never alter range/default/unit matching.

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

`@stage.Vo` should offer `Volume` with the authored text. Removing `@param` should expose the matched
`Gain` help when available. A `using` prototype remains reusable; a `define` placement requires `@`.

**8. Diagnostics.** Use `UriError` and original source locations, not a parser strictness switch. Return
recoverable entries alongside warnings. Retain the offending name/tag span through delimiter stripping,
multiline normalization and preprocessing. Both syntax and semantic checks report issues independently of
consumer policy. Plain `//` and `/* ... */` descriptions are never tag-validated. Structured `/** ... */`
comments get live warnings by default. Documentation must never block user compilation or trigger DSP rebuilds.

| Problem | Detection and policy |
|---|---|
| Unknown tag, malformed name, duplicate entry, bad example | Parser warning; builtin caller may escalate |
| Invalid object shape or unsupported data | Schema conversion fails without partially writing output |
| Unknown member or ambiguous binding | Binder warning; reject invalid builtin annotations at verification |
| Unresolved `@see` | Report at binding; warning unless promoted by caller |
| Duplicate extraction identity | Generator error, never last-writer-wins |
| Missing docs | Builtin coverage report; silent in user code |

## Decisions 9-13 - Serialization, tools and rollout

**9. Generic serialization.** Add to `hi_tools/hi_tools/ValidatedJSON.{h,cpp}`:

```cpp
Result writeValueTree(ValueTree& target, const var& inputData);
Result readValueTree(var& target, const ValueTree& inputData);
```

- Validate against the same schema in both directions. Use temporaries and publish only on success.
- Preserve authored data, including explicit defaults. Never materialize absent optional properties. Use
  input presence, not evaluated default values, to decide what to emit. Preserve the supported primitive
  types and enum spellings. Reject functions, buffers and other unsupported values explicitly.
- Scalars are properties. Nested objects become named children. Use explicit named collection containers
  with ordered child records for object arrays. Keep supported primitive arrays as native array properties.
  Preserve absent vs empty vs singleton where allowed by the schema. No flattening options or magic keys.
- Traverse actual inputs alongside metadata: array evaluation reuses child metadata. Respect `ScopedEvaluator`
  lifetimes and reentry rules. Do not leak evaluated data across calls or share mutable evaluation across threads.
- Binary ValueTree round trips are authoritative. XML is for inspection; do not rely on XML attribute type
  inference or silently lose array values. Keep documentation concerns out of the generic converter.

**10. Hizywizard discovery.** Standalone JUCE console app in `tools/hizywizard/`, Projucer project, separate
SNEX and scriptnode Hizyfiles. Share JUCE, parser, UriError, schema and Zstd infrastructure without linking
the SNEX compiler, node catalogue or backend. No Doxygen, Python or C++ semantic parser needed to run it.

```ini
# Example at repository root; adjust ROOT_DIR for configs kept under tools/hizywizard/.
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

Resolve ROOT_DIR relative to the config file, never the caller's working directory. Support explicit files,
directories, wildcards, comments, `=` and `+=`. Keep the initial option set small. Scan marked comments in
all configured sources, including inactive branches. No macros, condition evaluation or association with the
next declaration. Ignore markers inside strings, raw strings, ordinary comments and unmarked structured docs.
Sort deterministically by identity. No timestamps, absolute paths or filesystem-order-dependent data.
Keep file/line diagnostics for authors. Check coverage separately against registrations for the actual build;
a missing optional factory in one build does not invalidate the extracted documentation.

```sh
hizywizard -g
hizywizard Hizyfile
hizywizard Hizyfile --output:Documentation.json
hizywizard Hizyfile --validate
hizywizard Hizyfile --check
```

`--validate` checks without writing. `--check` compares expected and existing output without rewriting;
report stale/missing files and fail. Generated resources travel with the source. Normal builds must not run
the generator. Include generated C++ through the existing guarded unity builds, not as separate project sources.

**11. Resource lifecycle.** Use `ValueTree::writeToStream()` and Zstd from day one. Model loading on
`ApiHelpers::getApiTree()` in `hi_scripting/scripting/api/ScriptingApiObjects.cpp`, but decompress before
`ValueTree::readFromData()`. One lazy, immutable, indexed database per catalogue. Initialize off the audio
thread. Check decompression, tree validity, version and duplicate identities before publishing. One integer
resource version; reject incompatible data with a regeneration diagnostic. No old resource readers, hot reload
or background loading. The resource version is independent of scriptnode catalogue JSON and SNOB versions.
Live user comments use the current analysis report, not this cache.

**12. Outputs.** Select by extension. `.bin` is the compressed tree, `.cpp` embeds those bytes and size,
`.json` is schema-shaped documentation data, `.xml` is the readable tree. No Markdown file export. Markdown
in help remains supported. Hizywizard JSON is not OpenAPI. Enriched exports stay with the owning consumers:
`snex_compiler --export-api` uses `ValidatedJSON::OpenAPI` and `hi_snex/snex_docs/OpenAPI.h`; scriptnode
exports the enriched catalogue. Future project OpenAPI needs compiler-resolved signatures, not parsed prose.

**13. Order and scope.** Complete J-A, then J-C, then J-B. Exercise existing documentation before bringing
the parser into live editors. J-A and J-B should be independently implementable without further design
interviews. Stop for new semantic conflicts or failed gates. Coordinate J-C project setup, pilot review and
build checks with the maintainer. Leave HiseScript entirely out of scope.

## Implementation and exit criteria

### J-A - Foundation

- [ ] J-A.1: Implement the generic conversions. Add tests alongside existing ValidatedJSON tests and expose
  focused coverage through an allowed SNEX test target where needed. Do not weaken existing validation.
- [ ] J-A.2: Define shared keys, documentation schema, parser, diagnostic spans and typed accessors in `hi_tools`.
  Include implementation files via module unity sources. Keep test registration out of headers.
- [ ] J-A.3: Add parser and projection fixtures independent of editor UI and builtin registrations. Validate
  descriptions, examples, admonitions, exact names and separate member kinds after JSON -> tree -> JSON.

Exit: missing vs explicit defaults, supported primitive arrays, nested arrays of records, absent/empty/singleton
collections, malformed trees, unsupported values, unchanged targets on failure and repeated evaluations pass.
Cover explicit/mixed paragraph styles, names with spaces, URLs and `::`, fenced `@warning` code, multiple
examples, plain comments, malformed tags, recovery and original locations. No consumer behaviour changes.

### J-C - Builtins and migration

- [ ] J-C.1: Set up Hizywizard and both configurations. Verify deterministic generation, path handling, disabled
  branches, false markers, duplicate identities, warnings-as-errors, stale checks and corrupt/versioned data.
- [ ] J-C.2: Implement automatic binding and fluent merge in `hi_snex/snex_docs/Helpers.{h,cpp}` and the
  scriptnode documentation layer under `hi_dsp_library/node_docs/`. Keep registration and prose independent.
- [ ] J-C.3: Snapshot existing SNEX OpenAPI before changes. Pilot a generic class, overloaded methods and
  `heap` with nested fluent examples. Compare structured exports, completion and hover. Preserve operation
  IDs, generic and concrete signatures, backend availability and docs-off behaviour. The historical baseline
  is 33 entries, 249 operations and 56 fields, not a hardcoded release gate.
- [ ] J-C.4: Pilot `fx.reverb`, `control.xfader` and `envelope.ahdsr`. Verify both process overloads, property
  choices, shared callback help and distinct Gate input/output documentation. Preserve the Width review hold.
  Extend `metadata::Documentation`, renderer and `CatalogueJSON.cpp` for richer fields. Review catalogue
  versioning before changing the v3 wire contract; do not confuse it with the resource version.
- [ ] J-C.5: After pilot review migrate remaining reviewed SNEX prose to implementation or registration comments.
  Keep programmatic metadata, overload exceptions and `snex_docs_NodeLibrary.cpp` projection. Verify fallback
  and legacy readers before retiring any existing text source. This step is not roadmap C5 bulk website import.

Exit: controlled export comparisons show no unexplained changes or dropped documentation. Exercise docs-on
and docs-off paths independently (`HISE_INCLUDE_SCRIPTNODE_METADATA`, `HISE_INCLUDE_SCRIPTNODE_DOCS`,
`HISE_INCLUDE_SNEX_API_DOCS`). No new prose in stripped builds, no DSP, ABI or callable behaviour changes.
Keep project DLL and frontend defaults. Review generated resources and verify clean regeneration.

### J-B - Live SNEX and graph authoring

- [ ] J-B.1: Extend existing declaration comment capture in `hi_dsp_library/dsl/dsl_Parser.cpp`, `GraphAST.cpp`
  and `dsl_Model.cpp`. Preserve plain descriptions, existing node Comment property behaviour, source offsets,
  graph isolation, aliases, template scope and recovery. Do not rescan arbitrary document text for symbols.
- [ ] J-B.2: Bind public parameter descriptions, resolve decision 7 and project to the shared graph completion
  and hover paths, including user-defined receivers. Keep factory help, exclusive candidates and edit spans.
- [ ] J-B.3: Attach user SNEX class, field, method and function documentation via existing diagnostics and symbol
  metadata. Reuse `hi_snex/snex_components/snex_GraphCompletion.cpp`, `snex_DebugTools.cpp` and shared
  ordinary SNEX providers as applicable. Keep MCL and LSP as thin frontends; no extra analysis timer or LSP.
- [ ] J-B.4: Publish documentation warnings through existing debounced diagnostics with precise locations. Verify
  edits refresh descriptions without F5. F5 remains the explicit DSP compilation boundary. Retain graph
  feature guards and ordinary SNEX fallback. No HiseScript changes.

Exit: compare embedded and LSP help for documented and undocumented declarations, `@stage.Vo`, multi-target
and nested matches, transformations, unresolved symbols, overloads, live edits and malformed comments. Ensure
no unrelated completion items, stale descriptions or new compilation failures. Maintainer verifies live UI.

## Verification and handover

Follow `CLAUDE.md` and the [interactive handoff](INTERACTIVE_GRAPH_HANDOFF.md). No agent HISE builds or
HISE unit tests, Git, deployment or delegation without explicit approval. The maintainer handles Projucer,
Hizywizard builds until a separate workflow is approved, HISE builds, live acceptance and stripped build
configurations. Preserve maintainer changes and do not touch `tools/snex_compiler/graph_tests/clone.snex`.
Use permitted playground checks as appropriate, including `python3 tools/snex_playground/buildandtest.py --no-cdb`.
For focused Debug compiler checks on macOS, from `tools/snex_compiler` avoid the default deployment step:

```sh
python3 -B -c 'import buildandtest as b; raise SystemExit(b.run(b.debug_build()[0], False))'
PATH="$PWD/Builds/MacOSX/build/Debug:$PATH" python3 -B test_lsp.py
```

Record results, remaining maintainer checks and deliberate differences at each handover. Never overwrite the
independently deployed Release Zed executable. Do not mark implementation complete on documentation alone.
