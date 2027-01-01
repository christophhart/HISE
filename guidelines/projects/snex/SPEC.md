# Standing requirements - snex

## Established requirements

- `snex` is a peer of implementation projects, not their parent. It owns priority, cross-cutting decisions, integration reviews and release gates. Implementation backlogs and cleanup changes remain with their owners. Delegate directly; a proxy has no separate approval. Priority is not a global queue. Address correctness and safety defects promptly.
- Supported visual and handwritten processors must run as one standalone SNOB with the same public interface and DSP behavior. Ordinary SNEX and native C++ DLL export remain independent paths. The graph DSL is optional authoring syntax, not the deployment format.
- Graph DSL passes through the authored model and `NetworkWriter`; network XML joins the pipeline at `ValueTree`. Retain direct template generation from the network tree. Wrapped SNEX joins handwritten SNEX at the compiler for SNOB production. The maintainer retired F without a comparative implementation: emitting DSL only to rebuild the tree adds a round trip that source-preserving interactive editing does not need.
- A [v10 SNOB](../../snex/snob-format.md) contains prepared source for local compilation. Shared artifact bytes do not imply shared executable code or DSP state. Standalone loading requires no original source files, XML, project DLL or live `DspNetwork`. The host still supplies declared assets. Loading individual nodes for debugging is not whole-network execution. Portable MIR transport is retired; native MIR is not.
- For every supported equivalence claim record fixture, build, channels, voices, block schedule, input, automation, events and assets. Compare interface, defaults, samples, timing, modulation, state and reset with stated tolerances. Unsupported networks must fail explicitly.
- Distinguish handwritten from generated, implementation from observed results, and maintainer verification from acceptance. A v8/v9 exchange or Windows native runner smoke test is not a v10 cross-platform result.
- Preserve clone capacity versus active count and broadcast checks. Clone scratch is not an acceptance fixture. Use `dsl::Emitter` for on-demand network inspection and optional one-time migration, not live write-back or deployment. Preserve supported behavior, not original authoring structure. Do not persist DSL reconstruction metadata in network XML.
- Preserve legacy source loading, compilation, execution and export without mandatory conversion to SNOB or `SnexSession`. Keep shared tools and the standalone playground. Existing callable bindings do not imply general reference transfer or named schemas.


## Refinements - Contract updates

- Runtime targets: handwritten and generated networks explicitly forward `connectToRuntimeTarget` for both connection and disconnection. Each instance, including a reloaded SNOB, receives fresh bindings from its host. Disconnect before replacing or destroying the instance. Scope preparation errors to the affected instance and preparation attempt. Never serialize live connections or share their mutable bindings across instances. See [R6](reference/r5-r7-review.md).

- Project: On macOS, the SNEX compiler and playground build scripts must pass an explicit xcodebuild -jobs limit from HISE_BUILD_JOBS or, secondarily, the user's Xcode concurrency preference. Fall back to automatic scheduling if neither is valid. This replaces unconditional automatic scheduling on macOS; Windows remains unchanged.

- Project: Keep SNEX a subset of C++ and minimize syntax drift. Prefer safe, non-breaking C++ API simplifications where they accommodate existing SNEX capabilities. Allow narrowly scoped macro shortcuts that preserve valid C++ source rather than requiring the registration layer alone to accommodate every C++ construct.

- R: Use a shared workspace with an authored .snex editor when present and a live graph or frozen controller. Support reversible freezing for visual and DSL graphs. Graphless SNEX uses the controller directly. Hide generated source from normal HISE editing.

- R: Use SNOB for optimized DSP execution in development and deployment, including graphless SNEX and optimized custom instances. This replaces production .snexpanded artifacts and direct session MIR execution for DSP, not MIR itself. Development source dumps remain optional. Discover project SNOBs in DspNetworks/Networks instead of SnobFiles.

- R: Keep script-dependent processors in a scripting context. Hardcoded modules support compatible standalone processors. Exclude automatic Script FX to Hardcoded conversion from the initial feature set.

- R: Persist graph execution mode in processor state across project reloads. New networks and legacy projects without a stored preference default to live mode.

- R: The frozen controller should resemble the Hardcoded interface, exposing root parameters, external data, modulation connections and the graph freeze control.

- R: Freeze and unfreeze preserve public processor state, including parameter values, automation connections and external data assignments. Internal DSP state may reset.

- R: A failed freeze keeps the working processor running. Failed F5 compilation stops processing rather than retaining the last successful processor.

- R: Freeze captures the running graph ValueTree and last successfully compiled custom node source, leaving pending text edits and compilation diffs untouched. Graphless SNEX backend changes recompile the latest source.

- R: Switching an individual graph instance's execution backend uses its last compiled source. F5 applies pending source edits without changing graph mode.

- R: Plugin export defaults to As Saved, with export-only Force Frozen and Force Live overrides. Do not change saved modes or apply overrides to graphless SNEX. Unsupported forced freezing fails export. This replaces the proposed warning-based policy.

- R: Keep SNOB publication independent of execution caching. Rebuild required project-owned SNOBs from authoritative source on plugin export rather than trusting existing artifacts.

- R: Use ExposeSnobToProject for opt-in SNOB visibility in both Hardcoded selectors and project.* reuse, superseding Hardcoded-only exposure. Keep DLL discovery independent.

- R: For matching published SNOB and DLL representations, prefer the DLL only when AllowCompilation is true and the DLL node exists. Otherwise use the SNOB. Source files alone do not create SNOB selector entries.

- R: Support source-free third-party SNOB distribution from day one. Validate and package prebuilt artifacts without rebuilding them from project source. Keep third-party artifacts separate from project-owned Networks files.

- R: Third-party SNOBs may require script-dependent runtime callables through a script-owned project node. Reject incompatible Hardcoded loads with an error rather than requiring all third-party processors to be self-contained.

- R: Keep third-party and project-owned nodes in project.*. Reject duplicate IDs across owners explicitly; DLL/SNOB priority applies only to representations of the same network.

- R: Provide Export as SNOB alongside Compile to DSL in the existing popup, independently of freezing and project visibility.

- R: Follow the [verified CLI project contract](../../snex/runtime.md#cli-project-nodes) for future frozen loading. The existing backend snapshot has not migrated. Resolve logical IDs, never stored indices or filenames with a voice suffix.

- R: ProjectLibraryBuilder consumes a host-provided opaque node factory for DLL and SNOB nodes, not a SNOB-specific collection. Keep HISE processor knowledge, folder discovery and publication policy outside the builder.

- R: Declare referenced project.* dependencies in SNOB metadata for pre-compilation missing-node diagnostics and plugin export collection rather than embedding dependencies in parent artifacts.

- R: Identify project node dependencies by node ID alone, without interface hashes or additional dependency versioning.

- R: Retire dsl::Compiler networkOnly and the obsolete prototype round trip. analyse produces the semantic model, compile produces the network ValueTree and source mappings, and convert produces readable DSL. ValueTreeBuilder owns SNEX generation.

- R: Keep DSL-generated graph trees in memory rather than routinely writing XML. Detached visual edits persist across reload only when explicitly saved as XML.

- R: Use flat reverse conversion as the structural correctness baseline. Optional authored conversion may infer abstractions and rearrange topology, including eligible offline cable placement, while preserving signal behavior and the public interface.

- R: Preserve effective node IDs during reverse conversion. Explicit IDs may be omitted only when anonymous allocation reproduces them exactly.

- R: SNEX F5 recompiles the owning script processor through its existing compilation lifecycle so runtime callables refresh and onInit runs again. Do not isolate SNEX F5 from processor recompilation.

- R: Refresh runtime callables through processor recompilation notifications to affected SNOB instances only, independently of network reconstruction. Initial refresh may use the existing full finalisation operation.

- R: F5 from either editor rebuilds all processor-owned SNEX-backed networks with existing source files before onInit. Preserve all other networks. Non-F5 compilation retains networks. XML wins on load. Dropdown selection needs no script call. Warn when XML overrides DSL.

- R: Retain processor-managed source and graph debug sessions. Reuse source sessions across compilation, recreate instance sessions with the graph, and keep weak node references so editors cannot retain obsolete DSP instances.

- R: Retain debounced visual-to-source synchronization. Failed or unsupported edits detach the graph, and F5 flushes pending synchronization before compilation.

- R: Keep graph and code editor undo histories independent. Graph undo synchronizes resulting source changes; editor undo changes source only until F5.

- R: Conflicting visual edits leave the source untouched. Suspend automatic synchronization while detached. Discard removes only unsynchronized visual edits and rebuilds from current source, preserving successful synchronization and pending manual edits rather than reverting to the last compiled snapshot.

- R: Require confirmation and an XML save before freezing an unsaved detached network. Cancel instead of freezing without a persistent authoritative source.

- R: The graph source debug button and graph freeze control share one state: debug means live graph, otherwise frozen SNOB. Unfreezing does not enable interpretation for every node. Graphless and individual node debugging switch between interpreter and SNOB. Freezing closes instance editors and returns to authored source.

- R: Keep node double-click for folding. The node debug button toggles interpretation and opens its instance editor. Retain read-only instance snapshots with navigation to editable source.

- R: Instance dropdown selection navigates without changing the execution backend.

- R: Keep graph breakpoints per instance only, never on the declarative graph source. Preserve debugging selections and resolvable breakpoints across F5 and freeze cycles within the session, not across project reloads.

- R: Share syntax and semantic diagnostics, completion, hover, definition navigation and graph language queries between embedded and external editors. HISE consumes language services directly without an internal LSP server and retains live runtime integration.

- R: Typing triggers debounced background analysis and inline diagnostics without recompiling DSP, rebuilding networks or interrupting execution. F5 remains the authoritative compilation action.

- R: External DAP initially supports standalone snex_compiler execution with test signals and simulated events only. Live processor debugging, runtime callables and graph context remain in HISE; external attachment to running HISE is excluded initially.

- R: Retain direct MIR in SnexSession for now to preserve existing tests, CLI workflows and non-DSP consumers. This supersedes proposed wholesale removal, not the SNOB requirement for optimized production DSP.

- R: Use OpaqueNode as the shared execution boundary for frozen Script FX, optimized custom nodes and Hardcoded modules, independent of DLL or SNOB backing.

- R: Preserve ProjectNodeFactory for DLL, network-local custom and project-wide SNOB nodes. Local imports shadow disk SNOBs within their network and reject DLL collisions. Only frozen network roots need direct private construction, superseding a separate custom-node construction path.

- R: F5 recompiles locally without updating exposed project SNOBs. Explicit project SNOB updates notify dependent consumers, replacing automatic propagation during editing.

- R: Validate explicit project SNOB replacements before updating external consumers. Preserve the last working artifact and running consumers on failure, unlike fail-fast direct authoring.

- R: Frozen graph compilation preserves local custom node definitions and replaces the #graph block with generated SNEX referencing those types directly. Only external project nodes use opaque factory references by ID.

- R: R covers prototype cleanup, experimental guard retirement and regression verification. Full implementation of the R1-R6 design belongs to subsequent milestones and is not required for R acceptance.

- Project: A logical network may have separate compiled voice specializations: network.snob for mono and network_poly.snob for poly. All consumers select the artifact matching the requested voice context. This supersedes the one-network-to-one-SNOB assumption while retaining standalone execution for each specialization.

- Correctness: Use the existing C++ playground for permanent system test infrastructure, not a Python test generator or runner. Python remains limited to the existing build launcher.

- Correctness: Compile shared fixture source natively and through SNEX, using native SNEX C++ types as the parity reference rather than standard library substitutes or separately maintained reference implementations. Retain independent expected results to catch shared defects.

- Correctness: Register fixtures, permutations, inputs and expectations in each family's Tests.cpp rather than a central registration file. Keep execution machinery shared.

- Correctness: Use smoke coverage by default, standard during compiler development and exhaustive before major integrations. Grow coverage through compiler regressions and significant feature interactions rather than continued synthetic expansion. The [bounded C++ composition matrix](../../../tools/snex_playground/system_tests/README.md#generated-compositions) pairs native template instantiations with generated SNEX. Keep deeper stress cases opt-in. Reserve open-ended fuzzing for a separate proposal.

- Project: Wrappers own block splitting and event dispatch through ordinary child callbacks. Support native nodes, handwritten SNEX nodes, container chains and nested wrappers in both nesting orders. This supersedes direct-native-child-only adapters and per-node wrapper callback registration.
