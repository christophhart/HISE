# Outstanding work - snex-dsl-libraries

See [SPEC.md](SPEC.md) for proposed semantics and the [original proposal](../../proposals/snex-dsl-libraries.md) for motivation. L4 retains the original `library-proof` scope. See the [interview and compiler review](SPEC.md#l4-expansion-decisions). No implementation or acceptance is implied.

## L6.1 - Complete, document and navigate library symbols

- Reuse shared graph completion with `snex-interactive-graph` H5.3. Coordinate project-scoped services with `snex-external-editor`; external editor presentation stays there.
- With the implicit libtest namespace removed, use conditional source ranges or the active compilation context for test-only symbols. Editor integration remains unverified.

### Acceptance

- Check consumer and author completion for DSL imports and SNEX angle includes, pins only in DSL imports, selected release and `#lib` Javadoc. Suggest only visible symbols otherwise, without auto-imports. Include native namespaces and members and verify test-only visibility.
- Follow aliases and forwarding to the original declaration in the resolved release. Hover shows path and release, preferring public export Javadoc. Private files inherit navigation context; direct open infers a unique owner or asks for library and release.

## L6.2 - Refresh project dependents on library changes

- Share project-scoped invalidation across embedded and external services. Do not track unsaved buffers across documents or automatically replace running consumer DSP.

### Acceptance

- On library F5 and external save, verify same-version and transitive edits refresh dependent diagnostics, completion and help without affecting another project. External saves never execute tests.

## L6.3 - Validate and run libraries on F5 with shared test hover

- Wire library F5 to the existing [DSL cable tests](SPEC.md#l52-dsl-cable-test-decisions) and [SNEX suites](SPEC.md#l53-snex-suite-decisions). Keep execution in the standalone compiler.

### Acceptance

- Without a consumer, validate a library with no tests and run mixed declarations in source order when present. Verify imports, discovery and external saves never run tests.
- Compare hover and failure reports: `run` Javadoc, then referenced method or `using` documentation, then name or expression. Check assertion labels, locations and distinct bare probe identities.

## L6.4 - Debug library placements and display live cable probes

- Coordinate placement-aware debugging with `snex-interactive-graph` H5.3. Use the [L5.2 probe contract](SPEC.md#l52-dsl-cable-test-decisions).

### Acceptance

- Trace an interpreter breakpoint into the original implementation file. Stop on any placement by default, identify the active placement and verify filtering to one placement.
- Verify live `?` probes update `InplaceDebugValue` at the correct definition and placement via `UriErrorLogger`. Publish only the latest value through preallocated lock-free storage; format and log off the audio thread. Verify removal from production exports.

## L7 - Verify end-to-end reuse and publish library examples

- Publish runnable examples and update the graph DSL, pipeline and compiler documentation alongside supported behavior. Record focused CLI checks and maintainer-run HISE evidence.

### Acceptance

- Transfer the example asset to a clean project. Compare graph and handwritten processing with local equivalents, including a pinned earlier release. Reload the exported consumer without library sources or an additional library SNOB. Verify no private helpers appear in project discovery.
- Document supported syntax, unsupported cases, vendor compatibility responsibilities and outcomes of L4-L6.4 checks. Do not claim generated DSL types or global library support.
