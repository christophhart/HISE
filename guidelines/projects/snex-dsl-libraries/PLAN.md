# snex-dsl-libraries

North Star: Enable HISE developers to build and share reusable libraries of DSP building blocks using graph DSL and handwritten SNEX.

Enable HISE developers to reuse project-local graph DSL declarations, parameterized components and handwritten SNEX nodes across processors without publishing every helper as a `project.*` node, changing consumers during refactoring or losing access to earlier implementations.

## Parallel work

L0-L3 can proceed alongside `snex-compile-performance`. Before L4, compare the two branches and reconcile changes to compiler context ownership, registration and specialization lookup for L4-L5. Record any outstanding assumptions in the L4 review. No hard cross-project prerequisite.

## Milestones

- [x] L0 - Review architecture and define the resolution contract
  Status: accepted
  Interview: [L0 resolution contract](reference/l0-resolution.md) - latest numeric, no mixed families, exact triples, relative includes.
- [x] L1 - Discover project libraries and resolve versions
  Status: accepted
  Requires: #L0
  Interview: Exact case, reject case clashes, localize malformed family errors, skip and diagnose symlinks.
  Refinement: [Consumer checklist](reference/l0-resolution.md#consumer-checklist) - CLI ProjectContext, current HISE root, injectable memory sources. Revisit at L3-L7.
- [x] L2 - Parse library blocks and bind imports, namespaces and exports
  Status: accepted
  Requires: #L0
  Interview: [L2 binding decisions](SPEC.md#l2-binding-decisions) - exported block aliases, selective local names, local node precedence, identity deduplication.
- [ ] L3 - Resolve cross-version friendship and incremental composition
  Requires: #L1, #L2
  Interview: pending
- [ ] L4 - Expand cross-file DSL templates and prove library compatibility
  Requires: #L3
  Interview: pending
- [ ] L5 - Compose wrapped SNEX nodes across library boundaries
  Requires: #L4
  Interview: pending
- [ ] L6 - Preserve source locations for diagnostics, navigation and debugging
  Requires: #L5
  Interview: pending
- [ ] L7 - Verify end-to-end reuse and publish library examples
  Requires: #L6
  Interview: pending
