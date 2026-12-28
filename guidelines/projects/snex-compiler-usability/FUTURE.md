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

## M1 - Callback discovery

- Separate processing capability discovery from execution-context validation in `snex_Callable.cpp`.
- Represent block and frame processing capabilities independently for each channel count.
- Allow CLI block processing when `process` is available and CLI frame processing when `processFrame` is available, without requiring the unused callback.
- Evaluate independent capability flags and an execution-mode-aware channel validation function.
- Determine whether `FunctionCollection` can expose these capabilities without changing existing consumers.
- Resolve the CLI leniency policy and behavior when block and frame callbacks declare different channel counts.

### Acceptance

- A stereo block-processing experiment can run with only `void process(ProcessData<2>& data)`.
- A stereo frame-processing experiment can run with only `void processFrame(span<float, 2>& data)`.
- Preserve the observed `wrap::mod` smoke-test behavior for two consecutive 64-sample blocks: input `0.5` produces `0.25`, and input `0.25` produces `0.0625`, across Interpreter, MIR JIT and reloaded SNOB.

## M2 - Callback diagnostics and deployment validation

- Replace generic channel configuration failures with diagnostics identifying the exact required callback signature and available processing callbacks.
- Distinguish missing processing callbacks, incompatible channel counts, incorrect signatures, unsupported execution modes and incomplete deployment contracts where possible.
- Establish where strict deployable-node validation should live without weakening the native node contract.
- Determine whether incomplete callback pairs in SNOB artifacts may execute offline while failing deployment validation.
- Establish whether missing declarations can be distinguished from incompatible signatures across all backends.

### Acceptance

- Deployable scriptnode nodes continue to require both processing callbacks.
- A missing required stereo frame callback produces an actionable diagnostic identifying the expected signature and the available block callback, for example:

```text
Missing required stereo frame-processing callback:
    void processFrame(span<float, 2>& data)

Available processing callbacks:
    void process(ProcessData<2>& data)
```

## M3 - Optional project context and resource resolution

- Introduce an optional host-side `ProjectContext` for CLI and language-service frontends.
- Support explicit CLI project selection through `--project` for reproducible builds, automated testing and CI.
- Evaluate automatic CLI project discovery using the `current` attribute of `projects.xml` in the HISE application data directory.
- Implement resource-specific `{PROJECT_FOLDER}` resolution while retaining existing absolute and working-directory-relative path behavior.
- Determine whether automatic discovery occurs only for project-specific requests or whenever a valid project is available.
- Define the supported resource types and corresponding project directories.

### Acceptance

- Standalone compilation remains possible without a HISE installation or project.
- Existing absolute paths and paths relative to the current working directory retain their behavior.
- The following command resolves the SNEX input to `<current-project>/DspNetworks/Networks/test.snex`:

```bash
snex_compiler compile --input:{PROJECT_FOLDER}test.snex
```

- Explicit project selection overrides automatic discovery:

```bash
snex_compiler compile --project:/path/to/project --input:{PROJECT_FOLDER}test.snex
```

## M4 - Project node discovery and factory integration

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
