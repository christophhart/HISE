# Standing requirements - snex-node-capabilities

## Established requirements

### Existing generation semantics
- `IsPolyphonic` instructs the generator to supply an `NV` template argument. `AllowPolyphonic` permits registration of a polyphonic specialization. Neither can safely be inferred from `isPolyphonic()` alone.

### Existing metadata and modulation interfaces
- `node_properties.json` holds pre-compilation generation hints. `project_database.dat` is a derived network discovery cache. The project DLL and `OpaqueNode` expose compiled implementation and runtime capabilities. `CustomNodeProperties` is the legacy shared property registry.
- ThirdParty external modulation discovery is independent of `node_properties.json`: `createExternalModulationInfo()` feeds `OpaqueNode::ModulationProperties`, followed by parameter index remapping and `HardcodedModuleBase`.
- Compiled networks separately derive their public modulation slots from root parameter definitions in the network ValueTree.

## Proposed requirements (not approved)

### Single authoritative source
- Node and parameter documentation belongs in header Javadoc; explicit pre-construction C++ generation requirements belong in `@node-properties`.
- DSP capabilities come from C++ implementations, composite capabilities from container and wrapper semantics, and external modulation slots from `createExternalModulationInfo()`. Use the C5/C6 metadata catalogue as the shared representation.
- Extraction must not depend on populating `CustomNodeProperties` or producing another `node_properties.json`. Leave unavailable information unknown rather than guessing it; compiled metadata may enrich the same records.

### Authoring and compatibility
- Default `IsPolyphonic` to `true`, `AllowPolyphonic` to `false` and all other supported boolean properties to `false`. Bare identifiers mean `true`; explicit `=false` overrides a default. A standard templated mono node needs no annotation.
- Preserve existing ThirdParty generated types, registration policies, manually authored structural properties, runtime discovery and external modulation behaviour. No new modulation slot annotation format is required.
- Documentation availability and prose must not affect compilation. Transitional legacy capability compatibility must not become mandatory duplicate authoring.

### Capability-specific rules
- Leaf nodes declare their behaviour. Transparent wrappers forward the immediate child's capability. `wrap::no_midi` suppresses event capability; `wrap::event` explicitly advertises it. Ordinary containers OR reachable event consumers.
- Prefer static forwarding for compile-time facts. Validate `hasTail()` as generally OR across tail-producing children and `isSuspendedOnSilence()` as generally AND subject to container behaviour. `isNormalisedModulation()` follows the exposed modulation source, not a collective child property.
- Respect wrapper-specific capability boundaries and maintain equivalent event handling and parameter scaling in interpreted and compiled networks.

### Scope limits
- Initial scope covers existing ThirdParty authoring capabilities, documentation support and elimination of redundant runtime capability declarations.
- A separate metadata compilation target, arbitrary C++ source analysis and wholesale retirement of the legacy registry are not required.
