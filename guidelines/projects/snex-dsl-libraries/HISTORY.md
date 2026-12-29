# snex-dsl-libraries history


## L0 - Review architecture and define the resolution contract

### Implementation reflection

#### Discoveries

- ProjectInventory tracks artifacts, not private sources. Reuse project selection but track source edges and lookup candidate changes separately.
- Existing graph analysis normalizes and Diagnostics::inspect registers objects. Declaration indexing needs an earlier stopping point.

<!-- end implementation reflection -->

- accepted: Review architecture and define the resolution contract

- Trace project context, preprocessing, same-source imports, graph expansion and editor snapshots. Define a shared contract for source identity, scope, version selection, dependencies, invalidation and original file ranges. Keep filesystem work outside the graph compiler.
- Decide whether bare imports select the latest numeric version, how mixed versioned and unversioned entries are handled, and whether partial selectors such as `:1.5` are worthwhile.
- Decide whether private implementation trees need separate version directories beyond versioned entry files and relative includes.

- Investigate sharing project discovery and dependency tracking with `snex-compiler-usability`. Coordinate with the planned metadata C6 inventory and external editor L6 project context when available. Neither native catalogue completion nor MIR program reuse is a prerequisite.

### Acceptance

- Record selector decisions, ownership and fixtures for the same project in HISE, CLI and language services. Show how a library stays distinct from a published `project.*` processor. Define an in-memory fixture interface so L1 and L2 can proceed independently.


## L1 - Discover project libraries and resolve versions

### Implementation reflection

#### Discoveries

- Recording misses as well as successful lookups lets a replacement snapshot detect repaired imports and newly installed bare winners without invalidating unaffected pins.
- HISE reuses backend sessions and rootDirectory can mean Scripts or Networks. Obtain the current file handler root at analysis time rather than caching the session creation directory.

#### Follow-ups

- HISE graph loading calls the DSL compiler separately after diagnostics. Carry the same resolved declarations into both paths at L3-L5; checklist also tracks build, export and language service consumers.
- Provider initialization now requires a single authoring thread. If future editor work fans out requests, resolve once and pass the retained snapshot to workers.

<!-- end implementation reflection -->

- accepted: Discover project libraries and resolve versions

- Index project-local entry files, directory-private siblings and relative includes. Derive IDs and numeric versions from filenames. Track resolved dependencies and invalidate affected consumers on source changes.

### Acceptance

- Run discovery and version resolution with no DSP compiler available.
- Test equivalent file and directory layouts, private helpers, duplicate identities, missing pins, unversioned files and L0 selector decisions. Verify relocation and same-version overwrite without executing DSP or publishing helpers.


## L2 - Parse library blocks and bind imports, namespaces and exports

### Implementation reflection

#### Discoveries

- Trailing // comments on directive lines could consume the following line. The extraction fixture exposed this and now covers the scanner fix.
- Structural shorthand such as frame is DSL syntax, while oversample requires catalogue wrapper metadata. Name binding can consult metadata without compiling DSP.
- The builtin catalogue already owns fx and filters. The old example collided with both, so it now imports filters as impl and exports the namespace as shaping.

#### Follow-ups

- Binding deduplicates by shared declaration object. L3 should reuse one bound interface per resolved block within a snapshot, including when a pin and a bare import select the same release.

<!-- end implementation reflection -->

- accepted: Parse library blocks and bind imports, namespaces and exports

- Extend existing block handling for implicit and explicit IDs. Bind qualified paths, selective imports, aliases, local shadowing, namespaces and explicit or wildcard exports against in-memory declarations. Preserve definition and use ranges.

### Acceptance

- Bind imports against indexed declarations without compiling DSP. Verify that unused templates remain uninstantiated even when all public names are visible.
- Show equivalent qualified and unqualified lookup, alias isolation and non-transitive imports. Fail missing imports at the import site and ambiguous uses at the use site regardless of order. Preserve existing same-source node and factory syntax.
