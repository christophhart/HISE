# Outstanding work - snex-dsl-libraries

See [SPEC.md](SPEC.md) for proposed semantics and the [original proposal](../../proposals/snex-dsl-libraries.md) for motivation. L4 retains the original `library-proof` scope. See the [interview and compiler review](SPEC.md#l4-expansion-decisions). No implementation or acceptance is implied.

## L7 - Verify end-to-end reuse and publish library examples

- Publish runnable examples and update the graph DSL, pipeline and compiler documentation alongside supported behavior. Record focused CLI checks and maintainer-run HISE evidence.

### Acceptance

- Transfer the example asset to a clean project. Compare graph and handwritten processing with local equivalents, including a pinned earlier release. Reload the exported consumer without library sources or an additional library SNOB. Verify no private helpers appear in project discovery.
- Document supported syntax, unsupported cases, vendor compatibility responsibilities and outcomes of L4-L6.4 checks. Do not claim generated DSL types or global library support.
