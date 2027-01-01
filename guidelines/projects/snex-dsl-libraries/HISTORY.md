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


## L3 - Resolve cross-version friendship and incremental composition

### Implementation reflection

#### Discoveries

- Private access can borrow locals on the import edge without copying the namespace. Public forwarding and repeated paths retain the same declaration pointers.

#### Dogfooding friction

- To check nested CLI project lookup, compile treated a *.snex input as a literal file. Used process for glob dispatch and compile for direct files; both diagnostics are covered.

#### Follow-ups

- L4 should replace the failed-graph diagnostic fallback with binding before expansion, reconciling context ownership with snex-compile-performance.

<!-- end implementation reflection -->

- implemented: Implemented transitive import resolution, pinned friendship, explicit private re-exports, public-only wildcard forwarding, declaration identity preservation, cycle diagnostics and same-version replacement detection. Passed 32 graph foundation, 58 diagnostics and 17 CLI regression tests. Maintainer sign-off pending.

- accepted: Resolve cross-version friendship and incremental composition

- Connect L1 and L2. Resolve `import :1.5.0 as previous;` against the enclosing logical library. Preserve defining scopes, permit same-library private access and limit wildcard forwarding to public names.

### Acceptance

- Check that aliases and forwarded names retain the defining library identity and resolved version, including private templates reached through friendship.
- Test explicit replacement over wildcard exports, conflicting forwards, side-by-side versions and unchanged lexical bindings. Reject friend access by unrelated or downstream consumers. Report real dependency cycles with files and versions, not legitimate earlier-version imports.


## L4 - Expand cross-file DSL templates and prove library compatibility

### Implementation reflection

#### Discoveries

- Block-local character offsets collide across documents. Disjoint compilation-local ranges allow existing recursion checks and source traces to distinguish definitions without modifying shared sources.

#### Friction

- A second standalone JIT pass lost the CLI project context after successful library analysis. The CLI now reports the SNEX generation boundary during the project-aware scan instead of a misleading unknown import.

#### Follow-ups

- HISE network selection uses the same provider and graph entry point but still needs maintainer verification in the backend. L5 owns handwritten node composition.

<!-- end implementation reflection -->

- accepted: Expand cross-file DSL templates and prove library compatibility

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

### Implementation reflection

#### Discoveries

- The same direct resolver can supply DSL bindings and qualified SNEX type names. A compatibility entry exposed two pinned releases without adding handwritten version syntax.

#### Friction

- Two calls to the same range-based processFrame loop produced a repeated MIR register declaration under O3, also reproduced with plain local SNEX. O0 passed. Used direct mono sample access in the library isolation test.

#### Follow-ups

- Track the local O3 repeated range-loop issue separately. L6 needs original source maps for linked handwritten code. HISE backend network-local factory selection still needs maintainer verification.

<!-- end implementation reflection -->

- accepted: Compose wrapped SNEX nodes across library boundaries

- Resolve private quoted includes, wrapped nodes and parameter blocks. Test `#include <nlib>` with `nlib::N1<NV>` using the [L5 decisions](SPEC.md#l5-handwritten-snex-decisions). Exercise voice specialization and independent placements.
- Explore which self-contained DSL compositions could become SNEX types with the exporter owner. Generating new SNEX types from graphs is a follow-up, not a release requirement.

### Acceptance

- Verify two pinned releases via a DSL compatibility entry, without handwritten version syntax. Reject bare type access and builtin collisions. Check shared private includes, release isolation and cycle diagnostics.
- Compile the SPEC example with `N1` public and `N2` private inside `Both`. Exercise both graph and handwritten consumers and verify independent state, parameter bindings and rejection of direct consumer access to `N2`.


## L5.1 - Export native SNEX namespaces

### Implementation reflection

#### Discoveries

- The parity gate exposed MIR dropping the namespace from template method definitions. A standalone namespaced Foo<float>::set reproduced the mismatch at O0. Preserving the outer class qualification fixed method linkage.
- The raw C++ check also rejected generated index::clamped::getFrom::limit inside a templated method. Reproduced without libraries. A guarded scalar stack avoids that independent index issue without disabling C++ checks.

#### Friction

- Raw consumers require #pragma snexclusive because the generated C++ adapter cannot contain namespaces. Kept the opt-in explicit. Graph-wrapped processing passed without it.

#### Dogfooding friction

- Long generated traces with an early return after each comparison exceeded the 30 second Debug CLI timeout. Counting per-step mismatches instead kept every comparison and completed the O0/O3 parity run in about four seconds.

#### Follow-ups

- Source-level builtin parity does not establish ABI or performance equivalence. Research a source-backed standard library separately before replacing native registrations.
- Copying a span<float, 2> through a templated stack push returned 0 on interpreter vs 3 on JIT. Reproduced with local code and no namespace or library. Track separately from C++ export.
- Two native parity fixture files remain untracked and need inclusion when committing.

<!-- end implementation reflection -->

- accepted: Maintainer signed off native namespace exports including the parity gate and C++ export refinement. Native build of the generated project and manual HISE backend verification remain unverified.

- Implement the [namespace interview](SPEC.md#l51-native-namespace-decisions) for handwritten includes and graph-compiled wrapped nodes. Update the DSL and pipeline guides and runnable examples alongside implementation.

### Acceptance

- Compare a local `midi_stack<span<float, 2>>` with the included version. Exercise two differently named namespaces from one entry, quoted content and private helper isolation. Reject missing and duplicate blocks.
- Verify highest selection, transitive visibility, diamond deduplication, active cycle errors and conflicting providers in one compilation.
- Verify raw inclusion without `#pragma snexclusive`, including C++ header placement, macro expansion, nested namespaces, rejection of shared state and unchanged restrictions on user namespaces.
- Native parity gate: inventory current native SNEX types and document eligibility or a concrete exclusion for each. Recreate every source-expressible type in a test-only namespace library, including `sfloat`, `sdouble` and `ModValue`. Run included and native implementations against identical operation sequences and compare observable results and state transitions, not only final values. See [parity criteria](SPEC.md#native-parity-gate).
- Prove a pinned wrapped node uses its own local namespace with a newer release installed. Preserve existing wrapped exports and graph-only visibility. Do not forward native namespaces via DSL imports.


## L6 - Preserve source locations for diagnostics, navigation and debugging

### Implementation reflection

#### Dogfooding friction

- The /sync command failed while recording L6 interview decisions. The supplied changes were recovered manually in SPEC.md, FUTURE.md and PLAN.md. Documentation checks passed, but the sync failure remains unresolved.

#### Discoveries

- Qualified SNEX names can span lines. Replacing the spelling wholesale shifted later diagnostics. Preserving embedded newlines fixed the CLI regression without a character map.
- Two DSL placements can fail at the same library offset, so traces are associated with individual diagnostics, not the shared offset. The existing UriError callstack carries the consumer placement.

<!-- end implementation reflection -->


- accepted: Maintainer signed off L6. First manual HISE check deferred until after L6.1, covering diagnostics and callstacks alongside completion, hover and navigation.

- Follow the [L6 authoring and testing decisions](SPEC.md#l6-authoring-and-testing-decisions) throughout L6-L6.4. Reuse compiler resolution for embedded and external services. Preserve release, aliases, forwarding, documentation, declaration ranges and placement origins through includes, expansion and generation.

### Acceptance

- Trace graph declarations, wrapped SNEX types and L5.1 native namespaces and members to the selected release and original file. Distinguish two placements of the same declaration.
- Verify original URI and line number through private includes, copied native namespaces and wrapped type renaming. Transformed handwritten SNEX does not require exact columns. Retain original declaration ranges for navigation.
- Report errors in library code at the original failing library location. With `Left` and `Right` using the same declaration and only `Right` failing, verify the primary location is in `analog.snexlib` and `UriError::callstack` identifies `Right` at its consumer invocation, not `Left`. No consumer argument highlighting is required.

## L5.2 - Test scalar DSL cable chains

### Implementation reflection

#### Friction

- The production JIT profile rejected offline controls. L5.2 added shared generator support; M4.1 retains standalone deployment and external table forwarding.

#### Discoveries

- Template ownership treated Foo as parent of Foo_impl::Stage and duplicated NV. Checking the namespace separator fixed generated control chains targeting audio nodes.

#### Follow-ups

- Metadata C4.1 explicitly owns replacing temporary JIT factory and scaling checks with qualified binding facts. The M4.1 plan references this cleanup; neither blocks L5.2.

#### Dogfooding friction

- The original README example command pointed at a file that existed only as an inline snippet. Added tools/snex_compiler/fixtures/Cables.snex and verified the repository-root command with the maintainer.

<!-- end implementation reflection -->

- accepted: Maintainer signed off after passing all four HISE checks (node discovery, live unscaled display, passive observation and reload, DLL export stripping) and running the included Cables.snex fixture: 2/2 tests, 6/6 assertions.

- Implement [DSL cable tests](SPEC.md#l52-dsl-cable-test-decisions) here for both `#graph` and `#lib`. Reuse B6.5 conversion semantics. Provide explicit compiler/CLI execution and source-located results without a graph simulator.

- Extend the shared production SNEX network generator here for offline parameter-driven control chains, including probe endpoints, routing and linear xfader. Coordinate the overlap with `snex-network-to-snob#M4.1`; external table forwarding and general deployment proof stay there. Do not substitute a test-only evaluator.

### Acceptance

- Check named and inline scalar cable tests, default and explicit tolerance boundaries, diagnostic locations and test documentation precedence for failures. Compare arithmetic, formulas, ranges and conversions with production cable behavior.
- Verify distinct Javadoc labels on fan-out assertions and bare observations, expression fallback and shared test descriptions without passing strings into the JIT.
- Verify real JIT parameter injection, matching and scaling, sample rate overrides, one preparation per sweep, fan-out and independent mid-chain assertions. Exclude preparation callbacks and detect missing deliveries.
- Verify late unscaled `analyse.cable_probe` taps preserve scaled and raw cable behavior, including arithmetic inference. Check source-located `[INFO]` observations and no assertion count changes. Require identical production network output with and without `?` in the source.
- Check that the same probe observes by default and asserts by index with default tolerance `0.001`. Update every expected value before each injection. Only `Value` is visible in HISE and DSL completion.
- Check direct placement of `analyse.cable_probe` in the HISE node browser, live numeric display and debug JIT support. Verify production exports remove explicit probes and their connections without losing sibling targets or rejecting compilation.
- Reject audio chains. Verify discovery, consumer imports and exports do not run tests or add runtime test nodes. Update DSL and pipeline documentation and examples.


## L5.3 - Compile standalone libraries and run SNEX test suites

### Implementation reflection

#### Discoveries

- SNEX namespace bodies bypassed the ordinary enum parser. Reusing its enum handling allows unit_tests inside the implicit libtest namespace.
- The linker copies original exported namespace bodies, so test sections inside structs must be masked before composition to avoid reactivating dependency tests in the importing library's authoring pass.
- Using the existing conditional preprocessor stack instead of an implicit test namespace eliminated wrapper offset mapping, reserved-name checks and namespace-specific metadata lookup. Quoted includes still require source mapping.

#### Friction

- Binding the raw library before preparing its quoted includes hid wrapped nodes from standalone DSL imports. Preparing production interfaces first fixed this; the regression now exercises a private wrapped node from a suite.

<!-- end implementation reflection -->

- accepted: Maintainer signed off standalone library validation and mixed runs after reviewing the conditional #test simplification and FunctionData execution. Final Debug verification: 371 automated tests and fixture 3/3 runs, 4/4 assertions.

- Implement [standalone SNEX suites](SPEC.md#l53-snex-suite-decisions) using the L5.2 test directive and reporting infrastructure. Keep F5 editor wiring in L6.

### Acceptance

- Migrate cable statements from `test` to `run` in `#graph` and `#lib`, including fixtures, regressions and docs.
  Reject the old spelling. Check `run name();` in `#lib` selects root `void()` functions with or without `#test`.
- Check conditional members inside structs, ordinary namespace names and exclusion of imported test sections.
- Compile a library with no consumer, with and without tests. Check independent indexed assertions sharing setup,
  private access, production isolation and no execution on save or import. Verify that semantic errors and missing
  includes inside `#test` fail standalone testing but do not break consumers.
- Verify a counter shared across suites survives an intervening cable test and starts fresh on the next run.
- Check `unit_tests` member Javadoc and name fallback alongside suite descriptions for multiple assertions in one method.
- Verify mixed cable and SNEX test order, failure documentation, original assertion locations and exclusion from exports. Cover CLI execution and examples.


## L6.1 - Complete, document and navigate library symbols

### Implementation reflection

#### Discoveries

- An unfinished namespace receiver could leave an empty graph model. Completion now recovers the import bindings for a bare :: and uses the existing model when available.
- A shared private file does not identify a unique owner. Navigation passes the resolved release with the token and validates it against current owners. Direct ambiguous HISE opens offer a selector.

#### Dogfooding friction

- snex_compiler expand stopped at its unimplemented SNEX generation step while checking starter graphs. Using convert --stdout instead confirmed the expected core.gain node in both the standalone graph and the graph importing tone::Gain.

<!-- end implementation reflection -->


- accepted: Maintainer signed off editor services. Full integration testing remains planned on the main machine.

- Reuse shared graph completion with `snex-interactive-graph` H5.3. Coordinate project-scoped services with `snex-external-editor`; external editor presentation stays there.
- With the implicit libtest namespace removed, use conditional source ranges or the active compilation context for test-only symbols. Editor integration remains unverified.

### Acceptance

- Check consumer and author completion for DSL imports and SNEX angle includes, pins only in DSL imports, selected release and `#lib` Javadoc. Suggest only visible symbols otherwise, without auto-imports. Include native namespaces and members and verify test-only visibility.
- Follow aliases and forwarding to the original declaration in the resolved release. Hover shows path and release, preferring public export Javadoc. Private files inherit navigation context; direct open infers a unique owner or asks for library and release.

## L6.2 - Refresh project dependents on library changes

### Implementation reflection

#### Discoveries

- HiseScript shadow parsing rebuilds the ordinary watch list. Library dependencies use the same ExternalScriptFile registry and reload mechanism but separate per-root watch sets, so an unsuccessful parse cannot drop the previous chain.

<!-- end implementation reflection -->


- accepted: Maintainer signed off dependency refresh. Full integration testing remains planned on the main machine.

- Register resolved transitive library files with the consuming JavascriptProcessor's existing file watchers. Keep these registrations distinct from HiseScript includes when rebuilding watches. Prefer the current workspace consumer on direct open; never infer consumption from a UI connection alone.
- Share project-scoped invalidation across embedded and external services. Refresh open reports from saved files; a project-wide snapshot refresh is sufficient. Do not track unsaved buffers across documents or automatically replace running consumer DSP.

### Acceptance

- On library F5 and external save, verify same-version and transitive edits refresh dependent diagnostics, completion and help without affecting another project. External saves never execute tests.

## L6.3 - Validate and run libraries on F5 with shared test hover

### Implementation reflection

#### Discoveries

- A dropdown-only graph can fail with no onInit script to propagate the error. Graph rebuilding now returns its failure to root compilation instead of clearing it on an empty snippet pass.

<!-- end implementation reflection -->

- accepted: Maintainer confirmed the HISE failure and retry check worked. Full integration testing is planned on the main machine after transfer.

- Wire library F5 to the existing [DSL cable tests](SPEC.md#l52-dsl-cable-test-decisions) and [SNEX suites](SPEC.md#l53-snex-suite-decisions). Keep execution in the standalone compiler.

### Acceptance

- Without a consumer, validate a library with no tests and run mixed declarations in source order when present. Verify imports, discovery and external saves never run tests.
- On explicit F5 save external files and validate the selected library (also from a private file). Only after success call compileFromF5() on the associated consumer. Check two consumers sharing a library: only the selected one rebuilds. An unrelated UI anchor never recompiles.
- Break compilation in a transitive library. Verify the associated processor reports root compilation failure and stops stale DSP, but retains the include chain, watches and retry target. Fix the file and press F5 again without reopening or reattaching it. Separately verify an assertion-only failure blocks the rebuild without stopping running DSP.
- Compare hover and failure reports: `run` Javadoc, then referenced method or `using` documentation, then name or expression. Check assertion labels, locations and distinct bare probe identities.


## L6.4 - Debug library placements and display live cable probes

### Implementation reflection

#### Discoveries

- The library editor has no executor. Forwarding commands to the sleeping graph session preserves independent DSP state and avoids a second interpreter or persistent expansion tree.

#### Follow-ups

- Check the two-placement examples in HISE: ordinary live probe display and filtering, original-file breakpoints, step and resume, and graph replacement. The playground verifies mapped stops and probe identity, not live editor presentation.
- Maintainer confirmed probe nodes in HISE. Live original-source breakpoint, placement filtering and step/resume checks remain deferred.

<!-- end implementation reflection -->

- accepted: Maintainer signed off after confirming live probe nodes work well in HISE. Live breakpoint verification is deferred, not a condition of acceptance.

- Coordinate placement-aware debugging with `snex-interactive-graph` H5.3. Use the [L5.2 probe contract](SPEC.md#l52-dsl-cable-test-decisions).

### Interview decisions

- Enable live `?` markers in ordinary IDE graphs, independently of interpreter selection.
- Share one editor selector for breakpoints and values. Show it only for multiple instances and default to all.
- Label repeated values by placement and use an overflow count. Refine presentation after live authoring feedback.

### Acceptance

- Trace an interpreter breakpoint into the original implementation file. Stop on any placement by default, identify the active placement and verify filtering to one placement.
- Verify live `?` probes update `InplaceDebugValue` at the correct definition and placement via `UriErrorLogger`. Publish only the latest value through preallocated lock-free storage; format and log off the audio thread. Verify removal from production exports.


## _lifecycle - Project transitions

- 2027-01-01: Active -> Completed
