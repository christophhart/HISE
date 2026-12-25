# SNOB project node integration

Main project roadmap. The original implementation and verification records are followed by the
[production roadmap](#production-roadmap).
Next: [MIR instance pointers and reusable compiled programs](MIR_INSTANCE_POINTER_PLAN.md).

Status: Project node loading passed the maintainer's initial smoke test. Mixed external data fixes implemented.
The Debug compiler build and three focused CLI tests (`test_parameter_ids`, `test_definitions_and_snob`,
`test_snob_mixed_external_data`) passed. The CLI test covers all five data types in one source-free SNOB.
Current: format 9 only. Recompile all older artifacts. ABI, language and library versions remain 1.
The prepared source payload is unchanged. After the callback list, metadata always contains the
parameter unit list and a uint16 scope count followed by (owner string, ordered identifier list)
pairs. Empty owner means global scope. Both counts are present even when zero. No tagged tails.
Restore all scopes before parsing. `validate --agent` exposes these as `parameterEnums`.
Verified with 960 playground and 41 CLI cases, including source-free multi-node parameter dispatch.

Historical update: format 8 source payload implemented and tested in the Debug CLI. Phases 1-8 describe the format 7
baseline. Windows x64 Debug/Release cross-loading passed. The maintainer's `Project SNOB factory` run,
cross-platform checks, live host integration and fixture regeneration remain pending.

## Goal and decisions

Load precompiled SNEX objects alongside C++ project DLL nodes in the HISE backend.
Use the existing `OpaqueNode` path for processing, parameters, modulation, external data and editors.

```text
Authoring                         Deployment
MyFilter.snex + MyFilter.xml  ->  DspNetworks/SnobFiles/MyFilter.snob
```

- The filename stem is the hardcoded module ID (`MyFilter`) and scriptnode ID suffix (`project.MyFilter`).
- Keep the common `project` namespace. Append SNOB entries after existing entries, sorted by filename.
- The directory and DLL are independently optional. No XML sidecar is required at runtime.
- Discover artifacts at project initialization. Restart HISE to pick up changes. No watcher or reload action.
- Bump the unpublished SNOB format from 6 to 7. Reject older formats and regenerate test artifacts from source.
  Do not implement a compatibility reader or migration path.
- Backend only. Keep the frontend static factory and project DLL ABI unchanged.

## Architecture

```text
HardcodedSwappableEffect        BackendHostFactory (project.*)
           |                               |
           +---------------+---------------+
                           |
                 ProjectNodeFactory : dll::FactoryBase
                     /                 \
             ProjectDll::Ptr      SnobCollection::Ptr
                     \                 /
                       OpaqueNode
```

Rename `DynamicLibraryHostFactory` to `ProjectNodeFactory`. Extend it directly rather than adding a second
`FactoryBase` implementation and a composite factory. Share immutable artifact data per project, never mutable
DSP instances. Preserve the existing `FactoryBase` consumer API where possible.

## Phase 1 - Self-contained SNOB artifacts

Primary files:

- `hi_snex/snex_snob/SnobArtifact.{h,cpp}`
- `hi_snex/snex_snob/SnobExporter.{h,cpp}`
- `hi_snex/snex_snob/SnobCallableObject.cpp`
- `hi_dsp_library/node_api/helpers/ParameterData.{h,cpp}`
- `tools/snex_compiler/Source/snex_CommandLineRunner.cpp`

Tasks:

- [x] Store decoded parameter PODs in `snex::snob::Artifact::Metadata`. Write and read a bounded,
      length-prefixed block within the existing metadata size limit. Allow empty parameter lists.
- [x] Set `FormatVersion` to 7. Leave the runtime ABI version unchanged for this metadata-only change.
      Report unsupported versions clearly. Update metadata inspection output and format documentation.
- [x] Reuse `scriptnode::parameter::encoder` and `parameter::pod` serialization as used in
      `hi_snex/snex_cpp_builder/snex_jit_ValueTreeBuilder.cpp`. Add an encoder input for the existing
      `std::vector<parameter::pod>` if needed. Do not round-trip through XML or invent another encoding.
- [x] Pass `CreateData::parameters` through `SnexCppConverter` and the SNOB exporter. Check all export
      paths, including `snex_compiler`, which already reads the authoring XML in `getParameterList()`.
- [x] Decode embedded definitions before `SnexCallableObjectNode::createParameters()` uses them. Treat the
      artifact as authoritative for standalone loading. Do not append duplicates to source-supplied parameters.
- [x] Validate data bounds, parameter counts, IDs, indices and callback mappings before invoking callbacks.
      Return an actionable error for corrupt data or unresolved parameter callbacks.
- [ ] Audit test fixtures, including `tools/snex_playground/test_files/**/*_{win,mac}.snob`. Regenerate
      version-dependent samples from their sources on the appropriate producer platforms. Check hardcoded
      version expectations and cross-platform producer/consumer tests. Do not hand-edit binary fixtures.

Acceptance: Load from bytes alone without source or XML. Verify parameterless, single and multi-parameter nodes.
Round-trip IDs, order, range, default, interval, skew, inversion, text converter, page and subgroup. Exercise the
callbacks. Reject truncated blocks, mismatched callbacks and old formats cleanly.

## Phase 2 - Exclusive ownership of the SNEX wrapper

Primary files:

- `hi_dsp_library/node_api/nodes/OpaqueNode.{h,cpp}`
- `hi_snex/unit_test/snex_jit_SnexNodeTest.{h,cpp}`

Replace the non-owning overload rather than retaining two modes:

```cpp
void create(std::unique_ptr<SnexCallableObjectNode>&& node);
```

- [x] Transfer ownership using the existing `resolvedObjectPtr` and `destructFunc` mechanism. Register a
      host-side delete callback for the wrapper. Ensure `callDestructor()` releases it exactly once on
      replacement and destruction. Preserve existing callback registration and property/parameter setup.
- [x] Keep `SnexCallableObjectBase::Ptr` inside the wrapper. No new reference counting, `OpaqueNode` members,
      factory lifetime bookkeeping or layout changes.
- [x] Update callers to use `on.create(nb.compile(*this))` or `std::move`. Replace the stack-based test
      wrapper with an owned instance. Avoid reading moved-from pointers in channel configuration tests.

Acceptance: Release caller references, then process successfully. Test SNEX-to-SNEX and SNEX-to-C++ replacement,
final destruction, and independent state in two instances. Existing C++ opaque nodes remain unaffected.

## Phase 3 - Shared project SnobCollection

- [x] Introduce a lightweight reference-counted `SnobCollection` with entries containing ID, artifact bytes,
      decoded static metadata and content hash. Expose read-only metadata queries and node creation.
- [x] Keep `hi_dsp_library` independent of `hi_snex`. Place SNOB parsing and runtime construction in a
      higher-level module. Use a narrow interface or creation callback at the module boundary if needed.
- [x] Initialize one collection per project alongside `BackendDllManager`, independently of DLL load success.
      Scan only `DspNetworks/SnobFiles/*.snob`. Sort deterministically. Replace the collection on project change.
- [x] Check container integrity and basic node metadata on discovery. Report invalid files individually.
      Full runtime validation and callback binding happen on instantiation. Standalone nodes cannot use host callbacks.
      Do not instantiate native DSP runtimes just to enumerate names, slots or wrapper types.
- [x] Obtain modulation status, polyphony, channel support and external data slots from `StaticNodeProperties`.
      Distinguish the artifact's channel capacity from the current processing channel count. Pass the encoded capacity
      through `CreateData::numChannels`; `snex::snob::CallableObject` now uses it for validation and loading.
- [x] For each requested instance, configure `SnexCallableObjectBase::CreateData` for `ScriptnodeCallbacks`,
      including the applicable polyphonic context and stable lifetime for any referenced handler. Construct a
      fresh `snex::snob::CallableObject` from bytes. Finalize runtime callables and check the result before use.
- [x] Assign the callable to a new `SnexCallableObjectNode` and move the wrapper into `OpaqueNode::create()`.
      Do not retain runtime objects in the collection.

Acceptance: Discovery works without a DLL or full compiler. Multiple processors share the artifact snapshot,
not voices, parameters or other instance state. Missing directories are harmless. Invalid files are diagnosed.

## Phase 4 - Unified ProjectNodeFactory

Primary files: `hi_dsp_library/node_api/nodes/OpaqueNode.{h,cpp}` and existing factory call sites.

- [x] Rename the host factory and accept optional `ProjectDll::Ptr` and `SnobCollection::Ptr` sources.
- [x] Preserve every DLL index. Append visible SNOB entries after the DLL range. Centralize bounds checks and
      mapping from combined indices to collection entries. Expose the DLL-only count for scriptnode registration.
- [x] Preserve existing DLL and XML project entries on ID collisions. Diagnose and omit conflicting SNOB IDs.
      Keep the visible list and dispatch mapping consistent even when entries are filtered.
- [x] Route factory queries as follows:

| Method | DLL range | SNOB range |
|---|---|---|
| `getId` | Existing ID | Filename stem |
| `initOpaqueNode` | Existing DLL creation | Instantiate from artifact |
| `getNumDataObjects` | DLL metadata | Static slot count by type |
| `getWrapperType` | DLL metadata | Static modulation status |
| `getHash` | Existing hash | Artifact content hash |
| `isThirdPartyNode` | Existing classification | Do not affect DLL third-party offsets |

- [x] Route `deinitOpaqueNode` by actual node origin, not current list index. DLL instances must be released
      through the originating DLL; host-owned SNEX wrappers must never cross that boundary. Use the existing
      destruction callback to identify host-owned wrappers if feasible without changing the `OpaqueNode` ABI.
- [x] Preserve DLL error handling and expose SNOB creation failures through the host error path. Clear stale
      errors on subsequent attempts. Keep existing DLL reload behavior without rescanning SNOB files.

Acceptance: Empty, DLL-only, SNOB-only and mixed projects all work. Check ordering, collisions, switching,
DLL reload, processor swaps and teardown with both node origins.

## Phase 5 - Hardcoded modules

Primary files: `hi_core/hi_modules/hardcoded/HardcodedModuleBase.{h,cpp}` and `HardcodedModules.cpp`.

Applies to `HardcodedMasterFX`, `HardcodedPolyphonicFX`, `HardcodedTimeVariantModulator`,
`HardcodedEnvelopeModulator` and `HardcodedSynthesiser`.

- [x] Supply both project sources at backend factory construction and in `onDllReload()`. Leave frontend
      `DspNetwork::createStaticFactory()` unchanged.
- [x] Reuse `getModuleList()` for editor and scripting selection. Check `hasLoadedButUncompiledEffect()` and
      restoration paths for SNOB-only projects.
- [x] Fix `setEffect()` failure handling to avoid dereferencing a null node.
      Validate the replacement before disconnecting a working instance where possible. Report errors to the UI.
- [x] Reuse runtime target connection, external data allocation, prepare/reset, channel checks, parameter
      defaults and ranges, modulation properties and editor notifications. Avoid SNOB-specific UI.
- [x] Persist the existing `Network` ID, parameter values and external data. No preset schema changes.

Acceptance: Select, play, automate, switch and restore nodes with and without a DLL. Verify invalid replacements
cannot leave a partially initialized node active or cause a null dereference.

## Phase 6 - Scriptnode project registration

Primary files under `hi_scripting/scripting/scriptnode/`:

- `node_library/Factories.h`, `node_library/HiseNodeFactory.cpp`, `node_library/BackendHostFactory.cpp`
- `api/StaticNodeWrappers.{h,cpp}`

- [x] Keep `BackendHostFactory::getId()` equal to `project`. Use `ProjectNodeFactory` and ensure registration
      occurs without a loaded DLL.
- [x] Preserve reconciliation of compiled DLL networks, XML networks, third-party nodes and uncompiled
      placeholders. Use the DLL-only count for existing offset logic, then append SNOB entries separately.
      Do not substitute the combined count into the existing XML network indexing algorithm.
- [x] Reuse `InterpretedNode` and `InterpretedModNode` based on wrapper metadata. Reuse `initFromDll()`
      or rename it locally to `initFromFactory()`. Check creation success before initialization and `postInit()`.
- [x] Detect SNOB-backed project nodes during C++ network export. Emit an explicit unsupported-export error
      rather than generating references to C++ classes that do not exist.

Acceptance: `project.MyFilter` works in SNOB-only and mixed projects. Existing XML and third-party nodes remain
available. Verify effect and modulation wrappers, parameter editing, persistence and export diagnostics.

## Phase 7 - External data verification

Existing path: `StaticNodeProperties` -> artifact metadata -> `snex::snob::CallableObject` -> SNEX wrapper ->
`OpaqueNode` -> host data holders. Reuse this path instead of adding SNOB-specific data handling.

- [x] Verify `NumTables`, `NumSliderPacks`, `NumAudioFiles`, `NumFilters` and `NumDisplayBuffers` in compiled
      SNOB metadata and actual CLI callback delivery, including a non-default slider pack length and value.
- [x] Use indices local to `ed.dataType` in project node callbacks. Two tables and one slider pack receive
      `Table 0`, `Table 1`, `SliderPack 0`. Flattened offsets are for holder lookups only. Remove the redundant
      global-index callback after scriptnode slot initialization and avoid surplus ValueTree children.
- [ ] Run `Project SNOB factory` to check factory counts, `getNumDataSlots()`, initial slot binding and
      replacement of slider pack zero with a differently sized buffer.
- [ ] Verify hardcoded `DataWithListener` allocation, initial delivery, content changes, redirection and editors.
- [ ] Verify scriptnode `OpaqueNodeDataHolder` bindings, dynamic editors and external connections.
- [ ] In both hosts, edit table 1 and resize slider pack 0, save and restore, and verify data still reaches
      the same slots. In scriptnode, switch between embedded and external data and check the new source.

## Phase 8 - Regression and integration checks

- [x] Extend existing SNEX tests for format, parameters, ownership, static metadata and callbacks.
- [x] Add `hi_scripting/scripting/scriptnode/node_library/ProjectSnobTests.cpp` for invalid files,
      snapshot lifetime, mixed slot counts and independent instance state without a DLL.
- [ ] Cover discovery, ordering, collisions, bad artifacts, missing directories, no DLL and project switching.
- [ ] Manually exercise stereo gain, a tail-producing effect, polyphonic processing, a modulation source,
      a table waveshaper, an audio file processor and a mixed-slot node in applicable hosts.
- [ ] Check audio, automation, modulation, channel mismatch, external changes, preset restore, switching
      between node sources, deletion and project shutdown.
- [ ] Verify backend builds with and without `HISE_INCLUDE_SNOB`. Guard IDE integration with
      `USE_BACKEND && HISE_INCLUDE_SNOB` where appropriate. Keep the source runtime free of IDE
      dependencies. Verify frontend and project DLL targets do not acquire backend discovery code.
- [ ] Follow repository test rules: HISE builds and unit test runs are maintainer-run. Use only the documented
      scoped tool workflows when working on the corresponding tools.

## Format 8 - Prepared SNEX source payload (CLI milestone)

Replace the lowered AST, which embeds producer-specific native sizes (notably `AnalysisPass`), with
self-contained source compiled against the consuming target's native types. Bump the unpublished format;
no compatibility reader. Keep project discovery, node ownership and metadata-only inspection intact.

### Design constraints

- Compile independently per instance. No cache, shared machine code or MIR calling convention changes.
- Retire the portable lowered AST exporter, loader and minimal AST runtime path once source loading has
  parity. Retain the MIR compiler and shared native bindings. Do not retain a second distribution format.
- Define format, language, native library and dictionary compatibility in the header redesign.
- Support native libraries and host-provided external callbacks where available. Resolve imports against
  the host and report unavailable dependencies before activation. Publisher trust policy is undecided.

### 1. Authoring preprocessing and specialization

- [x] Apply source transformations and authoring definitions at export. Physically exclude inactive code.
      Preserve deferred `RUNTIME_` expressions and conditionals, including nested branches. Resolve ordinary
      macros in surviving branches. Reject unsupported mixed conditions rather than silently dropping code.
- [x] Record the remaining runtime identifiers in the header after authoring preprocessing. Accept numeric
      values only, including host `RUNTIME_SAMPLE_RATE` and `RUNTIME_MAX_BLOCKSIZE` and user algorithm modes.
- [x] Runtime definitions may only change internal DSP. Record a canonical public interface at export.
      Compare each compiled specialization against it before activation: parameter IDs, order, ranges,
      defaults and bindings, callback signatures, per-type data slots, channel configuration and all node
      properties must match. Reject mismatches with a field-specific diagnostic, never adapt host metadata.
      Test deliberately incompatible branches as well as compatible changes to internal state and code.

### 2. Export-time source cleanup

- [x] Strip comments without touching quoted literals, joining tokens or breaking directive line boundaries.
- [x] Conservatively obfuscate variable names and their references, respecting scope, shadowing, member
      access and all retained conditional branches. Preserve public names, native symbols, callback contracts,
      parameter IDs and runtime definitions. Check for collisions and avoid persisting a reverse name map.
- [x] Inspect decoded fixtures for removed comments, excluded code and original private variable names.
      Compare behavior before and after cleanup across runtime branches. This is obfuscation, not secrecy.

### 3. Zstd compression

- [x] Extend the existing SNOB zstd path with a shared dictionary trained offline on representative,
      redistributable SNEX samples after preprocessing, comment removal and obfuscation. Do not train on
      private projects: dictionary bytes can contain literal source fragments.
- [x] Embed the same fixed dictionary in exporter and consumer, not in each artifact. Check the dictionary
      ID before decoding, retain size limits and reject mismatched, truncated or malformed frames.
- [x] Benchmark against plain zstd on held-out small and large nodes. Measure compressed sizes, dictionary
      footprint, first-batch and repeated decode times before selecting the dictionary size.

### 4. Consumption and verification

- [x] Skip runtime preprocessing entirely for an empty dependency list. Otherwise preprocess once with the
      supplied values and collect active includes in that pass. CLI defaults: 44100 Hz and 512 samples.
      Resolve native libraries and compile locally using the exported optimization list, including O3.
- [ ] Supply actual processing specs from HISE when available. Ensure all compilation is off the audio thread.
- [ ] At host integration, recompile through `killVoicesAndCall()` on the loading thread if a referenced
      specialization value changes. Defer detailed lifecycle design; do not block source payload work on it.
- [ ] Validate Debug/Release cross-loading, native layouts, callback parity and metadata-only discovery.
      Regenerate fixtures and repeat the existing project integration checks.

### CLI verification record

- Debug x64 build and 18 tests passed using `py -3.14 -B tools/snex_compiler/test_cli_additions.py -v`.
  Tests cover source deletion, conditional libraries, numeric overrides, missing definitions, incompatible
  interfaces, debug callbacks, dictionary mismatch, comments, identifier cleanup and all five slot types.
- StretchPlayer at O3: 15362 prepared UTF-8 bytes, 4336 compressed bytes, 5093 bytes including metadata.
  A fresh CLI process passed a stereo silence test after removing the temporary source. Not an audio-quality
  test of the active sample analysis path. Debug load took about 2.56 seconds, not a Release benchmark.
- Windows x64 O3 cross-build: Debug and Release exported identical 5137-byte StretchPlayer artifacts
  with the SpeedPercent XML parameter. After removing source and XML, all four producer/consumer pairs
  passed the original breakbeat fixture (duration, sample rate, non-silent output). All rendered WAV files
  had the same hash. Release SNOB loading median 278.39 ms over seven fresh processes after one warmup.
- 39/41 sampled playground scalar fixtures returned their expected values from source-free artifacts.
  `span/local_definition.h` and `dyn/dyn2simd.h` also failed in direct CLI JIT mode (loop type deduction;
  both specify AutoVectorisation). This was a CLI sample, not the playground suite.
- Dictionary ID 2112658273, 1024 bytes trained on 335 unique cleaned public fixtures. On 89 held-out
  fixtures, zstd 1.5.7 level 3 produced 8332 vs 12446 bytes; median decode 1.60 vs 2.86 us per file.
  On StretchPlayer alone, the same Python benchmark measured 4296 vs 4312 bytes and 25.6 vs 21.9 us.
  These measurements are not timings of HISE's bundled zstd 1.3.5.
- Limitations: define macros outside deferred branches. Qualified and ambiguous identifiers are preserved.
  Parameter metadata is immutable header data; every specialization must bind the same public signatures.
  Format 8 was superseded by format 9. Regenerate older files from authoring source.

## Retirement - MIR as the only native SNEX backend

- [x] Remove AsmOptimisation from presets and newly exported metadata, AsmCleanupPass and its callers.
- [x] Retire AutoVectorisation and LoopVectoriser. Baseline CLI check of all 16 flagged fixtures: the
      float4 argument case passed and now runs without the flag. The other 15 used toSimd(), which
      already failed on MIR. Removed the 15 obsolete SNEX examples and both toSimd() and isSimdable()
      from the SNEX API. Verified all four span/dyn calls fail resolution, OpenAPI matches completion,
      and 966 playground tests pass. Native C++ array methods and tests, the float4 alias and ordinary
      vector operations remain available.
- [x] Remove AsmJit emitters, assembly register infrastructure, backend guards, unity includes and vendored
      sources. Keep MIR lowering markers, MIR disassembly and interpreter support.
- [x] Verify Debug CLI and playground before removing the legacy AST runtime. 966 playground tests and
      18 CLI tests passed, plus OpenAPI/completion parity. Migrated obsolete transport assertions in
      frame-index, heap, FFT and production parity tests to local lowering and source reload checks.
      O3 StretchPlayer with XML exported 5120 bytes; after deleting the temporary SNEX and XML, the
      breakbeat test passed all three assertions and the render matched the prior SHA-256 prefix.

## Retirement - portable MIR transport

- [x] Retire the standalone minimal runner, its scripts and the playground AST payload dump. Move scalar
      dispatch, channel mismatch, hash, native DSP, wrapped index and initializer checks to the compiler CLI.
      Fix comma-separated scalar arguments in `run` uncovered by the migration.
- [x] Delete format 7, lowered AST encoding, portable layout and import reconstruction, pointer transport
      audits and transport-only tests. Keep local typed MIR lowering, native bindings,
      the interpreter and checks that reject raw MIR and unbound host functions at export.
- [x] Use `HISE_INCLUDE_SNOB=1` with `HISE_INCLUDE_SNEX=1` and the preprocessor enabled. Share local root
      ABI discovery in `SnobSourceInterface.cpp`. Exclude the exporter for `HISE_HEADLESS_SNEX_COMPILER=1`.
- [x] Windows x64 Debug: 958 playground cases and 20 CLI tests passed. O3 StretchPlayer exported 5120 bytes.
      After source and XML deletion, 3/3 audio assertions passed and the rendered WAV was byte-identical
      to the pre-retirement result (SHA-256 a3f083d4e8a71a5580a3ed6eb9e249149fe265f8d6407bd12bb41cb2b1de9733).
- [ ] Maintainer: regenerate affected Projucer projects and check Release, headless and HISE configurations.
      Recheck Windows/macOS exchange and regenerate old fixtures separately. No compatibility reader.

## Retirement - sampled index MIR catalog

- [x] Remove the generated fragments and their dictionary, extraction, request descriptors, `IndexAccess`
      lowering, pack/unpack commands, sample generation and catalog-only tests. Keep ordinary index types,
      the SNOB source compression dictionary and the playground MIR dump.
- [x] Replace fixture-dependent tests with `index_source_parity`: 126 configurations comparing native C++
      with direct JIT and reloaded SNOB execution. Check wrapped/clamped boundaries, scalar and frame
      interpolation and fixed/dynamic buffers. Test three- and four-lane frames in a single source-free
      O3 CLI artifact. Windows x64 Debug: 951 playground cases and 21 CLI tests passed.

## SNOB naming cleanup

- [x] Move the implementation to `hi_snex/snex_snob/`. Use `snex::snob::{Artifact, Exporter, Runtime,
      CallableObject, Expression}` with `Snob`-prefixed implementation filenames. Update callers, unity
      includes, dictionary tooling and the `snex_snob` playground test category.
- [x] Windows x64 Debug: 951 playground cases and 21 CLI tests passed. A format 8 O3 fixture with a
      native peak node and runtime definition exported byte-identically before and after the rename.
      The renamed consumer ran the original artifact without source and honored the numeric override.
      Dictionary ID 2112658273 and CLI backend ID `snob` are unchanged.

## Separate follow-up project

See [Scriptnode network to SNOB](SCRIPTNODE_NETWORK_TO_SNOB_PLAN.md). For that work,
preserve `ValueTreeBuilder::Format::JitCompiledInstance`, template inheritance, wrapped-node transformers,
container, parameter and wrapper builders, high-level inliners and native node bindings. The obsolete
network freeze runner is not required by the planned XML exporter.

## Production roadmap

The format 8 CLI milestone established correctness with one compilation per instance. The following work
extends that baseline. It does not depend on the separate scriptnode XML compiler project. Check off each
milestone only after recording its verification results here.

### A. Reusable MIR programs and in-memory caching

Detailed implementation: [MIR instance pointers and reusable compiled programs](MIR_INSTANCE_POINTER_PLAN.md).

- [ ] Refresh Release and headless baselines after the compiler optimizations and backend cleanup. Measure
      cold load, repeated loads, peak and retained memory, binary size and DSP throughput.
- [ ] Separate shared machine code from instance-relative storage. Preserve the format 9 public interface,
      independent native lifetimes, ordinary JIT behavior and sequential CLI scenarios.
- [ ] Prove simultaneous independent execution and safe teardown before caching. Active host runtime callables
      prohibit cache lookup, publication and additional instances. Never extend a script API object's lifetime
      through the cache. Stripped debug calls qualify only if no receiver dependency remains.
- [ ] Reuse eligible live programs by compilation identity and referenced specialization values. Measure
      warm instantiation and memory savings before considering longer retention or disposable disk caches.

### B. HISE loading, specialization and replacement

- [ ] Complete the outstanding backend acceptance checks in phases 7-8. Use metadata-only project discovery
      where appropriate, validate the full artifact before execution and distinguish stripped debug signatures
      from unavailable active bindings. Keep the existing DLL ordering and project node IDs.
- [ ] Supply actual sample rate, maximum block size, channel and voice counts. Use the existing defaults when
      specs are unavailable. Recompile or reuse a matching program only when a referenced value changes.
- [ ] Prepare replacements on the loading thread through `killVoicesAndCall()`. Validate the unchanged public
      interface, restore parameters, external data and connections, and retain the previous instance on failure.
- [ ] Once replacement is reliable, define an opt-in numeric runtime configuration API. Keep authoring-time
      preprocessing, runtime specialization and ordinary parameter automation distinct.

### C. Distribution, signing and encryption

- [ ] Define ownership and lookup for product, expansion and preset artifacts. Keep `SnobCollection`
      independent of filesystem discovery. Specify collision, missing-content, unload and version policies.
- [ ] Establish the trust policy for backend authoring and distributed products. Evaluate existing HISE key
      management and signed resource manifests versus individual artifact signatures. Authenticate distributed
      content before compilation or cache reuse. Checksums and obfuscation do not establish authenticity.
- [ ] Decide whether confidentiality belongs in existing encrypted product/expansion resources or an artifact
      envelope. Avoid duplicate encryption layers. Keep signing independent of optional IP protection and
      ensure distribution does not require developer private keys on the consuming system.
- [ ] Specify compatibility rules for format, ABI, language and library versions, including older expansions,
      unsupported dependencies, key changes and actionable errors. Do not treat trusted native DSP as sandboxed.

### D. Frontend plugin embedding and content delivery

- [ ] Add opt-in headless SNOB consumption to exported plugins. Embed approved resources, construct the
      collection from bytes and reuse the factory and instance paths without backend filesystem or IDE code.
      Products without SNOBs should not acquire the compiler dependency. Preserve the project DLL ABI.
- [ ] Support embedded hardcoded processors and define how exported networks resolve SNOB-backed project
      nodes. Keep explicit rejection until supported. Static DSP known at export should still use native C++.
- [ ] Extend the same loading path to expansion and preset content. Test switching, missing or unauthorized
      content, teardown and reuse across plugin instances. Never bypass product authorization on a cache hit.
- [ ] Verify desktop target and headless configurations with the maintainer. Check Windows/macOS cross-loading,
      Debug/Release parity, fixture regeneration, real host audio, bounded loading costs and binary footprint.
      Add diagnostics for compatibility, trust failures, dependencies and compilation costs as needed.

### Outside the current milestones

No persistent cache format, filesystem watching, custom editors, runtime XML sidecars or separate project
namespace. Evaluate explicit development reload and runtime configuration UI only after safe instance
replacement is established. Any future disk cache is disposable internal data, not a distribution format.
