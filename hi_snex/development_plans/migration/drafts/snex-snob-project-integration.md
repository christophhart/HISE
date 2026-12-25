# snex-snob-project-integration - project nodes and product delivery

North Star: Let developers ship SNOBs alongside native project nodes without distributing the original source files.

Let developers use and distribute SNOB processors alongside native project nodes without shipping the
original SNEX or XML files.

Own S9 production B-D: backend acceptance and safe replacement, distribution policy, then opt-in frontend
consumption. Start with the outstanding phases 7-8 checks. `snex` routes production A directly to
`snex-mir-instance-pointers`. A is the preferred production investment, but only program reuse needs it.
Neither backend checks nor whole-network generation in `snex-network-to-snob` waits for the other.

## What the backend already does (S9 phases 1-6)

`MyFilter.snex` and authoring `MyFilter.xml` produce `DspNetworks/SnobFiles/MyFilter.snob`. The stem gives
hardcoded ID `MyFilter` and scriptnode ID `project.MyFilter`. Keep the same editors and `OpaqueNode` API.
The original phases describe v7 implementation history, not a request to restore that reader.

1. `hi_snex/snex_snob/SnobArtifact.cpp`, `SnobExporter.cpp` and `SnobCallableObject.cpp` carry authoritative
   `CreateData::parameters` via `scriptnode::parameter::encoder` and `parameter::pod`, not duplicate XML data.
   Check zero, one and many parameters: order, IDs, ranges, defaults, interval, skew, inversion, converter,
   page, subgroup and dispatch. Trace `cd.parameters` in `hi_snex/snex_cli/snex_CommandLineRunner.cpp`
   and `snex_CommandLineHelpers.cpp` through `SnexCppConverter::createSnob()`, `Exporter::write` and
   `Artifact::Metadata` to decoding before `SnexCallableObjectNode::createParameters()`.
   Compare `hi_dsp_library/node_api/helpers/ParameterData.{h,cpp}`
   and `hi_snex/snex_cpp_builder/snex_jit_ValueTreeBuilder.cpp`. Load from bytes alone and exercise setters.
   Reject truncated or noncanonical blocks, duplicate/empty IDs, nonconsecutive indices, invalid converters,
   nonfinite values, nonpositive skew, negative interval or missing, duplicate or wrong-signature setters.
2. In `hi_dsp_library/node_api/nodes/OpaqueNode.{h,cpp}`, `create` takes exclusive ownership of a
   `std::unique_ptr<SnexCallableObjectNode>`. `resolvedObjectPtr` and `destructFunc` release it once on the
   host via `callDestructor()`. Keep `SnexCallableObjectBase::Ptr` inside the wrapper, no borrowed overload,
   extra members or factory lifetime tracking. In `hi_snex/unit_test/snex_jit_SnexNodeTest.{h,cpp}`, move
   ownership or use `on.create(nb.compile(*this))`; never inspect moved pointers for channel checks. Release
   caller references, process two independent instances, replace with SNEX or C++, then destroy. Check
   callback/property setup and existing C++ nodes; keep DLL layout intact.
3. `BackendDllManager` snapshots sorted `DspNetworks/SnobFiles/*.snob` on project initialization/change.
   Restart for file edits. Directory and DLL are independently optional. Share immutable `SnobCollection`
   bytes, hashes and metadata, not DSP state. Diagnose bad entries individually. Use `StaticNodeProperties`
   for enumeration without creating runtimes. Keep parsing above `hi_dsp_library`. Each creation finalizes a
   fresh `snex::snob::CallableObject` with `ScriptnodeCallbacks` and a stable polyphonic handler if needed.
   Check finalization before moving a new wrapper into `OpaqueNode::create()`. No full compiler for discovery,
   no runtime retained by the collection, no shared voices or parameter state.
4. `ProjectNodeFactory` replaces `DynamicLibraryHostFactory` directly. Preserve DLL indices and third-party
   offsets. Append visible disk entries after existing entries; reserve DLL, XML and third-party names.
   Diagnose conflicts and filter consistently. Factory-local imports shadow disk only there, never the DLL.
   Keep one `dll::FactoryBase` implementation with optional `ProjectDll::Ptr` and `SnobCollection::Ptr`.
   Centralize bounds and filtered index mapping. Match `getId`, `getHash`, `getWrapperType` (modulation),
   `getNumDataObjects` (per type) and `isThirdPartyNode` to `initOpaqueNode`. Route `deinitOpaqueNode` by
   origin, not current index: only the originating DLL releases DLL instances, never host SNEX wrappers.
   Preserve DLL errors and surface SNOB failures through the host error path; retry clears stale errors.
5. In `hi_core/hi_modules/hardcoded/HardcodedModuleBase.cpp` and `HardcodedModules.cpp`, retain both sources
   across `onDllReload()` without rescanning. Check `getModuleList()`, `hasLoadedButUncompiledEffect()` and
   `setEffect()` in `HardcodedSwappableEffect` consumers: `HardcodedMasterFX`, `HardcodedPolyphonicFX`,
   `HardcodedTimeVariantModulator`, `HardcodedEnvelopeModulator` and `HardcodedSynthesiser`. Select via editor
   and script, including SNOB-only restore. Check runtime target connections, defaults, ranges, modulation
   properties and editor notifications. Preserve `Network` ID, values and data without a preset schema change.
   Validate before disconnecting where possible. Show UI errors; never activate partial nodes or dereference null.
6. Under `hi_scripting/scripting/scriptnode/`, inspect `node_library/BackendHostFactory.cpp`, `Factories.h`,
   `HiseNodeFactory.cpp` and `api/StaticNodeWrappers.cpp`. Register `project` even without a DLL. Use DLL-only
   counts for XML reconciliation and placeholders, never combined counts. Verify `project.MyFilter` alongside
   compiled DLL, XML and third-party nodes. Select `InterpretedNode` or `InterpretedModNode` by metadata;
   check creation in the `initFromDll()` path before initialization and `postInit()`. Edit and persist both
   wrapper types. Reject SNOB references explicitly in C++ network export rather than inventing classes.

## Which evidence survives the format change?

- Only v9 loads. ABI, language and library versions are 1. After callbacks always encode units and scoped
  enum lists, both counts even if zero. Each scope has an owner (empty for global) and ordered identifiers.
  Restore all scopes before parsing. Check `validate --agent` output `parameterEnums` and source-free
  multi-node dispatch. S9 reports 960 playground and 41 CLI passes, not full host acceptance.
- v8 replaced producer-dependent AST layouts such as `AnalysisPass` with locally compiled prepared source.
  Preserve authoring transformations, inactive branch removal, conservative comment/name cleanup, numeric
  deferred `RUNTIME_` branches and exported optimizations including O3. Reject unsupported mixed conditions.
  Retain bounded zstd decoding and shared dictionary 2112658273 (1024 bytes, public training inputs only).
- Regression oracles: inspect decoded source for removed inactive code, comments and private names. Keep
  literals, token separation and directive lines intact. Compare nested deferred branches before/after cleanup,
  including shadowing, collisions and member access. Preserve ambiguous/qualified names, public/native symbols,
  callbacks, parameter IDs and runtime IDs; no reverse map. Define macros outside deferred branches and expand
  ordinary macros in surviving code. Keep raw MIR and unbound host object export rejection (`SnobRuntimeTests.cpp`
  under `hi_snex/snex_snob/` for raw MIR). Source-free means no original files, not no embedded code.
- AsmJit, portable MIR transport, minimal runner and sampled index catalogue retirement are history (Q3).
  Keep native MIR, interpreter, `SnobSourceInterface.cpp`, native bindings, ordinary indices and network
  builders including `ValueTreeBuilder::Format::JitCompiledInstance`, template inheritance, wrapped-node
  transformers, container/parameter/wrapper builders and high-level inliners. No compatibility reader or
  freeze runner. Retain the source dictionary and playground MIR dump, not the sampled catalogue dictionary.

### Historical measurements and fixtures (S9:239-379, not v9 acceptance)

- v8 Debug x64: 18 `tools/snex_compiler/test_cli_additions.py` passes. O3 StretchPlayer: 15362 prepared
  bytes, 4336 compressed, 5093 total; about 2.56 s Debug load. Stereo silence after source deletion did not
  exercise analysis. Windows x64 Debug/Release exports with XML `SpeedPercent` were identical (5137 bytes).
  Delete source and XML; all four producer/consumer pairs matched breakbeat duration, rate, non-silence and
  WAV hash. Release median load 278.39 ms, seven fresh processes after one warmup, not macOS exchange.
- 39/41 sampled source-free scalars passed. Historical fixtures `span/local_definition.h` and `dyn/dyn2simd.h`
  are no longer in the test tree. Their failures also reproduced in direct
  CLI JIT loop type deduction with AutoVectorisation specified. Not a suite result. Of 16 flagged cases,
  float4 survived without the flag; 15 obsolete MIR-failing `toSimd()` examples retired. Keep span/dyn
  `toSimd()` and `isSimdable()` resolution negatives, OpenAPI/completion parity and native C++ array support.
- Dictionary trained on 335 unique cleaned public fixtures, embedded in both endpoints, not each file.
  Private samples risk leaking fragments. Python zstd 1.5.7 level 3, dictionary vs plain: 89 held-out cases
  8332 vs 12446 bytes, median 1.60 vs 2.86 us/file; StretchPlayer 4296 vs 4312 bytes, 25.6 vs 21.9 us.
  Not bundled zstd 1.3.5 timings.
- Retirement checkpoints (playground/CLI): 966/18 after backend cleanup, 958/20 after transport removal.
  O3 StretchPlayer then 5120 bytes, 3/3 audio assertions and unchanged source-free WAV SHA-256
  `a3f083d4e8a71a5580a3ed6eb9e249149fe265f8d6407bd12bb41cb2b1de9733`. Retain local lowering/reload
  tests for frame indices, heap, FFT and production parity; CLI scalar dispatch (comma-separated `run` args),
  channel mismatch, hash, native DSP, wrapped indices and initializers.
- Windows x64 Debug 951/21 after catalogue removal and again after rename. `index_source_parity`: 126 native
  C++ vs direct JIT vs reload configurations, wrapped/clamped boundaries, scalar/frame interpolation and
  fixed/dynamic buffers. Keep three- and four-lane frames in one source-free O3 artifact. Rename preserved
  O3 native peak bytes and numeric override on reload; CLI backend `snob`, playground category `snex_snob`.

## Production B - verify the host before enabling runtime configuration

**Phase 7.** Initial maintainer loading smoke and CLI `test_parameter_ids`, `test_definitions_and_snob` and
`test_snob_mixed_external_data` are reported. The latter delivered tables, slider packs, audio files, filters
and display buffers together without original files in the Debug compiler, including non-default pack length
and value. Trace `NumTables`, `NumSliderPacks`, `NumAudioFiles`, `NumFilters` and `NumDisplayBuffers` from
`StaticNodeProperties` through metadata, callable, wrapper and `OpaqueNode` to existing holders. Do not fork
handling for SNOB. Callback indices are local to `ed.dataType`: `Table 0`,
`Table 1`, `SliderPack 0`. Flatten only for holder lookup. Check no duplicate delivery or surplus tree children.

- Request the maintainer's `Project SNOB factory` run (`node_library/ProjectSnobTests.cpp`): counts,
  `getNumDataSlots()`, initial binding, replace pack zero with a different size, invalid files, snapshot
  lifetime and independent state without a DLL.
- Verify hardcoded `DataWithListener` allocation, delivery, edits, redirection and editors; scriptnode
  `OpaqueNodeDataHolder` bindings, dynamic editors and connections. In both, edit table 1, resize pack 0,
  save and restore, then check delivery to the same slots. Switch embedded/external sources in scriptnode.

**Phase 8.** Check empty, DLL-only, SNOB-only and mixed projects, missing directories, bad files, collisions,
ordering, project changes, DLL reload, swaps, deletion and shutdown. Exercise stereo gain, tails, polyphony,
modulation, table waveshaping, audio files and mixed slots in applicable hosts. Record audio, automation,
modulation, channel mismatch, persistence and source switching. Existing test definitions are not live results.

Include the target guards, regeneration and exchange checks below in B, not just frontend sign-off.

**Validation boundaries.** Use the [wire contract](../../../../guidelines/snex/snob-format.md) for limits.
Require valid ID, `process` and compatible `setExternalData` for declared slots. Check each failure stage:

- `Artifact::readStream` only snapshots bytes. `getPreprocessors` and `matchesPreprocessor` select without
  checksum verification. `readMetadata` checks lengths, checksum, metadata, dictionary ID and declared size,
  not full frame integrity. Reject old versions, malformed definitions, excess bytes, wrong unit cardinality,
  duplicate scopes, empty name lists, duplicate names within a scope or `NumParameters`. No tagged tails.
  Nested `StaticNodeProperties` version mismatch asserts, not a guaranteed rejection.
- `Runtime::parseMetadata` vs `validate`: the latter requires `Artifact::read` (exact frame extent, bounded
  decompression, exact size, UTF-8 without NUL). Exercise truncated, malformed and wrong-dictionary frames.
  Both require matching positive capacity, ABI 1 and one `void(double)` `setParameterN` per index. Neither
  binds nor compiles. Only `load` compiles locally with interpreter off; check finalization before activation.
- Standalone nodes cannot depend on active host callbacks. For host bindings require one callable per ID,
  matching signature and debug flag. Only exported `NoDebugCalls` permits signature-checked debug stubs;
  disabling debug locally does not waive binding. Reject missing active libraries or bindings before use.

**Specialization and replacement.** Keep per-instance compilation until A proves eligible reuse.

1. Supply actual rate, maximum block size, channels and voices. Preserve defaults when unavailable (CLI
   44100/512). Keep `CreateData::numChannels` capacity distinct from current channels. Recompile or reuse
   only for changed referenced values such as `RUNTIME_SAMPLE_RATE` or `RUNTIME_MAX_BLOCKSIZE`. Overlay only
   listed IDs on stored definitions. Reject missing or nonfinite values. With no dependencies skip preprocessing
   and use stored libraries; otherwise preprocess once and replace the list with active includes. Exercise
   conditional libraries, numeric algorithm overrides and nested branches.
2. Use `killVoicesAndCall()` on the loading path. Never compile on the audio thread. Compare parameters,
   order, ranges, defaults, bindings, callback signatures, per-type slots, channels and all node properties
   in the replacement path. `SnobRuntime.cpp` checks unique `(id, abiSignature)` sets and serialized properties,
   not descriptions reconstructed from code. Keep parameter metadata immutable; check setters and use qualified
   signatures for overloads. Exercise compatible internal code/state changes and deliberately incompatible
   branches. Reject differences with a field-specific error, never adapt host metadata.
3. Restore parameters, data and connections, prepare/reset and publish only a valid replacement. Inject
   failures and demonstrate the previous processor still works. Only then specify opt-in numeric runtime
   configuration, distinct from authoring preprocessing and ordinary parameter automation.

At the A boundary, retain per-artifact validation. Active host runtime callables exclude lookup, publication
and additional instances. Never retain script receivers via reuse; stripped debug calls qualify only without
receiver dependencies. Sequential reset does not prove simultaneous isolation or safe teardown.

## Production C - decide what may run

Define product, expansion and preset ownership, lookup, collisions, missing content, unload and version rules.
Keep `SnobCollection` independent of discovery. Decide backend authoring vs distribution trust, including Q7:
v9 does not restore creation context or `#pragma snexclusive` policy. Interface parity does not reapply those
checks. Compare `hi_snex/snex_public/snex_Session.cpp` and `snex_jit_JitCompiler.{h,cpp}` (raw checks default
off) with `hi_snex/snex_cpp_builder/snex_jit_SnexSessionExporter.cpp` (exclusive C++ export rejected).
Specify compatibility diagnostics for older expansions, format, ABI, language, libraries and key changes.

Authenticate distributed content before compilation or reuse. Checksums and obfuscation are not
authentication; native DSP is not sandboxed. Keep IP protection distinct from authorization. No distribution
mechanism is selected here; never require developer private keys on consumers.

## Production D - deliver through the same loading and authorization contracts

Require the relevant B and C contracts. Build `SnobCollection` from approved embedded bytes and reuse the
factory and instance paths for opt-in headless consumption, without backend scanning or IDE code.
Preserve `DspNetwork::createStaticFactory()`, project DLL ABI and compiler-free products without SNOBs.
Prefer native C++ for known static DSP. Support embedded hardcoded processors; define exported
network resolution before lifting explicit rejection. Cover expansion/preset switching, absent or unauthorized
content, teardown and multiple plugin instances. Reauthorize even on cache hits.

Request maintainer Projucer regeneration, desktop, Release, headless and real-host audio checks. Verify backend
with and without `HISE_INCLUDE_SNOB`, guard discovery with `USE_BACKEND && HISE_INCLUDE_SNOB`, and check
frontend/DLL isolation. Keep IDE dependencies out of the source runtime. `HISE_INCLUDE_SNOB=1` requires
`HISE_INCLUDE_SNEX=1` and preprocessing; `HISE_HEADLESS_SNEX_COMPILER=1` omits export. Audit hardcoded version
expectations. Regenerate `tools/snex_playground/test_files/**/*_{win,mac}.snob` from source on producer
platforms, never by binary edits. Check v9 Windows/macOS exchange, Debug/Release parity, native layouts,
callbacks, bounded load costs and binary footprint.
Diagnose trust, compatibility, dependency and compilation cost issues. Record results before
closing each milestone and report failures and measurements to `snex`. HISE builds and unit runs stay with
the maintainer; use only documented scoped tool workflows for their corresponding tools.

No watcher, custom editors, separate namespace, runtime XML or persistent cache. Development reload and
configuration UI are later decisions after safe replacement, not B acceptance requirements.

## Future document relationships

- `maintains` [guidelines/snex/snob-format.md](../../../../guidelines/snex/snob-format.md) for wire and load rules.
- `maintains` [guidelines/snex/runtime.md](../../../../guidelines/snex/runtime.md) for backend and host delivery.
- `references` [guidelines/snex/callables.md](../../../../guidelines/snex/callables.md) for receiver lifetime.

Provenance: [S9](../../migration_payload/SNOB_PROJECT_NODE_INTEGRATION_PLAN.md),
[I](../../migration_payload/MIR_INSTANCE_POINTER_PLAN.md), [ownership](../ARCHITECTURE.md),
[inventory](../INVENTORY.md) and [Q3/Q7](../CLAIM_RESEARCH.md). These links are context, not gates.
