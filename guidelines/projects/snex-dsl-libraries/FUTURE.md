# Outstanding work - snex-dsl-libraries

See [SPEC.md](SPEC.md) for proposed semantics and the [original proposal](../../proposals/snex-dsl-libraries.md) for motivation. L4 retains the original `library-proof` scope. See the [interview and compiler review](SPEC.md#l4-expansion-decisions). No implementation or acceptance is implied.

## L5.3 - Compile standalone libraries and run SNEX test suites

- Implement [standalone SNEX suites](SPEC.md#l53-snex-suite-decisions) using the L5.2 test directive and reporting infrastructure. Keep F5 editor wiring in L6.

### Acceptance

- Compile a library with no consumer, with and without tests. Check explicit `libtest` suite selection, independent indexed assertions sharing setup, private access, production isolation and no execution on save or import.
- Check `unit_tests` member Javadoc and name fallback alongside suite descriptions for multiple assertions in one method.
- Verify mixed cable and SNEX test order, failure documentation, original assertion locations and exclusion from exports. Cover CLI execution and examples.

## L6 - Preserve source locations for diagnostics, navigation and debugging

- Follow the [L6 authoring and testing decisions](SPEC.md#l6-authoring-and-testing-decisions) for consumers and authors. Share language services, including `#lib` release help. Coordinate editor-specific presentation with `snex-external-editor` and placement-aware debugging with `snex-interactive-graph` H5.3.

### Acceptance

- Check completion, hover and go-to-definition against visibility and version selection. Trace a diagnostic and an interpreter breakpoint into the correct implementation file and placement. Verify a same-version edit refreshes dependent diagnostics and help.

- Include L5.1 native namespace names and members. Verify private file context, forwarding and transitive refresh on F5 and external save without cross-document buffer tracking.
- Verify live `?` probes update `InplaceDebugValue` at the correct definition and placement via `UriErrorLogger` without logging on the audio thread. Verify removal from production exports.
- Wire library F5 to L5.2 and L5.3 execution. Check validation without tests, no execution on external save and identical documentation precedence for test hover and failure reports.

## L7 - Verify end-to-end reuse and publish library examples

- Publish runnable examples and update the graph DSL, pipeline and compiler documentation alongside supported behavior. Record focused CLI checks and maintainer-run HISE evidence.

### Acceptance

- Transfer the example asset to a clean project. Compare graph and handwritten processing with local equivalents, including a pinned earlier release. Reload the exported consumer without library sources or an additional library SNOB. Verify no private helpers appear in project discovery.
- Document supported syntax, unsupported cases, vendor compatibility responsibilities and outcomes of L4-L6 checks. Do not claim generated DSL types or global library support.
