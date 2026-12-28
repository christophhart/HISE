# Standing requirements - snex-compiler-usability

## Established requirements

- Standalone SNEX compilation must remain possible without a HISE installation or project.
- The compiler remains project-agnostic. Project discovery and resource resolution belong to the host frontend.
- `ProjectLibraryBuilder` consumes a host-provided opaque node factory rather than discovering files itself. DLL-backed and SNOB-backed nodes share the same abstraction.
- Language analysis must remain independent of DSP execution.
- The existing native and deployable scriptnode node contract requires both `process` and `processFrame`; standalone CLI changes must not weaken HISE deployment validation.
- Existing SNOB project discovery conventions use `DspNetworks/Networks` subject to `ExposeSnobToProject` and automatic discovery in `DspNetworks/ThirdParty`. Both contribute to `project.*`.
- Project dependencies are identified by node ID. Missing dependencies and circular references produce diagnostics, duplicate node IDs from independent sources are rejected, and project nodes are referenced rather than embedded into dependent SNOBs.

## Proposed requirements (not approved)

- Combine the two proposals into one usability project with separate callback and project-integration workstreams. Keep M1-M2 independent of M3-M5 so channel leniency can ship without waiting for project integration.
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

- M2: Context-dependent validation extends through deployment, superseding the requirement that every deployable node provide both process and processFrame. HardcodedFXModule requires only matching block processing. A frame-processing network context must report a scriptnode error if the required frame callback is unavailable. The error-reporting mechanism remains open.

- M2: Callback mismatches must use exception-safe PrepareSpecs reporting without a try/catch fallback. This resolves the previously open error-reporting mechanism.

- M2: Reject malformed reserved callback signatures at compile time regardless of usage, rather than deferring signature errors until the callback is required.

- M2: Generalise the existing ReferenceOnly infrastructure into distinct reference-only and borrowed-opaque policies. ProcessData<N> and ProcessDataDyn require references, permit mutable and const references and member access, and prohibit local value construction. Preserve const-only opaque forwarding for runtime_target::connection. This replaces a single uniform restriction policy.
