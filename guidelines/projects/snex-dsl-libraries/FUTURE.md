# Outstanding work - snex-dsl-libraries

See [SPEC.md](SPEC.md) for proposed semantics and the [original proposal](../../proposals/snex-dsl-libraries.md) for motivation. L4 retains the original `library-proof` scope and pending interview. No implementation or acceptance is implied.

## L0 - Review architecture and define the resolution contract

- Trace project context, preprocessing, same-source imports, graph expansion and editor snapshots. Define a shared contract for source identity, scope, version selection, dependencies, invalidation and original file ranges. Keep filesystem work outside the graph compiler.
- Decide whether bare imports select the latest numeric version, how mixed versioned and unversioned entries are handled, and whether partial selectors such as `:1.5` are worthwhile.
- Decide whether private implementation trees need separate version directories beyond versioned entry files and relative includes.

- Investigate sharing project discovery and dependency tracking with `snex-compiler-usability`. Coordinate with the planned metadata C6 inventory and external editor L6 project context when available. Neither native catalogue completion nor MIR program reuse is a prerequisite.

### Acceptance

- Record selector decisions, ownership and fixtures for the same project in HISE, CLI and language services. Show how a library stays distinct from a published `project.*` processor. Define an in-memory fixture interface so L1 and L2 can proceed independently.

## L1 - Discover project libraries and resolve versions

- Index project-local entry files, directory-private siblings and relative includes. Derive IDs and numeric versions from filenames. Track resolved dependencies and invalidate affected consumers on source changes.

### Acceptance

- Run discovery and version resolution with no DSP compiler available.
- Test equivalent file and directory layouts, private helpers, duplicate identities, missing pins, unversioned files and L0 selector decisions. Verify relocation and same-version overwrite without executing DSP or publishing helpers.

## L2 - Parse library blocks and bind imports, namespaces and exports

- Extend existing block handling for implicit and explicit IDs. Bind qualified paths, selective imports, aliases, local shadowing, namespaces and explicit or wildcard exports against in-memory declarations. Preserve definition and use ranges.

### Acceptance

- Bind imports against indexed declarations without compiling DSP. Verify that unused templates remain uninstantiated even when all public names are visible.
- Show equivalent qualified and unqualified lookup, alias isolation and non-transitive imports. Fail missing imports at the import site and ambiguous uses at the use site regardless of order. Preserve existing same-source node and factory syntax.

## L3 - Resolve cross-version friendship and incremental composition

- Connect L1 and L2. Resolve `import :1.5.0 as previous;` against the enclosing logical library. Preserve defining scopes, permit same-library private access and limit wildcard forwarding to public names.

### Acceptance

- Check that aliases and forwarded names retain the defining library identity and resolved version, including private templates reached through friendship.
- Test explicit replacement over wildcard exports, conflicting forwards, side-by-side versions and unchanged lexical bindings. Reject friend access by unrelated or downstream consumers. Report real dependency cycles with files and versions, not legitimate earlier-version imports.

## L4 - Expand cross-file DSL templates and prove library compatibility

- Before implementation, compare L0-L3 with `snex-compile-performance` work on repeated registration, unused libraries and depth scaling. Record which context owns declarations, when specializations are created and how L4 and L5 will use the same lookup rules. Reconcile available changes without waiting for the entire project.
- Expand imported declarations through the graph pipeline. Bind template arguments at the call site and preserve definition provenance and independent placement identities.

- Start with the single-file `analog.snexlib` example, then move its public block to `analog/analog.snexlib` and its private `<filters>` block to `analog/filters.snexlib`. Allow the helper to omit its explicit block ID after the move.
- Compile `mylib` versions `1.5.0` and `1.5.1` side by side using version-qualified imports and aliases. Exercise private template reuse between versions, wildcard forwarding and explicit replacement of an exported declaration.
- Repeat the proof after transferring the library to a second project. Establish the naming, visibility and compatibility model before introducing SNEX type generation.

### Acceptance

- Compare an imported template against the same local template. Add unused exports and check instantiation counts, not just wall time. Verify distinct results for two versions with identical template names and arguments, then replace one version in place and verify fresh results.
- Moving `analog` from a file to a directory requires no consumer source changes and preserves generated graph behavior. `import analog;` exposes `Saturator`, not `Drive`.
- Version `1.5.0` defines private `myNodeT<T> = core.gain -> T`, exports `myNode = myNodeT<math.add>` and exports `meter = math.abs`. Version `1.5.1` imports `:1.5.0 as previous`, defines `myNode = previous::myNodeT<math.clear>`, forwards `previous::*` and explicitly exports `myNode`.
- Compile the following consumer with only the intended stage changing from `math.add` to `math.clear`; `meter` remains forwarded.

```snex
import mylib:1.5.0 as old;
import mylib:1.5.1 as current;
using OldChain = old::myNode;
using NewChain = current::myNode;
```

- Reject external access to `old::myNodeT` despite the newer implementation's friend access.
- Obtain the same results after transferring the library to a second project.

## L5 - Compose wrapped SNEX nodes across library boundaries

- Resolve private quoted includes, wrapped nodes and parameter blocks. Define handwritten version selection and test `#include <nlib>` with an exported node type. Exercise voice specialization and independent placements.
- Explore which self-contained DSL compositions could become SNEX types with the exporter owner. Generating new SNEX types from graphs is a follow-up, not a release requirement.

### Acceptance

- Compile the SPEC example with `N1` public and `N2` private inside `Both`. Exercise both graph and handwritten consumers and verify independent state, parameter bindings and rejection of direct consumer access to `N2`.

## L6 - Preserve source locations for diagnostics, navigation and debugging

- Share resolved symbols, source ranges, Javadoc and dependency invalidation with embedded and external language services. Coordinate editor-specific presentation with `snex-external-editor`. Consider release notes on entry blocks.

### Acceptance

- Check completion, hover and go-to-definition against visibility and version selection. Trace a diagnostic and an interpreter breakpoint into the correct implementation file and placement. Verify a same-version edit refreshes dependent diagnostics and help.

## L7 - Verify end-to-end reuse and publish library examples

- Publish runnable examples and update the graph DSL, pipeline and compiler documentation alongside supported behavior. Record focused CLI checks and maintainer-run HISE evidence.

### Acceptance

- Transfer the example asset to a clean project. Compare graph and handwritten processing with local equivalents, including a pinned earlier release. Reload the exported consumer without library sources or an additional library SNOB. Verify no private helpers appear in project discovery.
- Document supported syntax, unsupported cases, vendor compatibility responsibilities and outcomes of L4-L6 checks. Do not claim generated DSL types or global library support.
