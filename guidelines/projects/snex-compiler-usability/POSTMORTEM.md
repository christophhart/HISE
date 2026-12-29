# Retrospectives - snex-compiler-usability

## 2026-12-29 - Completed

### Closure assessment

**Completed.** PLAN.md and the explicit acceptance entries in HISTORY.md record acceptance of all 12 milestones. The project met its North Star by removing unnecessary callback requirements, making project resources predictable and automating dependency publication while retaining standalone compilation. It delivered a CLI development workflow, not a migration of HISE's backend or language services.

The original proposals survived in intent rather than literally. Callback leniency became a context-dependent deployment policy as well as an offline convenience. Project awareness became deterministic working-directory detection rather than implicit dependence on the last HISE session. Former M5 was transferred to the metadata and editor projects, not implemented here.

### Minimal usage

Prerequisites: Debug `snex_compiler` on PATH and an otherwise empty working directory containing `project_info.xml` with `<ProjectSettings/>`. Run these commands from that project root.

```sh
snex_compiler create '--output:{PROJECT_FOLDER}Probe.snex'
snex_compiler compile --input:"$PWD/DspNetworks/Networks/Probe.snex" --agent --poly
snex_compiler project
snex_compiler project --filter:Probe --public-interface --dependencies --status --agent
snex_compiler validate --input:"$PWD/DspNetworks/Networks/Probe.snob" --agent
snex_compiler validate --input:"$PWD/DspNetworks/Networks/Probe_poly.snob" --agent
```

`project` lists **one logical node, `Probe`**, even though `compile --poly` published two files. The filtered command returns its interface, dependency links and build status as JSON without running DSP or rebuilding. Use `--verbose` for all categories, including compile settings.

The two `validate` commands inspect the individual artifacts instead. Expect `nodeProperties.isPolyphonic` to be `false` for `Probe.snob` and `true` for `Probe_poly.snob`.

Sources: `tools/snex_compiler/test_cli_additions.py::CliAdditions.test_project_variant_publication` and `tools/snex_compiler/test_project_report.py::ProjectReport.test_filters_and_edges`.

### Callback policy and deployment

M1 separated block, frame and cable capabilities. Compilation and serialization permit zero, one or both audio callbacks, including differing channel counts. The original block-only modulation experiment produced 0.25 and 0.0625 across Interpreter, MIR JIT and reloaded SNOB without an unused frame callback. Automatic callback generation was not adopted; validation avoids inventing DSP behavior. [HISTORY.md M1; `test_cli_additions.py::test_processing_capabilities`, `test_cable_without_audio_callbacks`]

M2 deliberately superseded the proposal's universal paired-callback deployment requirement. Hosts validate the modes they actually need during preparation. A one-sample block is not necessarily a frame, and an envelope host can require an additional frame at note-on. Malformed reserved signatures fail at compilation. Preparation failures suppress reset and processing until successful preparation. The shared error collector came from `snex-prepare-exception-safety` M2/M3; this project implemented callback policy and diagnostics. [`NativeNodeFunctionMap.h::prepareForModes`; `OpaqueNode.cpp:160`; SPEC.md M2 refinements]

The distinction between discovery and representation proved important: M4.9's attempted expansion of dynamic capability bits broke legacy export expectations. The final implementation retains the exact paired-mask intersection for export while using independent masks and dynamic fallback for deployment. [`snex_Callable.cpp:788-791`; HISTORY.md M4.9]

### Voice specialization: one project node, two artifacts

M4.1 replaced the single-artifact design. SNOB stores transformed source with the voice count already fixed. Unlike a deferred `RUNTIME_` definition, `NV` cannot be changed when the host loads the file. The compiler therefore specializes the source at publication time, and the host selects an artifact at instance creation. This follows the existing mono/poly selection model in `StaticLibraryHostFactory::initOpaqueNode`.

For example, `project::Filter<NV>` refers to one logical node, `project.Filter`. A parent records the direct dependency ID `Filter`, never `Filter_poly` or a path. The inventory and future catalogue expose one entry. The reserved `_poly` suffix identifies a second implementation, not another public type.

| Published files | `project::Filter<1>` | Polyphonic specialization |
|---|---|---|
| `Filter.snob` only | Mono | Mono fallback |
| Compatible `Filter.snob` and `Filter_poly.snob` | Mono | Poly |
| Orphan, corrupt or incompatible pair | Diagnostic | Diagnostic |

A polyphonic parent can therefore combine a voice-aware child with a fixed mono child. `BuildConfig.Polyphonic` is a node-local publication preference, not an inherited setting. A parent requesting polyphony does not force every dependency to produce a poly variant. Each placement owns independent DSP state, even when two placements select the same artifact.

`compile --poly` builds both variants from the wrapped voice template and checks voice flags, channel count, parameter definitions and callable interface before replacing either file. A successful mono-only publication retires the obsolete poly sibling so a later lookup cannot select stale code. Discovery rechecks the pair when either sibling changes. The same selection rule is intended for future frozen loading; the CLI did not migrate the IDE loader or enable polyphonic XML generation.

Evidence: [M4.1 and M4.3 decisions](HISTORY.md), [host contract](../../snex/runtime.md#cli-project-nodes), `Runtime::checkVoicePair`, `ProjectInventory::Node::select`, `ProjectProvider::create`, `test_project_nodes.py::test_voices` and `test_cli_additions.py::test_project_variant_publication`.

### Project architecture and deviations

- **Context:** M3 activates project mode only when the effective working directory contains `project_info.xml`. Neither `--project`, last-opened project discovery nor wildcard syntax activates it. Ancestor searches provide diagnostic suggestions only. Resource-specific wildcard resolution and explicit-path precedence survived the proposal. This keeps standalone operation independent of HISE application state. [`snex_CommandLineRunner.cpp:2223`; `snex_Cli.cpp::ProjectContext::resolve`; `snex_ProjectReport.cpp:78-82`]
- **Publication and discovery:** M4.1 and M4.3 replaced assumed exposure-gated discovery with automatic, immediate-directory discovery of eligible wrapped artifacts in Networks and ThirdParty. SNOB v10 records wrapping provenance and direct dependencies. Existing v9 artifacts require regeneration despite M1's earlier format preservation. [`snex_CommandLineRunner.cpp::publishVariants`; `SnobRuntime.cpp::Runtime::checkVoicePair`; `snex_ProjectInventory.cpp::refresh`; `SnobArtifact.cpp:340-341,428-431,474`]
- **Build and inspection:** M4.2, M4.4 and M4.6 resolve literal configuration before JS execution, plan the requested dependency closure and reject conflicting inherited settings before publication. Missing or stale project-owned dependencies rebuild in order; third-party artifacts remain immutable. M4.7 filters reports after graph resolution, preserving reverse edges without executing DSP or rebuilding. Inspection may update changed discovery-cache metadata. [`snex_BuildConfig.cpp::BuildConfig::resolve`; `snex_ProjectBuild.cpp::dependency`, `visit`, `run`; `test_project_report.py::test_filters_and_edges`; `ProjectInventory::save`]
- **Runtime ownership:** M4.5 supplies an opaque provider to `ProjectLibraryBuilder`, sharing artifact bytes rather than mutable instances. M4.9 moved persistent ownership policy onto `ComplexType`, replacing constructor-based inference with a recursive query shared by heap and project storage. Existing native lifetime scheduling handles placement, rollback and teardown without a new MIR calling convention or global factory registry. [`snex_ProjectProvider.cpp::ProjectProvider::create`; `snex_jit_NodeLibrary.cpp::ProjectLibraryBuilder`; `snex_jit_ComplexType.h::Storage`; `snex_jit_TypeInfo.cpp::containsOpaqueStorage`; HISTORY.md M4.5/M4.9]

### Implementation obstacles and lessons

The proposed reuse of existing project discovery was not sufficient: the backend still scans `SnobFiles` under a different policy. Reusing the opaque and artifact interfaces rather than the backend's folder conventions preserved the frontend boundary. Similarly, executing the normal JS engine for inspection would violate the inspection contract, justifying a restricted literal reader. [`BackendHostFactory.cpp:443`; `guidelines/snex/runtime.md`; HISTORY.md M4.9]

The final audit exposed differences hidden behind apparently equivalent paths: nested preparation reset children twice, launch promoted inherited definitions to explicit overrides, and metadata discovery bypassed bounded reads and runtime interface checks. Consolidation corrected those paths. The audit also caught an arm64 wrapper-stride mismatch. The lesson is to verify behavioral equivalence at host boundaries, not infer it from similar APIs. [HISTORY.md M4.9; `test_project_nodes.py`; `test_project_inventory.py::test_cache_identity_and_bounded_reads`]

Two other misleading defaults mattered: empty optimization lists meant different things to JIT and export, requiring explicit O2 publication defaults; raw functions could resemble wrapped nodes, requiring explicit artifact provenance rather than callback-shape inference. [HISTORY.md M4.2, M4.3, M4.6]

### HISE tool and workflow friction

Dogfooding exposed a Debug CLI assertion when diagnostics already contained line numbers, macOS `/var` versus `/private/var` project identity mismatches, and a UTF-8 token-offset assertion. The latter was traced to byte subtraction against a character-based iterator and fixed in the parser rather than JUCE. These were distinct from the project-node architecture problems. [HISTORY.md M2, M4.1, M4.8]

Separately, WAV fixtures initially created inputs after their first read, automatic staging omitted new files, the interview tool rejected a writable session and a delegated borrowing audit stalled. Fixture ordering was corrected, the audit was completed directly, and the previously omitted M2/M3 regression files are present in the supplied research. These are workflow issues, not evidence of runtime failures. [HISTORY.md M2-M4.3, M4.8; retrospective completion evidence]

### Verification and remaining limits

Final recorded verification was **107 focused Debug CLI tests and 1013 SNEX playground cases passing**, plus whitespace checks. Earlier suite totals were intermediate checkpoints. Acceptance is established separately by the recorded maintainer decisions. No tests were rerun for this retrospective. [PLAN.md; HISTORY.md M4.9]

The end-to-end fixture covers clean publication, filtered dependency inspection, failed refresh preserving published bytes, corrected publication and execution after source deletion. Additional fixtures cover inheritance conflicts, immutable third-party nodes, cache identity, nested preparation and ownership restrictions. [`test_project_build.py::test_end_to_end`, `test_diamond`, `test_third_party_is_immutable`; `test_project_inventory.py`; `test_project_nodes.py`]

Remaining boundaries are material: paired publication supports ordinary rollback but is not crash-atomic or guaranteed safe for concurrent publication of the same node. Disk-full recovery was not tested. Dependency extraction is a token scan, not semantic proof; cache identity cannot establish payload integrity. Dynamic opaque frame dispatch beyond stereo remains unsupported. Live HISE replay consumption, HISE unit tests, exported plugins, native DLL adapters and hardware audio behavior were not verified. These gaps are not reported failures. [HISTORY.md M3, M4.5, M4.9]

### Handovers and proposal disposition

`snex-compiler-usability` M4.8 completed the producer handover by publishing discovery, dependency, specialization and lifetime contracts in `guidelines/snex/runtime.md` and the shared SNOB documentation. M4.9 consolidated the implementation. The independent reviews supplied findings, not separate implementation ownership. [HISTORY.md M4.8/M4.9]

- `snex-scriptnode-metadata#C6` owns catalogue projection from M4.3 inventory and M4.4 dependency facts. DLL-only interface descriptions without loading DLLs remain undecided.
- `snex-external-editor#L6` owns document selection, refresh and language integration. Its explicit-configuration/enclosing-project/standalone selection differs from CLI activation. Embedded context provision remains undecided. The original proposal's notification strategy and detailed stale-artifact diagnostic policy are not settled by this project's closure.
- XML `--poly` remains guarded. `snex-scriptnode-metadata#C4.1` owns qualified headless metadata; `snex-network-to-snob` M4.1 owns related generation and deployment work. Template placement alone does not establish voice capability or isolation. This did not block handwritten SNEX publication.
- `snex-snob-project-integration` owns production backend integration; SNEX R has separate frozen-loading and exposure policies. The CLI implementation does not establish host migration or DLL interoperability. The separate preparation-safety project requires DLL rebuilds.

Sources: `snex-scriptnode-metadata/{PLAN,HISTORY,FUTURE}.md`; `snex-external-editor/{PLAN,HISTORY,FUTURE}.md`; `snex_Input.cpp:167-168`; `snex-network-to-snob/FUTURE.md`; `snex/SPEC.md`; `snex-snob-project-integration/{PLAN,HISTORY}.md`; `OpaqueNode.h:460`.

For knowledge transfer, `snex-compiler-usability` M2 remains the source owner for the implemented reference-only versus borrowed-opaque distinction in `BORROWING-AUDIT.md`. Its additional candidates, including `FFTCurrentSample&`, are recommendations rather than approved migrations. [`snex_jit_ExternalComplexTypeLibrary.cpp:557,1082`; BORROWING-AUDIT.md]

### Possible follow-ups

- Harden paired SNOB publication against interrupted replacement and concurrent same-node writers, including disk-full and rollback failure injection.
- Exercise replay-by-filename from DspNetworks/Tests/Replay in a live HISE render workflow to verify the remaining M3 interoperability gap.
- Evaluate dynamic opaque frame dispatch beyond stereo as a distinct runtime capability, preserving existing mode and channel validation.
- Use the M2 BORROWING-AUDIT.md recommendations to evaluate FFTCurrentSample& separately before proposing any additional reference-policy migration.
