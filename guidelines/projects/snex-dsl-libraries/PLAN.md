# snex-dsl-libraries

Project status: Completed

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
- [x] L3 - Resolve cross-version friendship and incremental composition
  Status: accepted
  Requires: #L1, #L2
  Interview: [L3 friendship decisions](SPEC.md#l3-friendship-decisions) - exact pins, matching blocks, deliberate named exports.
- [x] L4 - Expand cross-file DSL templates and prove library compatibility
  Status: accepted
  Requires: #L3
  Interview: [L4 expansion decisions](SPEC.md#l4-expansion-decisions) - consumer-owned instances, on-use property checks, graph and XML proof.
  Review: [Compiler ownership](SPEC.md#compiler-ownership-review) - per-compilation bindings, on-demand specialization.
- [x] L5 - Compose wrapped SNEX nodes across library boundaries
  Status: accepted
  Requires: #L4
  Interview: [L5 handwritten SNEX decisions](SPEC.md#l5-handwritten-snex-decisions) - qualified types, DSL-only pins and aliases, reject builtin collisions, include once per release.
- [x] L5.1 - Export native SNEX namespaces
  Status: accepted
  Requires: #L5
  Interview: [L5.1 native namespace decisions](SPEC.md#l51-native-namespace-decisions) - multiple explicit namespaces, native identity, transitive includes, mixed libraries.
- [x] L5.2 - Test scalar DSL cable chains
  Status: accepted
  Requires: #L5.1
  Interview: [L5.2 DSL cable test decisions](SPEC.md#l52-dsl-cable-test-decisions) - graph and library assertions, tolerance and shared reporting.
- [x] L5.3 - Compile standalone libraries and run SNEX test suites
  Status: accepted
  Requires: #L5.2
  Interview: [L5.3 SNEX suite decisions](SPEC.md#l53-snex-suite-decisions) - conditional test code, explicit runs, indexed assertions and isolation.
- [x] L6 - Share resolved library symbols and original source locations
  Status: accepted
  Requires: #L5.3
  Interview: [L6 authoring and testing decisions](SPEC.md#l6-authoring-and-testing-decisions) - symbol identity, source ranges and diagnostics.
- [x] L6.1 - Complete, document and navigate library symbols
  Status: accepted
  Requires: #L6
  Interview: [L6 authoring and testing decisions](SPEC.md#l6-authoring-and-testing-decisions) - consumer, author and private file services.
- [x] L6.2 - Refresh project dependents on library changes
  Status: accepted
  Requires: #L6.1
  Interview: [L6 authoring and testing decisions](SPEC.md#l6-authoring-and-testing-decisions) - F5, external saves and transitive invalidation.
- [x] L6.3 - Validate and run libraries on F5 with shared test hover
  Status: accepted
  Requires: #L6.2
  Interview: [L6 authoring and testing decisions](SPEC.md#l6-authoring-and-testing-decisions) - ordered execution and test documentation.
- [x] L6.4 - Debug library placements and display live cable probes
  Status: accepted
  Requires: #L6
  Interview: [L6 authoring and testing decisions](SPEC.md#l6-authoring-and-testing-decisions) - interpreter placement filtering and live values.
- [ ] L7 - Verify end-to-end reuse and publish library examples
  Requires: #L6.3, #L6.4
  Interview: pending
