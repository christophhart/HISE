# Outstanding work - snex-compiler-usability

### Initialization review

- Decide whether CLI callback leniency is the default or an explicit option, and how mismatched block/frame channel counts and incomplete SNOB callback pairs should be handled.
- Resolve the location of strict deployment validation and compatibility of independent capability reporting with existing `FunctionCollection` consumers.
- Set the automatic CLI project-discovery trigger and resource-specific wildcard mappings beyond the supplied SNEX source example.

### Outstanding notes

- Supply reusable project facts to `snex-scriptnode-metadata#C6` (catalogue) and `snex-external-editor#L6` (document context and language services). Their delivery is not a gate for M4.8.
- `snex-snob-project-integration` supplies the related SNOB discovery, publication and dependency-resolution conventions.
- SNEX R4 is the related debugger, editor, graph UI and LSP integration effort.
- Automatic generation of missing callbacks was mentioned as an alternative to validation changes, but introduces additional semantics and may be unnecessary.

## M4.2 - BuildConfig and compilation settings resolution

### Interview progress
- Review: Generate JS BuildConfig from compiler defaults. Share resolution across direct and dependency builds. Exclude WrapNode and never inherit Polyphonic.
<!-- end interview progress -->

### Acceptance

- Resolve each inheritable field and preprocessor key before normal JS execution: explicit CLI, node config, parent, defaults.
- Verify node-local publication settings and INFO diagnostics for dependencies without a config.
- Reject conflicting inherited settings for the same variant and suggest an explicit BuildConfig.

## M4.3 - Project discovery, node inventory and persistent cache

### Interview progress
- Review: Automatically discover eligible top-level SNOBs under DspNetworks/Networks and DspNetworks/ThirdParty. No exposure flag, recursion, raw functions or source-only inventory entries. Cache discovery metadata, not DSP instances.
<!-- end interview progress -->

### Acceptance

- Group compatible mono/poly pairs by logical ID, reject independent duplicates and diagnose broken entries individually. Settle orphan and corrupt variant handling.
- Persist versioned relative records in `DspNetworks/Tests/.snex-cache.json`. Test timestamp/size invalidation, pruning, corruption recovery and concurrency-safe atomic updates.
- Successful invocations including inspection write changed metadata only. Write failures warn. `--clear-cache` discards before discovery and repopulates normally without forcing compilation.

## M4.4 - Dependency metadata and resolution

### Interview progress
- Review: Store direct logical project IDs in SNOB metadata without embedding child SNOBs. Resolve transitively before compilation.
<!-- end interview progress -->

### Acceptance

- Verify metadata round trips and forward and reverse graph queries without DSP execution.
- Diagnose missing IDs and cycles with dependency paths; unrelated operations remain usable.

## M4.5 - Shared opaque factory and ProjectLibraryBuilder integration

### Interview progress
- Review: Make project nodes available whenever project context is active, regardless of path syntax. Hosts may supply DLL nodes; the standalone compiler does not load project DLLs.
<!-- end interview progress -->

### Acceptance

- Supply resolved resources and a host-provided opaque factory for `project.*` through compiler interfaces. Keep HISE folders, configuration and publication policy outside `ProjectLibraryBuilder`.
- Verify independent instances, mono selection and poly preference with mono-only fallback. No HISE IDE migration.

## M4.6 - Automatic dependency compilation and freshness detection

### Interview progress
- Review: Build required missing and stale project-owned dependencies from source in dependency order. Never rebuild third-party nodes or compile during inspection.
<!-- end interview progress -->

### Acceptance

- Test clean checkout, newer source, changed effective settings, shared dependencies and unchanged artifacts.
- Refresh inventory after publication. Preserve previous artifacts on failure and report the error rather than executing stale code.

## M4.7 - Project CLI command and inspection filters

### Interview progress
- Review: Bare project reports name, root, version and compact inventory. Use combinable flags, not positional subcommands. No DSP instantiation or project content writes.
<!-- end interview progress -->

### Acceptance

- Without context, exit nonzero and suggest the nearest enclosing root via `--cwd` without activating it.
- Document and test `--public-interface` (parameters, data, callbacks, channels, polyphony, modulation), `--dependencies` (both directions, host requirements, missing IDs, cycles), `--compile-settings`, `--status` (paths, freshness, diagnostics, compatibility, rebuild reasons, cache stats) and `--verbose`.
- Combine `--filter:<glob>` on IDs or DspNetworks-relative paths with optional `.snob`, `--outdated` and `--errors`. Preserve relations to unselected nodes. Verify `--agent` and `--cwd`.

## M4.8 - End-to-end verification and cross-project architecture publication

### Interview progress
- Review: Verify the shared project-node contract before publishing it to the other SNEX projects. HISE frozen loading should eventually use the same context-based selection.
<!-- end interview progress -->

### Acceptance

- Verify discovery, build, loading, inspection and failure recovery together using the Debug CLI. Preserve standalone workflows.
- Publish the verified identity, publication and host selection rules to the shared SNOB/runtime documentation and relevant SNEX projects. Distinguish future host work from verified CLI support.
- Keep XML polyphony separate pending `snex-scriptnode-metadata#C4.1` and verification of generated voice specialization and isolation.
