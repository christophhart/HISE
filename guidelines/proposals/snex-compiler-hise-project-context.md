# SNEX Compiler Project Context

Introduce an optional HISE project context for `snex_compiler` and the SNEX language server to enable project-aware file resolution, node discovery and language intelligence without coupling the compiler to HISE.

## Motivation

Currently, `snex_compiler` operates independently of the HISE project structure. This is desirable for standalone compilation, but limits its usefulness when working with SNEX files that depend on project-specific resources.

The introduction of SNOB-backed `project.*` nodes makes project awareness particularly useful for:

- Resolving dependencies between SNEX processors.
- Providing completion, hover information and diagnostics for project nodes.
- Accessing project resources from the command line.
- Supporting external editors without requiring a running HISE instance.

## Proposed architecture

Introduce an optional `ProjectContext` shared by the CLI and LSP frontends.

The compiler itself remains project-agnostic. The context supplies resolved resources and node factories through existing compiler interfaces.

```text
HISE project
    |
ProjectContext
    |
    +-- Project-relative path resolution
    +-- SNOB discovery and metadata
    +-- Project dependency resolution
    +-- Opaque node factory
            |
    ProjectLibraryBuilder
            |
    SNEX compiler / language services
```

`ProjectLibraryBuilder` remains unaware of HISE directory conventions, project configuration and publication policies.

## CLI integration

### Current project discovery

HISE stores its current working project in the `current` attribute of `projects.xml` in the HISE application data directory.

The CLI could use this information to determine the active project without requiring explicit configuration.

### Context-aware paths

Existing absolute paths and paths relative to the current working directory remain unchanged.

An additional `{PROJECT_FOLDER}` wildcard provides resource-specific path resolution.

```bash
snex_compiler compile --input:{PROJECT_FOLDER}test.snex
```

For a SNEX source file, this resolves to:

```text
<current-project>/DspNetworks/Networks/test.snex
```

The wildcard resolves according to the resource being requested rather than necessarily referring to the project root.

### Explicit project selection

An explicit project argument could override automatic discovery:

```bash
snex_compiler compile --project:/path/to/project --input:{PROJECT_FOLDER}test.snex
```

This would allow reproducible builds, automated testing and CI workflows without depending on the last project opened in HISE.

## LSP integration

The standalone language server could determine its project context using the following precedence:

1. Explicit project configuration.
2. The enclosing HISE project of the edited document.
3. No project context.

Unlike the CLI, the LSP should not implicitly use the last project opened in HISE. External editors may have multiple projects open simultaneously, and resolving dependencies against an unrelated project could produce misleading diagnostics.

Project awareness would extend the shared language services with:

- Completion of available `project.*` nodes.
- Parameter and callback information from SNOB metadata.
- Hover documentation.
- Diagnostics for missing project dependencies.
- Project-relative resource resolution.

The embedded HISE editor and external LSP should continue to consume the same underlying language intelligence implementation.

## Project node discovery

The context would follow the existing SNOB project integration conventions.

| Directory | Contents | Discovery |
|---|---|---|
| `DspNetworks/Networks` | Project-owned SNOBs | Subject to `ExposeSnobToProject` |
| `DspNetworks/ThirdParty` | Third-party SNOBs | Automatic |

Both sources contribute to the existing `project.*` namespace.

The established dependency rules remain applicable:

- Dependencies are identified by node ID.
- Missing dependencies and circular references produce diagnostics.
- Duplicate node IDs from independent sources are rejected.
- Project nodes are referenced rather than embedded into dependent SNOBs.

For language services, SNOB metadata should ideally be sufficient to describe available nodes without executing DSP code.

Loading native project DLLs into the language server should be avoided.

## Architectural boundaries

The following existing design decisions constrain the proposal:

- Standalone SNEX compilation must remain possible without a HISE installation or project.
- `ProjectLibraryBuilder` consumes a host-provided opaque node factory rather than discovering files itself.
- DLL-backed and SNOB-backed nodes share the same abstraction.
- Project discovery and resource resolution belong to the host frontend, not the compiler.
- Language analysis must remain independent of DSP execution.

## Open questions

- Should automatic CLI project discovery occur only when a project-specific resource is requested, or whenever a valid HISE project is available?
- Which resource types should support `{PROJECT_FOLDER}`, and which directories should they resolve to?
- How should the LSP identify an enclosing HISE project reliably?
- How should native DLL-only nodes expose their interfaces to language services without loading the DLL?
- Should project metadata be cached and invalidated through filesystem notifications?
- How should missing or stale SNOB artifacts affect language diagnostics?
- Should the embedded HISE editor use the same `ProjectContext` implementation or supply an equivalent host-specific implementation?

## Related concepts

- `snex-external-editor` - Shared language services and standalone LSP integration.
- `snex-snob-project-integration` - SNOB discovery, publication and dependency resolution.
- `ProjectLibraryBuilder` - Registration of project-specific opaque DSP nodes.
- SNEX R4 - Debugger, editor, graph UI and LSP integration.
