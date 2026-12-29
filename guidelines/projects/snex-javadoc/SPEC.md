# Standing requirements - snex-javadoc

## Established requirements

### Execution and ownership

- J is agreed design, parked and not implemented. Resume only after `snex` completes review R, not merely D/E compilation. Recheck editor assumptions then. Execute J-A -> J-C -> J-B: prove the format without consumers, migrate builtins under comparison, then bind live comments. Stop for semantic conflicts or failed gates. Decisions 1-13 are contracts, not milestone numbers.
- `snex-api-catalogue` owns registration, OpenAPI and publishing. `snex-scriptnode-metadata` owns structural facts and C5 bulk website migration. H5 in `snex-interactive-graph` owns embedded editor behavior, not a second binder. No publishing dependency.
- Leave HiseScript, its generator, XmlApi resources and editors untouched. No user-project OpenAPI, new presentation tools or Markdown file export. Never derive types, signatures, defaults, ranges, units, routing, callback behavior or capabilities from prose. No audio-thread work or static registration order dependencies.

### Generic projection (decision 9)

- Validate into temporaries and publish only on success. Use actual input presence, not evaluated defaults. Keep explicit defaults, primitive types and enum spellings. Scalars and primitive arrays are properties; objects are named children; record arrays use named containers with ordered children. Never flatten.
- Traverse actual array items alongside reused metadata. Respect `ScopedEvaluator` lifetimes and reentry; retain no evaluated state across calls and share no mutable evaluation across threads. Explicitly reject unsupported values. No documentation-specific keys or weakened validation.
- Binary ValueTree round trips are authoritative. Inspection XML must not drop arrays or be used to infer property types.

### Shared language (decisions 1-4)

- `hi_tools` owns `JavadocParser`, shared keys and spans. Emit a JUCE `var`, original locations and `UriError` findings independently of ValidatedJSON, consumer policy and language. A separate schema checks shape; a typed `Documentation` view reads the projected tree for generated and live records.
- First paragraph is `description`, later paragraphs `details`. Support `@brief`, implicit details and `@description` (alias `@details`), including for members. Strip delimiters and conventional stars while preserving Markdown, paragraph breaks and relative indentation. Wrapping and indentation do not set scope. Recognize tags only at logical line starts.
- Require a colon after the entire trimmed name, preserving internal spaces (`@param Freq Ratio: text`). Use `@param` for arguments, template and public parameters; also support `@member`, `@property`, `@output`, `@callback`, `@returns`, repeated `@see` and comma-separated `@tags`. Keep kind plus exact canonical ID: `@param Gate:` differs from `@output Gate:`. Separate display spelling from lookup. No `@tparam`, type declarations, JSDoc types, positional matching or sanitized guesses.
- `@property` names non-automatable properties; `@output` names modulation outputs. Tags aid search, not structural roles. Consumers resolve meaning and parameter order against declarations.
- Keep repeated `@warning` and `@hint` in order. Only a first-line colon followed by whitespace separates an optional title from its body, not `::` or `://`. No bracket titles or nesting. Keep complex examples fluent.
- Require single backticks for one-line `@example` and triple fences for multiline code. Store optional fence language separately and code without delimiters. Preserve all examples through adapters, never parse tags inside, and diagnose missing or unterminated delimiters.

### Recovery and policy (decision 8)

- Preserve offending tag/name spans through stripping, normalization and preprocessing. Return recoverable entries with warnings for unknown tags, malformed names, duplicates and bad examples. Binders report unknown members, ambiguity and unresolved `@see`.
- Builtin verification rejects invalid annotations; callers may promote warnings. No parser strictness switch. Missing builtin help is coverage, not a user warning. Plain `//` and `/* ... */` remain descriptions without tag validation. Structured `/** ... */` comments warn by default; never block user compilation or cause DSP recompilation.

### Builtin discovery and resources (decisions 10-12)

- Hizywizard shares parser, schema, UriError and Zstd, not compiler, catalogue or backend. No Doxygen, Python or semantic C++ parser. Scan inactive branches without evaluating macros or attaching the next declaration. Ignore strings, raw strings, ordinary comments and unmarked blocks. Reject duplicate identities and compare coverage separately against build-specific registrations.
- Sort by identity without timestamps, absolute paths or filesystem-order effects. Use guarded unity includes for generated sources, not separate project sources or normal build generation.
- Compress `ValueTree::writeToStream()` output with Zstd. Decompress before `ValueTree::readFromData()`. Validate corruption, tree, integer resource version and unique identities before publishing one immutable index per catalogue. No old readers, hot reload or background loader. Resource version is unrelated to catalogue JSON or SNOB. Live help uses reports.
- `.bin` is the compressed tree, `.cpp` embedded bytes and size, `.json` schema data and `.xml` inspection. These are not a second catalogue or OpenAPI. Keep `snex_compiler --export-api` with `ValidatedJSON::OpenAPI` and `hi_snex/snex_docs/OpenAPI.h`. Scriptnode exports its own enriched catalogue.

### Identity and merge (decisions 5-6)

- The first meaningful content of a marked C++ block, on the opening or following line, names the public declaration: `@node core.gain`, `@class PolyData`, `@namespace Math`, `@field PrepareSpecs.sampleRate`, `@method Math.abs` or `@method Math.abs(float)`. The parser keeps identity opaque.
- Resolve exact overload before shared method then fallback. Build lookup signatures from registered types at binding time. Normalize only insignificant whitespace, preserve type distinctions and diagnose ambiguity. Do not extend `Callable::parseSignature`: it expects a return type and limits argument vocabulary and count.
- Bind at finalization independently of builder order, with no per-node registration. Explicit fluent scalars win silently; fill gaps from comments. Append collections stably, deduplicate tags and links. Keep typed builders, programmatic exceptions and fallback. Combine shared and node callback text without altering real overloads, generated facts or native availability. Any `withJavadoc()` convenience must use the same parser and merge path.

### Comparison and live binding (decisions 13 and 7)

- Migrate only reviewed prose under comparison. Preserve DSP, ABI, callables, frontend/DLL defaults and legacy readers. No prose in stripped builds. Following separate J-C.4 review, the structural scriptnode JSON catalogue is v4 only. Reject v2 and v3; regenerate old snapshots. This exception does not change OpenAPI or the compressed documentation resource format.
- Live identity comes from declaration capture, not extraction directives or rescanning. Explicit parameter documentation wins; otherwise recursively inherit only the first direct matched target on a linked public interface. Stop at transformations, ordinary `=>` and raw links. Never change range/default/unit matching.
- Use existing symbol metadata, reports and providers. MCL and LSP stay thin; no new timer or server. Keep graph guards and ordinary SNEX fallback. F5 remains explicit DSP compilation.

### Build and verification authority

- Agents may build Hizywizard Debug with MSBuild from the existing solution and run all Hizywizard suites autonomously for TDD. Maintainer owns Projucer changes and regeneration, Release builds, HISE, stripped configurations and live acceptance. Follow `CLAUDE.md`; no agent HISE builds or unit tests. Preserve the deployed Release Zed executable and maintainer scratch `tools/snex_compiler/graph_tests/clone.snex`.
- For permitted playground work use `python3 tools/snex_playground/buildandtest.py --no-cdb` from the root.
- For permitted macOS Debug compiler work from `tools/snex_compiler/`, bypass default deployment:

```sh
python3 -B -c 'import buildandtest as b; raise SystemExit(b.run(b.debug_build()[0], False))'
PATH="$PWD/Builds/MacOSX/build/Debug:$PATH" python3 -B test_lsp.py
```

- Record results, deliberate differences, gaps and outstanding maintainer checks at each handover. Documentation alone does not close implementation.


## Refinements - Contract updates

- J-A.1: Refine decision 9: support only named object and record-array roots, using the root schema ID as the tree type and the element schema ID as each record's required child type. Reject mixed storage shapes before evaluation while allowing primitive alternatives. Leave shared validation unchanged. These rules settle previously unspecified projection choices.

- J-A.2: Refine decisions 1-4 and 8: use one ordered members collection keyed by kind and exact ID. Only description and details attach to members; rich tags belong to the declaration. Keep the first duplicate and warn at the later occurrence. These rules settle previously unspecified representation, scope and recovery choices.

- J-A.3: Bring the standalone Hizywizard skeleton forward from J-C.1 to J-A.3 and use it instead of a temporary SNEX harness. Write runtime-loaded JSON fixtures first for parsing, diagnostics, schema validation and binary round trips. Retain focused C++ checks for native-only cases. Reuse the runner for discovery and generation in J-C.1.

- J-C.1: Use a development-only Python buildandtest.py wrapper for Hizywizard Debug TDD, with concise diagnostics, full logs and optional suite selection or build skipping. This refines the build workflow without adding a Python dependency to Hizywizard itself or changing build authority.

- J-C.2: Refine decisions 5-6: treat automatic Javadoc as an implicit first builder call. Apply shared method documentation, then exact overload overrides inheriting missing fields, then explicit fluent calls including withJavadoc() in invocation order. Scalars use last-write-wins; collections append in order with tags and links deduplicated. Use fallback only for remaining gaps. This supersedes any blanket fluent precedence over explicit withJavadoc() calls.

- J-C.2: Keep isolated binding tests in Hizywizard and real catalogue integration tests in snex_compiler. This settles the previously unspecified binding test harness split.

- J-C.2: Use Debug snex_compiler --test-javadoc to exercise real metadata builders with injected synthetic resources generated by Hizywizard. Default to production resources without modifying global state or the embedded catalogue. Compare OpenAPI against a pre-change baseline for byte parity before prose migration. This refines the integration verification procedure.

- Project: Only /** ... */ comments qualify for automatic public documentation and node Comment attachment in live graph and SNEX code. Apply this policy globally in TokenIterator rather than individual subclasses. This supersedes plain-comment attachment under decisions 7 and 8 without changing direct shared parser support for plain descriptions.
