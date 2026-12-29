# Standing requirements - snex-compiler-usability

## Established requirements

- Standalone SNEX compilation must remain possible without a HISE installation or project.
- The compiler remains project-agnostic. Project discovery and resource resolution belong to the host frontend.
- `ProjectLibraryBuilder` consumes a host-provided opaque node factory rather than discovering files itself. DLL-backed and SNOB-backed nodes share the same abstraction.
- Language analysis must remain independent of DSP execution.
- Deployment validates the processing modes and channel counts required by the host during preparation; an unused callback is not universally required.
- CLI project discovery automatically includes eligible top-level SNOBs from `DspNetworks/Networks` and `DspNetworks/ThirdParty` in `project.*` without an exposure flag. Backend exposure policy is separate.
- Project dependencies are identified by node ID. Missing dependencies and circular references produce diagnostics, duplicate node IDs from independent sources are rejected, and project nodes are referenced rather than embedded into dependent SNOBs.

## Proposed requirements (not approved)

- Combine the two proposals into one usability project with separate callback and project-integration workstreams. Keep M1-M2 independent of M3-M4.8 so channel leniency can ship without waiting for project integration.
- The host determines the execution environment and its requirements. Separate capability discovery from deployment contract validation.
- CLI execution should require only the callback corresponding to the requested processing mode. Preserve existing DSP semantics and backend equivalence.
- Channel leniency is independent of SNEX runtime target integration.
- Share an optional `ProjectContext` between CLI and language-service frontends, supplying resolved resources and node factories through existing compiler interfaces.
- Preserve existing absolute and working-directory-relative paths. Resolve `{PROJECT_FOLDER}` according to the requested resource rather than treating it as an unconditional project-root substitution.
- Permit explicit CLI project selection to override automatic discovery. Do not apply last-opened HISE project discovery to the standalone LSP.
- Prefer SNOB metadata for language intelligence without executing DSP code. Avoid loading native project DLLs into the language server.
- Retain shared language intelligence between embedded and external editing environments.


## Refinements - Contract updates

- M1: CLI validation is context-dependent by default, without leniency flags. Use independent block and frame channel masks, allowing different channel counts, and retain input-channel matching and dynamic fallback for the requested mode. This replaces paired callback discovery.

- M1: Compilation and SNOB serialization permit zero, one or both audio callbacks. Preserve independent block, frame and cable capabilities in metadata. Missing audio callbacks do not establish cable compatibility; nodes may support both audio and cable usage. This supersedes mandatory callback pairs for SNOB artifacts.

- M2: Context-dependent validation extends through deployment, superseding the requirement that every deployable node provide both process and processFrame. HardcodedFXModule requires only matching block processing. A frame-processing network context must report a scriptnode error if the required frame callback is unavailable. Use the shared preparation-error reporting mechanism specified below.

- M2: Callback mismatches use `PrepareSpecs::reportError` and the shared outermost `PolyHandler::ScopedPrepareError` collector delivered by `snex-prepare-exception-safety` M2/M3. No catch fallback. Nested calls report and return; only the outer native host may throw after generated code returns. Detect new reports for dependent work, not earlier sibling errors. A failed instance suppresses reset and processing until successful preparation. Hosts must supply `voiceIndex` for diagnostics, even with polyphony disabled.

- M2: Frame adapters request frames with `blockSize == 1`. Hardcoded block hosts explicitly request blocks even for a one-sample buffer. Envelope modulation also needs a mono frame at note-on. Known empty masks are unavailable, not legacy DLL wildcards. The requested mode and channel count are validated during preparation, not by intersecting masks at load time.

- M2: Reject malformed reserved callback signatures at compile time regardless of usage, rather than deferring signature errors until the callback is required.

- M2: Generalise the existing ReferenceOnly infrastructure into distinct reference-only and borrowed-opaque policies. ProcessData<N> and ProcessDataDyn require references, permit mutable and const references and member access, and prohibit local value construction. Preserve const-only opaque forwarding for runtime_target::connection. This replaces a single uniform restriction policy.

- M3: Activate CLI project mode only when the effective working directory contains project_info.xml, regardless of input path syntax. Otherwise retain standalone behavior. This supersedes explicit --project selection, projects.xml discovery and wildcard-triggered activation. Do not search parent directories. Accept a host-provided working directory and propagate it through nested commands without changing the global CWD.

- M3: Keep {PROJECT_FOLDER} syntax stable while resolving by resource purpose. Explicit paths take precedence. Map SNEX and network XML to DspNetworks/Networks and JS audio resources to AudioFiles. Keep compiled SNOBs and expanded sources beside their source. Under DspNetworks/Tests use Metadata for create --js, renders for default renders, Replay for replay JSON, dumps for CSV and traces, and Binaries for native exports. Replace sibling-only JS discovery with explicit --js, then sibling, then project Metadata, then existing fallback.

- M3: Announce the detected project once per invocation, expose its name and root through --agent, document wildcard resolution in help and preserve clean machine-readable output. Remain silent about project detection in standalone mode.

- Scope transfer: M4.8 publishes the verified architecture. M4.9 closes the project with an independent architectural and duplication audit. The shared discovery and dependency interfaces feed `snex-scriptnode-metadata#C6` for project catalogue records and `snex-external-editor#L6` for project-aware language services. Editor integration is not a compiler acceptance requirement.

### Shared M4 contract (M4.1 through M4.8)

The M4 decisions below govern implementation through M4.8 and serve as the review baseline for M4.9. M4 is the
workstream name, not a separate acceptance gate. See `HISTORY.md` and `FUTURE.md` for per-milestone scope.

- M4: Make project.* nodes automatically available whenever project context is active, without requiring wildcard paths or explicit discovery requests. Provide CLI node inventory with optional metadata inspection.

- M4: Automatically publish eligible SNOBs from Networks and ThirdParty without an exposure flag. This supersedes ExposeSnobToProject gating for project-owned SNOBs.

- M4: Scan only the immediate contents of DspNetworks/Networks and DspNetworks/ThirdParty, not their subdirectories.

- M4: M4 owns shared project-node infrastructure and CLI integration, not HISE IDE migration. Report broken inventory entries but fail only operations that depend on them.

- M4: The standalone compiler must not load project DLLs. DLL-backed nodes may be supplied by the host through the shared factory.

- M4: Require voice-templated classes and wrapping for reusable project nodes. Exclude WrapNode from BuildConfig. Preserve raw functions for standalone experiments only, outside project discovery and inclusion.

- M4: Publish one logical project node per mono/poly pair. Normal compilation emits name.snob; --poly emits both name.snob and name_poly.snob. Mono consumers select mono; poly consumers prefer poly and accept mono-only dependencies without error. This replaces single-artifact specialization.

- M4: Reserve the _poly suffix and remove obsolete poly siblings after successful mono-only publication. Polyphonic is a node-local publication preference, not an inherited build setting. Future HISE frozen loading should use the same context-based variant selection.

- M4: Record direct project node IDs in SNOB metadata and resolve dependencies transitively before compilation. Automatically build required missing project SNOBs from source under the same policy as stale dependencies, without requiring initial explicit publication.

- M4: Automatically rebuild required stale project dependencies in dependency order, never third-party artifacts or during inspection. Newer source or changed effective settings invalidate artifacts. Preserve the old artifact on failure but report the error rather than using stale code.

- M4: Generate JS BuildConfig from compiler defaults and apply it to direct and dependency builds. Resolve inheritable settings per field and preprocessor key before normal JS execution: explicit CLI overrides node config, then parent config, then defaults. Log INFO when a dependency lacks configuration.

- M4: Reject conflicting inherited build settings for a shared dependency variant and suggest an explicit BuildConfig rather than choosing by compilation order.

- M4: Use snex_compiler project with combinable --options rather than positional subcommands. Bare project reports project name, root, version and compact node inventory. Inspection must not instantiate DSP, rebuild artifacts or modify project content.

- M4: Document combinable --public-interface for parameters, external data, callbacks, channels, polyphony and modulation; --dependencies for both graph directions, host requirements, missing IDs and cycles; --compile-settings for build configuration; --status for paths, freshness, compatibility, diagnostics and rebuild reasons; and --verbose for all categories. These replace separate callback, path, requirement and reverse-lookup flags.

- M4: Select inventory entries with --filter:<glob> matching node IDs or DspNetworks-relative paths with optional .snob extension, --outdated and --errors. Path globs replace separate origin flags. Retain --agent and --cwd.

- M4: Without project context, project exits nonzero and may search ancestors only to suggest the nearest project root via --cwd. This diagnostic exception does not change working-directory-only project activation.

- M4: Persist discovery metadata in DspNetworks/Tests/.snex-cache.json using project-relative paths, format versioning, timestamp and size invalidation, orphan pruning, corruption recovery and concurrency-safe atomic updates. Cache write failures warn rather than fail the operation. Expose cache statistics through project --status.

- M4: Successful project-aware invocations, including project inspection, write the metadata cache only when changed. This supersedes restricting cache writes to content-changing commands. Use --clear-cache instead of --no-cache to discard metadata before discovery and repopulate normally without forcing SNOB rebuilds.

- Project: Commit each milestone separately using the - project#milestone convention and include its implementation reflections in HISTORY.md.

- Project: Stop for maintainer discussion before architectural rewrites outside agreed scope. Do not use static globals or static thread-local state as workarounds. Avoid adding fringe-use parameters to widely used functions.

- M4.9: Generalize the existing heap ownership and lifetime infrastructure to ComplexType for both heaps and project nodes. Keep container-specific operations on DynType. This supersedes separate heap-specific ownership checks and inferring ownership from stateful constructors.
