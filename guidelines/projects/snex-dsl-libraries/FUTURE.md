# Outstanding work - snex-dsl-libraries

See [SPEC.md](SPEC.md) for proposed semantics and the [original proposal](../../proposals/snex-dsl-libraries.md) for motivation. L4 retains the original `library-proof` scope. See the [interview and compiler review](SPEC.md#l4-expansion-decisions). No implementation or acceptance is implied.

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
