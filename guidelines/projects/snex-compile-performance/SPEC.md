# Standing requirements - snex-compile-performance

## Established requirements

- Scope is cold compilation. `snex-mir-instance-pointers` owns live program reuse and instance isolation.
- Do not share mutable compiler state, introduce thread-local caches or skip backend work to meet performance targets.
- Preserve independent SNOB loading and validation. Do not narrow the visible API to improve timings.
- Compiler changes must not alter DSP behavior or require a new artifact format.
- The CLI and playground are distinct consumers. Report CLI-only gains as such.
- Full native catalogue completion and library implementation are not prerequisites.

## Proposed requirements (not approved)

### Measurement and performance evaluation

- Ratify the numerical targets after reproducing the baseline. Compare same-host Release medians, not absolute CI timeouts.
- Record revision, binary, hardware, flags, min/median/max and unprofiled wall time on the same host before and after each change.
- Keep performance measurements separate from correctness gates. Do not sum overlapping inclusive durations or treat profiler call counts as distinct specializations.
- Do not assume a global cache or flatten graphs by default.

### Cross-cutting correctness gates

- Preserve XML eligibility diagnostics, DLL goldens, constructor defaults, automation sweeps, independent instances, native pointer parity and reloaded SNOB behavior.
- Run the playground suite and compare interpreter and JIT results at O0 and O3.


## Refinements - Contract updates

- depth-scaling: Prioritize depth scaling ahead of both registration optimizations, superseding the suggested milestone order. Complement the isolated gain-depth sweep with 5-8 realistic networks covering eight containers of eight nodes, registered wrappers, parameter connections and nested cable chains.

- depth-scaling: Use the existing JUCE_DEBUG fallback for SNEX_ENABLE_DEBUG_TYPENAMES instead of unconditionally enabling debug type names in Release.

- Project: Select successive optimization passes by measured hotspots, superseding the fixed sequence of registration and unused-library optimization milestones. Both remain candidates rather than mandatory stages.

- Project: Allow autonomous Release builds of snex_compiler for benchmarking, superseding the requirement that the maintainer build the Release compiler.

- Project: Treat cold SNOB loading as a primary performance metric alongside full CLI compilation and interactive recompilation, superseding the developer-only performance focus. Report loading separately to assess the compilation cost relevant to exported plugin startup.

- hotspot-pass: Limit the final optimization rounds to local improvements that do not increase architectural complexity, superseding open-ended hotspot iteration. Defer changes requiring additional architecture.
