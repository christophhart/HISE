# Outstanding work - snex-compiler-usability

### Initialization review

- Confirm the proposed unified M1-M5 roadmap and independent delivery of M1-M2 versus M3-M5; the discussion recommends this structure but contains no subsequent approval.
- M5 ownership is unresolved. Determine whether this project owns project-aware language-service consumption or only the shared context and metadata interfaces, with standalone LSP integration remaining in `snex-external-editor`.
- Decide whether CLI callback leniency is the default or an explicit option, and how mismatched block/frame channel counts and incomplete SNOB callback pairs should be handled.
- Resolve the location of strict deployment validation and compatibility of independent capability reporting with existing `FunctionCollection` consumers.
- Set the automatic CLI project-discovery trigger and resource-specific wildcard mappings beyond the supplied SNEX source example.
- Resolve enclosing-project detection, DLL-only node metadata, cache invalidation, stale-artifact diagnostics and embedded-editor context sharing.

### Outstanding notes

- `snex-external-editor` is the related project for shared language services and standalone LSP integration. The discussion suggests leaving LSP consumption there if it already owns that integration.
- `snex-snob-project-integration` supplies the related SNOB discovery, publication and dependency-resolution conventions.
- SNEX R4 is the related debugger, editor, graph UI and LSP integration effort.
- Automatic generation of missing callbacks was mentioned as an alternative to validation changes, but introduces additional semantics and may be unnecessary.

## M4 - Project node discovery and factory integration

### Interview progress
- Review: M4 shared core and CLI, not IDE migration. Require voice templates for project nodes; raw functions standalone only. Publish top-level Networks and ThirdParty SNOBs, no exposure flag. Reject independent duplicate IDs. Host DLL providers only. Polyphonic is a non-inherited publication preference. Normal mono build emits test.snob; --poly emits both test.snob and test_poly.snob for one project.test. Reserve _poly; remove obsolete poly sibling on successful mono-only publication. Mono uses mono; poly prefers poly with mono-only fallback. Future HISE frozen loader should reuse this context-based selection. Record direct IDs, resolve transitively before compilation, diagnose missing IDs and cycles. List errors; fail only dependent operations. Build required missing or stale project SNOBs in order, never third-party or during inspection. Newer source or changed settings invalidate. Preserve old artifact on failure but report error. Generate JS BuildConfig from defaults. Inheritable settings: explicit CLI > node config > parent > defaults per field and preprocessor key before JS execution. Log INFO on missing dependency config. Reject conflicting inherited settings per variant. Bare project reports name, root, version and inventory. Without context return nonzero; suggest nearest ancestor via --cwd only. No inspection DSP or content writes. Document combinable --public-interface (parameters, data, callbacks, channels, polyphony, modulation), --dependencies (forward, used by, host requirements, cycles and missing IDs), --compile-settings, --status (paths, freshness, compatibility, diagnostics, rebuild reasons, cache stats), --verbose. Select with --filter:<glob> on IDs or DspNetworks-relative paths (optional .snob), --outdated and --errors. Preserve unselected graph relations. Keep --agent and --cwd. Persist DspNetworks/Tests/.snex-cache.json. Successful invocations including project write changed cache only. --clear-cache discards before discovery then repopulates normally, no forced rebuilds. Version, invalidate, prune, recover, use relative paths and concurrency-safe atomic updates. Cache write failures warn.
<!-- end interview progress -->


- Use `ProjectContext` to discover project-owned SNOBs in `DspNetworks/Networks` subject to `ExposeSnobToProject`, and third-party SNOBs in `DspNetworks/ThirdParty` automatically.
- Supply both sources through the existing `project.*` namespace.
- Resolve project dependencies by node ID using the established SNOB integration rules.
- Supply resolved resources and a host-provided opaque node factory through existing compiler interfaces and `ProjectLibraryBuilder`.
- Expose SNOB metadata for project-node inspection without requiring DSP execution.
- Determine whether project metadata should be cached and invalidated through filesystem notifications.

### Acceptance

- Project-owned SNOB discovery respects `ExposeSnobToProject`; third-party SNOB discovery is automatic.
- Missing dependencies and circular references produce diagnostics.
- Duplicate node IDs from independent sources are rejected.
- Dependent SNOBs reference project nodes rather than embedding them.
- `ProjectLibraryBuilder` remains unaware of HISE directory conventions, project configuration and publication policies.

- Sync progress: Interview concluded; implementation has not started. Orphaned poly artifacts, corrupt poly variant handling and mono/poly public-interface compatibility remain unconfirmed implementation details.

- Sync progress: Maintainer requested publication of the project-node and polyphonic SNOB architecture to other projects once the work is done.

## M5 - Project-aware language services

- Define shared project-context and metadata interfaces for project-aware language intelligence.
- Support completion of available `project.*` nodes, parameter and callback information from SNOB metadata, hover documentation, missing-dependency diagnostics and project-relative resource resolution.
- Define reliable enclosing-project detection for edited documents.
- Determine how native DLL-only nodes can expose interfaces without loading their DLLs into the language server.
- Define diagnostics for missing or stale SNOB artifacts.
- Determine whether the embedded HISE editor should share the `ProjectContext` implementation or supply an equivalent host-specific implementation.
- Resolve the boundary with `snex-external-editor` before assigning standalone LSP consumption and integration work.

### Acceptance

- Proposed standalone LSP project selection follows this precedence: explicit project configuration, then the enclosing HISE project of the edited document, then no project context.
- The standalone LSP does not implicitly use the last project opened in HISE.
- The embedded HISE editor and external LSP consume the same underlying language intelligence implementation.
- Language analysis remains independent of DSP execution.
