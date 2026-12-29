# History - snex-compiler-usability

### Source-reported history

The project combines `guidelines/proposals/snex-cli-leniency.md` and `guidelines/proposals/snex-compiler-hise-project-context.md`. The discussion proposed M1-M5 as a unified roadmap for improving `snex_compiler` as a standalone DSP development environment while maintaining the distinction between offline experimentation and HISE deployment. No implementation or completion of these milestones was reported.

## M1 - Callback discovery

Source: `guidelines/proposals/snex-cli-leniency.md`.

Channel discovery currently requires both callbacks for a valid stereo configuration:

```cpp
auto stereoDefined =
    functions[(int)CallbackSlot::process2].second != nullptr &&
    functions[(int)CallbackSlot::processFrame2].second != nullptr;
```

A block-only smoke test failed because it lacked the unused stereo frame callback. The test used a peak detector to control a multiplier through a SNEX parameter connection:

```cpp
wrap::mod<parameter::plain<math::mul<1>, 0>, core::peak> meter;
math::mul<1> mul;
```

With the complete callback contract supplied, both consecutive 64-sample blocks produced their expected outputs on Interpreter, MIR JIT and reloaded SNOB. The source attributes the original failure to callback discovery and validation rather than modulation, parameter dispatch or backend execution.

- implemented: Independent block and frame discovery, mode-aware CLI validation and dispatch, and capability metadata are implemented. Block-only, frame-only, mixed-channel and cable-only nodes are supported. Existing paired-mask consumers and the SNOB binary format are preserved. Debug CLI built and all nine focused regressions passed. The block-only wrap::mod experiment produced 0.25 and 0.0625 across Interpreter, MIR JIT and reloaded SNOB. Updated HISE unit tests remain unrun.

- archive: Capability masks are derived from existing typed SNOB callback exports. Initialised callback collections are distinguished from legacy properties to preserve unrestricted legacy DLL compatibility without treating absent audio callbacks as unrestricted.

- accepted: Maintainer signed off M1 after review of independent callback capabilities, SNOB compatibility and nine passing Debug CLI regressions.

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

### Implementation reflection

#### Discoveries

- Block size 1 identifies a frame adapter but is also a valid host block size. Hardcoded block hosts request block processing explicitly; the envelope host also needs a frame at note-on.
- The full playground suite caught local and global ProcessData construction in two fixtures missed by focused CLI coverage. Both now use host-supplied data or avoid unused audio storage.

#### Dogfooding friction

- During callback diagnostic testing, the Debug snex_compiler asserted when an error already included a line number. The CLI error-reporting path was fixed and the focused regressions rerun successfully.

#### Friction

- The borrowing audit subagent stalled and stopped without returning findings or writing the audit file. The audit was completed directly instead.

#### Follow-ups

- The accepted regression file test_process_data_refs.py remained untracked at the latest delivery checkpoint. Check its inclusion before committing.

<!-- end implementation reflection -->

Source: `guidelines/proposals/snex-cli-leniency.md`. The original smoke-test diagnostic did not identify the missing callback, making a configuration failure appear to be a compilation or execution problem.

- accepted: Maintainer signed off after all 1013 Debug SNEX playground cases and 27 focused CLI tests passed. Live HISE deployment not independently verified.

- Replace generic channel configuration failures with diagnostics identifying the exact required callback signature and available processing callbacks.
- Distinguish missing processing callbacks, incompatible channel counts, incorrect signatures, unsupported execution modes and incomplete deployment contracts where possible.
- Validate required capabilities at prepare time. Reject malformed reserved callback signatures at compile time, even when unused.
- Reuse the reference-only infrastructure for `ProcessData<N>` and `ProcessDataDyn`. Allow mutable and const references and member access without weakening opaque forwarding restrictions for `runtime_target::connection`.
- Audit SNEX-exposed API methods across the codebase, including parameter and return types. Check whether borrowing is intrinsic to the type or specific to a method before recommending a type-wide restriction.

### Acceptance

- Document audit coverage, candidate methods and types, recommended policies, rationale and compatibility risks for existing callers. Separate recommendations from migrations.
- Verify that by-value ProcessData parameters fail while reference-based helpers work and opaque connection restrictions remain intact.
- A nested preparation mismatch reaches the host through exception-safe `PrepareSpecs` reporting without a try/catch fallback and prevents processing across Interpreter, MIR and reloaded SNOB.
- A missing required stereo frame callback produces an actionable diagnostic identifying the expected signature and the available block callback, for example:

```text
Missing required stereo frame-processing callback:
    void processFrame(span<float, 2>& data)

Available processing callbacks:
    void process(ProcessData<2>& data)
```

- Sync progress: Design interview concluded. Implementation remains blocked on exception-safe preparation reporting.

- Sync progress: UndefinedMask can mean unknown legacy capabilities or known absence of audio callbacks. Review this distinction when implementing preparation-time validation.

## M3 - Optional project context and resource resolution

### Implementation reflection

#### Discoveries

- Native export already used the agent project key for its .jucer path. Project mode uses projectFile for that path and project for context; standalone keeps the previous key.
- Direct launch of a JS entry had a reverse sibling assumption. When no sibling source exists, project launch now checks Networks so Tests/Metadata entries can select their source.

#### Follow-ups

- Replay JSON placement verified. Confirm hise-cli hise render can consume Tests/Replay by filename in a live HISE workflow.
- Automatic staging subsequently included the helper files, but test_project_context.py remained untracked. Check its inclusion before committing.

#### Friction

- Delivery auto-staging omitted the helper implementation and header plus test_project_context.py. The tested working tree contains them; verify inclusion before any commit.

<!-- end implementation reflection -->

Source: `guidelines/proposals/snex-compiler-hise-project-context.md`. The standalone compiler currently operates independently of HISE project structure. HISE already records its current working project in `projects.xml`.

- accepted: Maintainer signed off M3 after review. Debug build and 26 CLI tests passed; live HISE replay consumption remains unverified.

### Interview progress
- Review: CWD project_info.xml enables all project machinery regardless of wildcard, relative or absolute input. No --project or projects.xml. Announce once, expose agent project name/root and document in help. Stable logical wildcard; JS audio maps to AudioFiles. Explicit paths win. Under DspNetworks/Tests use Metadata for create --js and fallback after explicit JS and sibling, Binaries for exports, Replay for replay JSON, dumps for CSV. Keep shared runner usable with host-supplied HISE project root. M4: automatic project nodes and inventory with optional metadata.
<!-- end interview progress -->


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

## M4.1 - Project wrapping and dual SNOB publication

### Implementation reflection

#### Dogfooding friction

- The CLI skipped project wrapping and produced only one artifact when macOS reported the project under /private/var but the absolute input used the equivalent /var path. The folder check was corrected.

#### Friction

- Four existing CLI regressions created input.wav during rendering even though JS metadata read it during compilation. Moving fixture creation before the first read avoided changing compiler behavior.

#### Discoveries

- The XML generator already emits voice-templated SNEX. The headless generator forwards NV unconditionally to supported leaves, unlike the native generator that consults IsPolyphonic. Voice template placement alone does not establish polyphonic capability.

<!-- end implementation reflection -->

### Acceptance

- Maintainer signed off M4.1 before promoting the eight M4 checkpoints to independent milestones.
- Top-level project SNEX nodes use voice templates. `compile --poly` validates compatible mono and poly
  variants before publishing `<id>.snob` and `<id>_poly.snob`. Mono-only publication retires the poly sibling.
- Debug compiler build and 33 focused CLI tests passed, including four rerun after fixing WAV fixture setup.
  `git diff --check` passed. Absolute inputs through macOS folder aliases now use the same project wrapping.
- XML `--poly` stays guarded pending qualified headless voice metadata from `snex-scriptnode-metadata#C4.1`
  and verification of generated voice specialization and isolation. This does not block M4.2.

### Implementation reflection

#### Discoveries

- The current code still uses backend-only SnobFiles discovery. ProjectLibraryBuilder, ExposeSnobToProject and project dependency metadata appeared absent despite their description in the revised architecture, so the planned CLI consumer could not simply reuse the assumed infrastructure.
- The existing validate command already validates individual SNOBs and returns Artifact::Metadata::toJSON(), making a separate per-node metadata command redundant.
- SNOB stores transformed source with the voice specialization already fixed, unlike deferred RUNTIME_ definitions. Load-time specialization therefore cannot select a different voice count from the same artifact.
- StaticLibraryHostFactory::initOpaqueNode already prefers a polyphonic factory when requested and available, otherwise using the mono factory. This provides an existing model for context-dependent SNOB selection.

#### Dogfooding friction

- The interview tool rejected the writable session when starting the M4 architecture interview. The discussion continued conversationally instead.

<!-- end implementation reflection -->

Source: `guidelines/proposals/snex-compiler-hise-project-context.md`. The proposal builds on existing SNOB project integration conventions and the opaque project-node registration abstraction.

## M4.2 - BuildConfig and compilation settings resolution

### Implementation reflection

#### Discoveries

- SnexSession treats an empty pass list as all optimizations, not O0. Generated defaults therefore use O2, NumChannels 2, empty Preprocessors and node-local Polyphonic false. Only a literal var BuildConfig is read before normal JS so discovery never runs callbacks.

#### Friction

- The wider CLI run passed 70/71. test_preprocessor_replacements returns 21 but triggers three JUCE UTF-8 assertions, reproduced with Run excluded from BuildConfig resolution.

#### Follow-ups

- Exercise inherited settings, INFO and conflicting shared variant requests through the actual dependency traversal in M4.6.

<!-- end implementation reflection -->

#### Verification

- Debug build and 11 focused tests passed (BuildConfig, project context and launch scenarios).
- Resolution overlays explicit CLI values on the node literal, parent and defaults. Definition keys merge
  independently. BuildRequests compares sorted effective settings by variant before reuse.

The shared M4 interview established node-local publication preferences and inheritable build settings.

- accepted: BuildConfig and compilation settings resolution

### Interview progress
- Review: Generate JS BuildConfig from compiler defaults. Share resolution across direct and dependency builds. Exclude WrapNode and never inherit Polyphonic.
<!-- end interview progress -->

### Acceptance

- Resolve each inheritable field and preprocessor key before normal JS execution: explicit CLI, node config, parent, defaults.
- Verify node-local publication settings and INFO diagnostics for dependencies without a config.
- Reject conflicting inherited settings for the same variant and suggest an explicit BuildConfig.

## M4.3 - Project discovery, node inventory and persistent cache

### Implementation reflection

#### Discoveries

- Raw functions and wrapped nodes can expose the same callback surface. SNOB v10 stores explicit wrapped-template provenance and reserves the direct dependency list for M4.4. V9 artifacts require regeneration, including externally supplied ones.
- Group variants before cache lookup. A changed sibling invalidates pair compatibility. Reject orphan and corrupt poly variants; mono fallback only applies to an absent sibling. Reconcile under an interprocess lock and atomically replace changed cache data.

#### Friction

- The delivery checkpoint stages tracked files but not newly created sources or tests. Explicitly include these in each authorized milestone commit to keep the checkout buildable.

<!-- end implementation reflection -->

#### Verification

- Debug build and 18 focused tests passed. Coverage includes cache hits, timestamp and size invalidation,
  clearing, pruning, corruption recovery, concurrent writers, write failures, duplicates and invalid pairs.

The shared M4 interview replaced exposure flags with top-level artifact discovery and paired variants.

- accepted: Project discovery, node inventory and persistent cache

### Interview progress
- Review: Automatically discover eligible top-level SNOBs under DspNetworks/Networks and DspNetworks/ThirdParty. No exposure flag, recursion, raw functions or source-only inventory entries. Cache discovery metadata, not DSP instances.
<!-- end interview progress -->

### Acceptance

- Group compatible mono/poly pairs by logical ID, reject independent duplicates and diagnose broken entries individually. Settle orphan and corrupt variant handling.
- Persist versioned relative records in `DspNetworks/Tests/.snex-cache.json`. Test timestamp/size invalidation, pruning, corruption recovery and concurrency-safe atomic updates.
- Successful invocations including inspection write changed metadata only. Write failures warn. `--clear-cache` discards before discovery and repopulates normally without forcing compilation.

## M4.4 - Dependency metadata and resolution

### Implementation reflection

#### Discoveries

- Use the SNEX token iterator after source preparation, not a string search for dependencies. Ignore comments and disabled compile-time branches, retain the references in deferred runtime branches. Resolve only the requested closure and follow the selected parent's actual variant.

#### Follow-ups

- Exercise reverse queries through project --dependencies in M4.7. Until M4.5 registers project types, graph tests use synthetic v10 dependency lists on real CLI artifacts.

<!-- end implementation reflection -->

#### Verification

- Debug build and 17 focused tests passed. Checked direct ID decoding, missing and cyclic paths,
  preprocessor exclusions, unrelated commands, inventory, configuration and project context.

The shared M4 interview chose logical IDs rather than embedded child artifacts.

- accepted: Dependency metadata and resolution

### Interview progress
- Review: Store direct logical project IDs in SNOB metadata without embedding child SNOBs. Resolve transitively before compilation.
<!-- end interview progress -->

### Acceptance

- Verify metadata round trips and forward and reverse graph queries without DSP execution.
- Diagnose missing IDs and cycles with dependency paths; unrelated operations remain usable.

## M4.5 - Shared opaque factory and ProjectLibraryBuilder integration

### Implementation reflection

#### Discoveries

- The host provider can be retained by a placement callback on StructType and copied into the existing native root schedule. Instance destruction uses the originating provider. No MIR ABI change or process-wide factory lookup is required.

#### Friction

- Initially overlooked the heap-local restriction in BlockParser. The generalized TypeInfo visitor now covers persistent project ownership, including nested members, without making project types const-only opaque borrows.

#### Follow-ups

- OpaqueNode has native frame dispatch for mono/stereo only. Dynamic frames beyond two channels are not supported. Host-supplied DLL implementations remain outside standalone testing.

<!-- end implementation reflection -->

The shared M4 interview chose the native factory's mono fallback model without standalone DLL loading.

#### Verification

- Debug build and 26 focused CLI tests passed, including independent child state, mono fallback,
  poly selection, named and indexed parameters, debug and JIT processing, artifact reload and
  direct and nested local ownership rejection. M4.9 was added for a final independent reuse audit.

### Implementation investigation

- Persistent native members are scheduled by `scheduleRootLifetime` and replayed by
  `FunctionCollectionBase::initialiseNativeRoots`. The current hook accepts a storage address only.
  A schedule-owned binding could supply an instance-specific factory without global state.
- Stack locals, including enclosing structs and chains, use ordinary constructor calls in `BlockParser`.
  MIR member calls do not forward a bound external object. Creating a SNOB instance there could compile
  or allocate in a processing callback. Supporting arbitrary locals safely needs a different lifetime
  and provisioning model. Reuse the TypeInfo ownership visitor to restrict project nodes to persistent
  storage, with references in helpers. The native lifetime schedule retains the stateful constructor;
  ordinary native nodes and MIR retain their existing calling convention.

- accepted: Shared opaque factory and ProjectLibraryBuilder integration

### Interview progress
- Review: Make project nodes available whenever project context is active, regardless of path syntax. Hosts may supply DLL nodes; the standalone compiler does not load project DLLs.
<!-- end interview progress -->

### Acceptance

- Supply resolved resources and a host-provided opaque factory for `project.*` through compiler interfaces. Keep HISE folders, configuration and publication policy outside `ProjectLibraryBuilder`.
- Verify independent instances, mono selection and poly preference with mono-only fallback. No HISE IDE migration.

## M4.6 - Automatic dependency compilation and freshness detection

### Implementation reflection

#### Discoveries

- The JIT interprets empty passes as defaults, while the SNOB exporter serializes an empty list as O0. Explicitly apply the resolved O2 default for project publication to avoid rebuilding a direct publication immediately when consumed.
- Plan before publication to catch conflicting diamond routes. Preserve an existing pair when Polyphonic is omitted, without inheriting the parent preference. An explicit false retires the sibling on successful rebuild.

<!-- end implementation reflection -->

#### Verification

- Debug build and 26 focused tests passed. Exercised clean builds, unchanged reuse, source and setting
  changes, diamond conflicts and resolution, ThirdParty immutability and preservation on failure.

The shared M4 interview applies the same build policy to missing and stale project-owned dependencies.

- accepted: Automatic dependency compilation and freshness detection

### Interview progress
- Review: Build required missing and stale project-owned dependencies from source in dependency order. Never rebuild third-party nodes or compile during inspection.
<!-- end interview progress -->

### Acceptance

- Test clean checkout, newer source, changed effective settings, shared dependencies and unchanged artifacts.
- Refresh inventory after publication. Preserve previous artifacts on failure and report the error rather than executing stale code.

## M4.7 - Project CLI command and inspection filters

### Implementation reflection

#### Discoveries

- Filter only at report emission. Resolve forward and reverse relations against the complete inventory so a filtered child still reports its parent. Inspection uses literal configuration and metadata only.

<!-- end implementation reflection -->

#### Verification

- Debug build and 14 focused tests passed. Checked flag combinations and JSON, glob selection, retained
  reverse edges, missing IDs, parent root suggestions and inspection without executing JS or rebuilding.

The shared M4 interview chose combinable compiler flags rather than positional project subcommands.

- accepted: Project CLI command and inspection filters

### Interview progress
- Review: Bare project reports name, root, version and compact inventory. Use combinable flags, not positional subcommands. No DSP instantiation or project content writes.
<!-- end interview progress -->

### Acceptance

- Without context, exit nonzero and suggest the nearest enclosing root via `--cwd` without activating it.
- Document and test `--public-interface` (parameters, data, callbacks, channels, polyphony, modulation), `--dependencies` (both directions, host requirements, missing IDs, cycles), `--compile-settings`, `--status` (paths, freshness, diagnostics, compatibility, rebuild reasons, cache stats) and `--verbose`.
- Combine `--filter:<glob>` on IDs or DspNetworks-relative paths with optional `.snob`, `--outdated` and `--errors`. Preserve relations to unselected nodes. Verify `--agent` and `--cwd`.

## M4.8 - End-to-end verification and cross-project architecture publication

### Implementation reflection

#### Friction

- The wider suite reproduced the earlier macro assertion. Breaking on JUCE logAssertion in the focused Debug CLI showed ClassParser stored byte subtraction for a character-based TokenIterator. CharacterFunctions::lengthUpTo fixed it without touching JUCE.

#### Discoveries

- An end-to-end fixture now exercises clean publication, filtered metadata, failed refresh preserving bytes, corrected source reload and source-free execution. Include the previously untracked M2 and M3 regression files so the verified suite works from a clean checkout.

<!-- end implementation reflection -->

#### Verification

- Debug build and all 100 CLI tests passed across test_cli_additions, test_process_data_refs,
  test_build_config and the six test_project_* modules. No HISE IDE builds or unit tests were run.
- Published the v10 wire layout and CLI lifetime contract in guidelines/snex, with links for the SNEX,
  host integration, metadata and editor projects. XML polyphony and host migration remain separate.

The maintainer requested cross-project publication after implementation and verification.

### Language services handoff

Former M5 was transferred, not completed. `snex-scriptnode-metadata#C6` owns project catalogue records and `snex-external-editor#L6` owns per-document project selection, refresh and language-service integration. This project supplies reusable infrastructure. See `guidelines/proposals/snex-compiler-hise-project-context.md` for the original proposal.

- accepted: End-to-end verification and cross-project architecture publication

### Interview progress
- Review: Verify the shared project-node contract before publishing it to the other SNEX projects. HISE frozen loading should eventually use the same context-based selection.
<!-- end interview progress -->

### Acceptance

- Verify discovery, build, loading, inspection and failure recovery together using the Debug CLI. Preserve standalone workflows.
- Publish the verified identity, publication and host selection rules to the shared SNOB/runtime documentation and relevant SNEX projects. Distinguish future host work from verified CLI support.
- Keep XML polyphony separate pending `snex-scriptnode-metadata#C4.1` and verification of generated voice specialization and isolation.

## M4.9 - Architectural consolidation and duplication audit

### Implementation reflection

#### Discoveries

- Three independent reviews found functional differences behind apparently equivalent code: nested opaque prepare reset twice, launch promoted inherited definitions to overrides, and metadata discovery bypassed bounded reads and runtime interface checks. Consolidated those paths and added regressions.
- The original audit stopped at a shared visitor but still inferred ownership from constructor binding. ComplexType now owns the policy; one recursive query covers both owners in local, aggregate, iteration and compact layout rules. Root replay uses one fallible placement hook.
- Malformed owner initializers could leak a partially parsed declaration. Hold a reference until tree attachment. Added failed-placement rollback coverage and shared heap/project tests.

#### Follow-ups

- Publication now stages both variants and retains a backup for ordinary failures. Two renames are not a crash-atomic transaction. DLL-backed implementations, IDE behavior and XML polyphony remain outside Debug CLI verification.

#### Friction

- Full playground exposed the earlier audit's incorrect expansion of the legacy channel mask. Reinstated exact paired callback bits, leaving mode-aware checks at deployment. A 17-element project span also exposed a 1320-byte native size versus 1328-byte aligned stride on macOS arm64; align the wrapper to the existing external type contract.

<!-- end implementation reflection -->

The maintainer requested an independent final audit after the M4.5 investigation initially overlooked
`TypeInfo::containsHeapStorage()` and the existing local ownership check in `BlockParser`.

### Audit scope and evidence

Compared `snex_fft` merge base `a2e4fc7a6` to M4.8 `c48b6d233`. Of 132 changed paths, 81 belong only to
this workstream, 42 only to the interleaved prepare-exception-safety workstream, and 9 to both. The
shared paths cover hardcoded hosts, error handling, native wrappers, opaque nodes, DspNetwork and SNEX
complex tests. Reviewed those interactions, not a second acceptance audit of the separate safety project.
Three read-only reviews covered callbacks/ownership, project builds and discovery/inspection. Cross-checked
findings against implementation, CLI fixtures, published contracts and the branch file inventory.

### Findings and disposition

- High, fixed - `ProjectLibraryBuilder::addCallbacks` forwarded through `OpaqueNode::prepare`, which
  resets after `SnexCallableObjectNode::prepareForModes` already reset. Block size was also treated as
  proof of dispatch mode. Use the existing independent channel masks for overload registration and
  prepare SNEX children once. Keep DLL preparation separate. Confirmed frame-only processing inside a
  block, one-sample preparation of a block-only child and rejection of an unsupported frame call.
- Correction after full playground verification - `FunctionCollection::initialise` must report exact
  paired callback bits for export. Reverted the initial audit's dynamic expansion. Hosts use the separate
  processing masks to check deployment support, including dynamic fallback.
- High, fixed - `CommandLineRunner::launch` promoted BuildConfig definitions into caller overrides.
  Restore only explicit definitions after discovery. `BuildSettings::key` now compares expanded passes,
  preventing false conflicts for O1 versus the same named passes. `ProjectBuild::dependency` attaches
  the path and metadata URI to config errors. One owner emits the missing-config INFO.
- Medium, fixed - `inspectBuildConfig` used defaults even for published child nodes. Use published parent
  settings for inheritance, not guessed future CLI overrides. Reuse `input::metadataFile` for sibling and
  project lookup and `validDefinition` for JS configuration validation. Keep the restricted literal reader:
  the launch engine executes JS, which would violate inspection and require definitions before discovery.
- High, fixed - `inventory::inspect` and preflight used unrestricted reads. Use `Artifact::readStream` via
  `input::readArtifact`; share runtime header checks including parameter callbacks. Cache v2 checksums bind
  metadata to file stamps and SNOB header identity, including dictionary and version compatibility. An
  unchanged header cannot prove an unchanged payload; actual loading still validates the full artifact.
- Medium, fixed - `ProjectInventory::refresh` discarded the second origin of duplicate IDs. Keep conflicts
  filterable by either path. Index reverse edges once. Keep per-branch forward diagnostics for useful cycle
  paths. `Preprocessor::projectNodeIds` now requires template syntax and preflight includes graph expansion.
  This is a token scan, not a semantic availability guarantee. A resolved-only query cannot discover missing
  types before registration or cover retained runtime branches. The `project` template namespace is reserved.
- Medium, mitigated - `publishVariants` previously wrote backup bytes during failure recovery. Stage both
  outputs before replacing and restore via same-directory rename. A failed rollback reports the retained
  backup. No crash recovery or concurrent same-node publishing guarantee; disk-full injection not tested.
- Low, consolidated - `LibraryNodeBase::install` now shares native callback registration across builtins,
  routing and project types. Dynamic parameter setters and instance-bound placement remain distinct from
  compile-time native maps. Keep `StructType::visitOpaqueMembers`, `scheduleRootLifetime` and native root
  replay for ownership, failed construction and reverse teardown. No additional MIR registry or TLS.
- Justified separation - M3's host context does not require `FileHandlerBase` or a controller. The backend
  `BackendDllManager` snapshot reserves DLL names and uses SnobFiles, unlike CLI top-level pair discovery.
  Reuse opaque instances and artifact APIs, not backend folder policy. C6 and L6 remain separate consumers.

### Verification and limits

- Debug build and all 106 focused CLI tests passed, including the M4.8 suites plus launch inheritance,
  equivalent optimization spellings, config diagnostics, cache identity, oversized files, conflict filters,
  non-node qualifications, nested modes and reset counts. Branch and working diff whitespace checks passed.
- No HISE build, unit-test execution, exported plugin, native DLL adapter or hardware audio profiling.
  The initial audit did not run the playground; see the refinement below. Inspection uses published settings;
  future CLI flags and runtime-only branches can change actual requirements. No acceptance implied.

### Ownership refinement and verification

- Moved `Storage` and `ownsStorage()` from `DynType` to `ComplexType`. `Value` is the default,
  `Borrowed` describes a rebindable descriptor, and `Owned` requires persistent lifetime. This is separate
  from reference-only parameter policy. Heap element layout, indexing and transfer rules stay on containers.
- Replaced `containsHeapStorage()` and constructor-based inference with one recursive owner query.
  Native placement registration also lives on the base type. Ordinary C++ hooks are adapted at scheduling;
  host-bound hooks use the same result and rollback path. Removed the placeholder project constructor.
- Added CLI checks for both owners, malformed declarations, by-value iteration and compact span traversal
  by reference in JIT and debug. Added failed-placement rollback and retry to the existing native root test.
- Debug verification after refinement: all 1013 SNEX playground cases and 107 CLI tests passed. No
  existing channel mask expectations were changed. `git diff --check` passed.

- accepted: Architectural consolidation and duplication audit

### Interview progress
- Review: Close the workstream with an independent cross-module audit of the full M1 through M4.8 branch diff. Review existing HISE facilities outside the changed files, not just the new code and its tests.
<!-- end interview progress -->

### Acceptance

- Identify the branch base and account for every project change, including tests and new files. Trace each new abstraction back to its callers and compare it with existing implementations and their constraints.
- Review M1 through M4.1 callback discovery and validation, TypeInfo policies, project context, resource paths, wrapping and variant publication. Check that CLI leniency does not weaken deployment validation.
- Review M4.2 through M4.4 JS parsing, defaults, preprocessor handling, discovery, cache, artifact compatibility and dependency extraction against existing parsers, metadata readers and source analysis.
- Review M4.5 through M4.8 native registration, factory ownership, lifetime scheduling, build ordering, freshness, CLI filtering and diagnostics. Trace nested ownership, failure cleanup, session isolation and audio-thread safety across compiler and runtime paths.
- Flag redundant state, unnecessary signature changes, duplicated logic and avoidable abstractions. For each finding record severity, file and symbol evidence, the existing alternative, trade-offs and disposition in HISTORY.md. Explain justified separation and record coverage even where no issue is found.
- Consolidate safe in-scope duplicates, rerun affected Debug CLI regressions and reconcile published documentation. Stop for discussion before out-of-scope rewrites. Record unresolved risks and verification gaps explicitly. Deliver the audit and resulting changes in a separate M4.9 commit.


## _lifecycle - Project transitions

- 2026-12-29: Active -> Completed
