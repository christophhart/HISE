# L0 - Source library resolution contract

Design for L1-L7, not a description of shipped syntax. The four selector and layout decisions below
are the L0 interview outcome. The remaining interfaces specify behavior, not mandatory C++ types.
See [SPEC](../SPEC.md), [graph DSL](../../../snex/graph-dsl.md) and [pipeline](../../../snex/graph-pipeline.md).

## Selection decisions

- Bare imports select the sole unsuffixed entry or the greatest installed numeric (major, minor, patch)
  tuple. Thus 1.10.0 beats 1.9.9. A new release can change sound on the next compilation.
- Reject mixed unsuffixed and numbered entries for one logical ID in one scope, even for pinned lookup.
  Report both paths. Also reject duplicate tuples across file and directory layouts. Validate the family
  before selection. Do not silently fall back if the selected source is broken.
- Only exact triples after `:`. Diagnose `:1.5` with an example such as `:1.5.0`. Missing pins fail at
  the import. Pins select installed source, not a frozen copy. Unsuffixed is distinct from 0.0.0.
- No version-directory convention. Keep numbered entry files together. Quoted includes resolve relative
  to the including file, including nested includes. Vendors may choose private subfolders such as
  `v1/N1.snex`; no automatic publishing or lookup by folder version.

## Existing boundaries and handoff

Paths below are repository-relative. These are inspection findings, not new runtime behavior.

- `hi_snex/snex_parser/snex_jit_PreProcessor.cpp` collects active blocks with `originalIndices` and
  checks inactive boundaries. `parseInclude` currently consumes `<identifier>` for registered libraries.
  L2 needs a distinct library block kind, not another non-parameter graph: `resolveBlocks` currently
  counts non-parameter blocks for single-network validation. L5 preserves builtin includes and separates
  source includes before builtin registration. Handwritten pin syntax belongs to L5.
- `snex_jit_DiagnosticsParser.cpp` (`Diagnostics::inspect`) creates a compiler and registers objects.
  `snex_jit_SourceAnalysis.cpp` (`Report::resolveBlocks`) pairs markers and parameters, can inspect
  inherited setters and supplies `embeddedNodes` to each graph. Reuse block extraction and declaration
  facts, not a full diagnostics invocation per library. Defer compiler-dependent checks to actual use.
- `hi_dsp_library/dsl/dsl_Compiler.{h,cpp}` borrows wrapped node metadata via `Input::available`.
  `processGraph` extends only a local catalogue, validates and normalizes even in analysis; compilation
  continues to network writing. Keep that wrapped-node path. L2 needs parsing and binding that stop
  before normalization. Pass immutable source declarations separately, not fake metadata nodes.
  Keep AST internals private and filesystem, hi_snex and editor dependencies out of the DSL module.
- L4 expands reachable definitions into fresh placements. Resolve body references in the defining
  environment and actual template arguments in the caller. Carry defining symbol identity into any
  specialization lookup alongside arguments and relevant compiler settings. Never share instance state.
  Reconcile registration and context lifetime with snex-compile-performance at L4, not as an L1 gate.

## Project and snapshot ownership

The host chooses a project and captures source text off the audio thread. A shared SNEX-side source
resolver owns L1 discovery, selection and dependency facts. L2 consumes an in-memory view; L3 connects
them. Discovery needs no catalogue. L2 binding accepts the caller's structural metadata catalogue
for native names, without DSP compilation, MIR reuse, factory loading or SNOBs.

| Adapter | Existing boundary and intended input |
| --- | --- |
| HISE | Use the active file handler root as in `BackendHostFactory.cpp` (`BackendDllManager::loadDll`), not its `loadProjectSnobs` results. Supply the same project to compilation and the embedded session. |
| CLI | `hi_snex/snex_cli/snex_CommandLineRunner.cpp` selects `ProjectContext` from working-directory `project_info.xml`. Inherit it for nested calls. No ancestor search or implicit project from input path. |
| Embedded editor | `hi_snex/snex_components/snex_SnexSessionEditor.cpp` builds `Diagnostics::createReport` on load and delayed edits. Attach the selected project snapshot to the report and completion request. |
| External editor | `tools/snex_compiler/Source/snex_LspDocument.cpp` separates recoverable analysis from strict diagnostics. Both need the same snapshot. [External L6](../../snex-external-editor/FUTURE.md) owns explicit project, then nearest enclosing project, then standalone, plus refresh and presentation. |

Standalone means no project library lookup, not a fallback to the last project. Keep builtins and
same-source imports working. Editors overlay open text by canonical document identity; disk-only CLI
and HISE builds agree with saved snapshots. Do not leak unsaved text between projects or sessions.

Reuse snex-compiler-usability's project context and reverse dependency pattern, not its artifact index.
`hi_snex/snex_cli/snex_ProjectInventory.cpp` groups built mono/poly artifacts. Its edges cannot name
private source files. [Metadata C6](../../snex-scriptnode-metadata/FUTURE.md) projects supplied processor
facts, not source discovery. Never insert `.snexlib` entries into `ProjectInventory`, `projectNodes`,
`ProjectNodeFactory`, the builtin cache or a `project.*` menu. Existing wrapped `project.X` graph-local
metadata is not publication. Only the consuming processor follows normal build and export paths.

## In-memory seam

Conceptual values below are immutable for one request. No absolute host path is a portable import ID.

```text
Snapshot = (projectKey, generation, files: relativePath -> Source, preprocessingInputs)
Source   = (documentId, revision, text)
Span     = (documentId, revision, start, endExclusive)
Family   = (projectKey, discoveryScope, logicalId)
Release  = (Family, numericTriple | unsuffixed)
Block    = (Release, documentId, blockId)
Symbol   = (Block, declarationId)
Request  = (fromBlockOrConsumer, targetId | enclosing, bare | exactTriple, importSpan)
Result   = (targetBlock | diagnostic, lookupDependencies, relatedSpans)

select(request) -> Result
read(documentId) -> Source
include(fromDocument, quotedPath, span) -> documentId | diagnostic
blocks(documentId) -> list of (blockId, headerSpan, bodyText, originalIndices)
```

- L1 tests supply a path-to-text map and exercise selection and includes without parsing bodies. Return
  the expected entry block ID and document; L2 validates that the active block exists exactly once.
  L2 tests supply canned `select` results, texts and block slices keyed by document, without scanning
  a directory. L2 produces scoped declarations, imports, public bindings, use/definition spans and
  diagnostics. L3 traverses the actual resolved edges. Neither side needs a mock DSP compiler.
- Only `DspNetworks/Libraries/` in the selected project supplies public roots. Strip extension and
  numeric suffix before matching `analog.snexlib` or `analog/analog.snexlib` and deriving implicit IDs.
  The matching block is the entry. Other blocks are file-local targets. `analog/filters.snexlib` is
  a sibling target scoped to `analog/`, not a root. Normalize relative paths and reject escapes from
  the library tree. Do not use absolute paths or import spelling to infer friendship.
- Preserve same-source wrapped imports. For library targets search same-file blocks, private siblings
  then project entries; record misses as well as hits. Resolve the family before the selector, never
  retry a missing pin in a wider scope. `:x.y.z` requires an enclosing release and uses its family
  directly. Selective paths and aliases operate on the selected interface, not filesystem names.
- Local declarations shadow imported members. Keep original symbols behind aliases and re-exports.
  Report missing targets at imports and ambiguous members at uses with qualified alternatives.
  Import order cannot break ties. Explicit exports beat wildcard forwards; diagnose remaining conflicts.
  Friendship requires an explicit cross-version import in the same family. Keep access on that edge,
  not on a shared public view. Forward public names only via wildcard. Imports alone never re-export.
- Track active traversal by resolved block, not family; track quoted include recursion by document.
  Distinguish a completed shared dependency from an active cycle. Report the ordered chain of files,
  block IDs, versions and edge spans. `1.5.1 -> 1.5.0` alone is legal.

## Freshness and locations

Record consumer-to-block, block-to-block, document-to-include and lookup-to-candidate-set dependencies.
Refresh on changed text (including same-version overwrites), overlays, preprocessing inputs, added,
removed or renamed candidates and project changes. A previously missing import can become valid;
a bare winner can change without any old file changing. Recheck family validity even for pins.
Invalidate reverse dependents transitively, including diagnostics, help, specialized results and build
freshness. Do not rely solely on timestamps or version strings. Rebuilding the whole affected project
snapshot is sufficient initially. Discard stale asynchronous results; leave unrelated projects intact.

Map both ends of each half-open JUCE character range through the owning block's original index map.
Keep separate import, declaration, use, argument and expansion frames with document identity and
placement ID where applicable. `Compiler::Input::locationAt` maps disjoint expansion offsets to
their original block inputs. Never calculate a foreign line/column from the consumer or key cross-file traces
by a bare offset. Convert to UTF-16 only at the LSP boundary. L6 uses the same frames for Javadoc,
navigation, diagnostics and placement-specific stepping; graph edits must not rewrite shared definitions.

## Consumer checklist

Keep this list current when connecting new consumers. A provider on `Diagnostics::Source` supplies
context, not import binding. Do not equate passing the context with executing library code.

| Consumer and entry point | Current state | Remaining verification |
| --- | --- | --- |
| `snex_compiler` project and nested runners | Nested runners share one `ProjectContext::Ptr`, including its `ProjectInventory::Ptr` and lazy source provider. `project --verbose --agent` reports public IDs and issues separately from nodes. | Direct and nested import diagnostics and standalone isolation covered by `test_project_context.py`. |
| CLI graph conversion, compile/process and test discovery | `CommandLineRunner::prepareGraphFile`, `makeCreateData` diagnostic scan and `getTestNamesFromEnum` pass the provider. | `convert` expands graph libraries with inherited definitions. Handwritten source resolves qualified types for CLI compilation and expansion. L6: check editor and test discovery diagnostics. |
| CLI builds and export | Child runners inherit context. `ProjectBuild::sourceInputs` resolves handwritten libraries before scanning processor dependencies. | L5-L7: check freshness, `exportProject`, raw sessions and `SnexCppConverter` code generation. Generated runners must not rediscover project files. |
| HISE network selection and F5 | `DspNetwork::Holder::getOrCreate` shares the provider and preprocessing scope between diagnostics and `SourceLibraries::processGraph`. | `compileGraphImports` selects the library implementation for local factories. Verify F5 and interpreter selection in HISE. |
| HISE graph and script editors | `BackendSnexObject::getSourceLibraries` queries the current file handler on each analysis, including reused sessions. `SnexSessionEditor` passes it on load and delayed edits. | L5-L6: check `SnexSession::compile`, script objects, overlays, switches, completion and placement debug sessions. No Scripts or Networks folder inference. |
| External language server | Not connected. `LspDocument` owns analysis and strict diagnostics. | L6 with snex-external-editor: select context per document, overlay edits, invalidate both paths together. |
| Unit tests and standalone | Inject memory files via `Diagnostics::Source`; standalone requests have a null provider. | Use memory fixtures for binding and composition. Reserve temporary directories for disk traversal, links, relocation and CLI root selection. |

Copies of `Diagnostics::Source` share a `SourceLibraries::Provider::Ptr`. Call `getOrCreate()` on
its owning authoring thread only. It captures disk contents on first access, not construction.
Pass the initialized snapshot to parallel readers rather than racing the first lookup.
Keep the returned `SourceLibraries::Ptr` (JUCE reference-counted) alive while using borrowed source
text, even after releasing the provider. Create a new provider to refresh. Memory providers use the same resolver without any filesystem access:

```cpp
using namespace snex::jit;
Diagnostics::Source request;
request.sourceLibraries = new SourceLibraries::Provider("fixture", {
    { "analog/analog.snexlib", "entry" },
    { "analog/filters.snexlib", "private" }
});
SourceLibraries::Ptr snapshot = request.sourceLibraries->getOrCreate();
SourceLibraries::Dependencies deps;
auto analog = snapshot->select(deps, {}, "analog");
auto filters = snapshot->select(deps, analog.path, "filters");
```

## L1 resolver example

[SourceLibraries](../../../../hi_snex/snex_parser/snex_SourceLibraries.h) captures `.snexlib` and `.snex`
files below an explicit project root. For memory fixtures supply a project key and paths relative to
`DspNetworks/Libraries`. Use exact case and slash separators. Versions compare decimal components
numerically: `01.0.0` and `1.0.0` denote the same release. `getIssues()` includes unrelated discovery
errors. Check `Target::error` before proceeding. No processor or compiler is needed.

```cpp
using View = snex::jit::SourceLibraries;
View saved(projectRoot);
View::Dependencies deps; // One per consumer, shared across the full traversal.
auto entry = saved.select(deps, {}, "analog");
if (entry.error.isEmpty())
{
    auto filters = saved.select(deps, entry.path, "filters");
    // saved.read(filters) returns null on failure; otherwise text owned by saved.
}
View updated(projectRoot);
bool refresh = saved.isStale(deps, updated);
```

Pass an exact triple as the fourth argument to `select`. For the nlib fixture call
`saved.include(deps, entry.path, "N1.snex")` with the selected nlib entry. The resolver records
successes and misses; the caller must visit each transitive dependency. Replay against the new
snapshot checks lookup outcomes and source text, not timestamps. This is not a file watcher.
Block binding, automatic traversal and editor refresh are later milestones. To run the resolver fixture:

```text
python3 tools/snex_playground/buildandtest.py --test:graph_foundation --solo:source-library-discovery
```

## Shared fixture and expected observations (not executed)

Use the same relative map for memory tests and a saved project `P`:

```text
project_info.xml                               valid project marker
DspNetworks/Networks/Main.snex                  graph importing analog and mylib
DspNetworks/Libraries/analog/analog.snexlib     imports filters as impl; exports Saturator only
DspNetworks/Libraries/analog/filters.snexlib    exports Drive to sibling
DspNetworks/Libraries/mylib.1.9.9.snexlib       exports Stage; private Helper
DspNetworks/Libraries/mylib.1.10.0.snexlib      imports :1.9.9 as old; exports replacement Stage
```

Select P in HISE, run CLI from P, open Main in embedded and external services with P selected. Compare
normalized relative targets, public names, dependency edges and diagnostic spans, not absolute URIs.

1. Bare `mylib` resolves to 1.10.0; `mylib:1.9.9 as old` retains the earlier Stage. Only the later
   release can access the earlier Helper through friendship. No new project processor or SNOB appears.
2. Move analog to the equivalent single-file SPEC fixture. Main is unchanged; Drive is not public.
   Add the directory copy back to provoke a duplicate. Separately test mixing, missing and partial pins.
3. Add 1.11.0: bare moves, pin stays. Overwrite 1.9.9 in place: refresh both direct and transitive
   consumers. Edit the sibling's help and introduce an error there; verify its own file/range and the
   Main use frame. Repeat with an unsaved overlay, then close it and recover disk results.
4. Add a back edge to provoke a real cycle. Remove it and resolve again. Change a nested quoted include
   in the SPEC nlib fixture and verify transitive refresh without publishing N2.
5. Relocate to Q with overlapping IDs and different text. Compare relative selections, isolate revisions
   and verify standalone lookup fails without affecting local wrapped imports. L4-L7 own execution,
   placement, debugger and export evidence; this contract does not claim those checks passed.
