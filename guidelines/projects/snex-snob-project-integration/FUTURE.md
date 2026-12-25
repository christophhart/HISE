# Outstanding work - snex-snob-project-integration

### Initialization review

- Production B names phases 7-8 and separately specifies specialization and replacement without a numbered identity. The latter is represented as `B.replacement`; confirm whether it is a separate acceptance milestone or part of Phase 8.
- Production D requires the relevant B and C contracts. The source does not identify a narrower subset of the B acceptance checks for frontend delivery.

### Outstanding notes

- `snex` routes production A directly to `snex-mir-instance-pointers` ([I](../../../hi_snex/development_plans/migration_payload/MIR_INSTANCE_POINTER_PLAN.md), [ownership](../../../hi_snex/development_plans/migration/ARCHITECTURE.md)). A is the preferred production investment, but only program reuse needs it. Backend checks and whole-network generation in `snex-network-to-snob` do not wait for each other.
- Development reload and configuration UI are later decisions after safe replacement, not B acceptance requirements.

## M7 - Production B - verify mixed external data in backend hosts

- Trace `NumTables`, `NumSliderPacks`, `NumAudioFiles`, `NumFilters` and `NumDisplayBuffers` from `StaticNodeProperties` through metadata, callable, wrapper and `OpaqueNode` to existing holders.
- Obtain the maintainer's `Project SNOB factory` run (`node_library/ProjectSnobTests.cpp`).
- Verify hardcoded `DataWithListener` allocation, delivery, edits, redirection and editors, and scriptnode `OpaqueNodeDataHolder` bindings, dynamic editors and connections.

### Acceptance

- Verify counts, `getNumDataSlots()`, initial binding, replacement of pack zero with a different size, invalid files, snapshot lifetime and independent state without a DLL.
- Verify callback indices `Table 0`, `Table 1`, `SliderPack 0` are local to `ed.dataType`, with flattening only for holder lookup. Check for duplicate delivery and surplus tree children.
- In both hosts, edit table 1, resize pack 0, save and restore, then verify delivery to the same slots. Switch embedded/external sources in scriptnode.

## M8 - Production B - establish backend host, validation and target acceptance

- Exercise empty, DLL-only, SNOB-only and mixed projects, missing directories, bad files, collisions, ordering, project changes, DLL reload, swaps, deletion and shutdown. Existing test definitions are not live results.
- Exercise stereo gain, tails, polyphony, modulation, table waveshaping, audio files and mixed slots in applicable hosts. Record audio, automation, modulation, channel mismatch, persistence and source switching.
- Verify the failure boundaries in the [wire contract](../../snex/snob-format.md), including valid ID, `process` and compatible `setExternalData` for declared slots.
- Obtain maintainer Projucer regeneration, desktop, Release, headless and real-host audio checks. Audit hardcoded version expectations. Regenerate `tools/snex_playground/test_files/**/*_{win,mac}.snob` from source on producer platforms, never by binary edits.
- Check target guards, frontend/DLL isolation and v9 Windows/macOS exchange in B rather than deferring them to frontend sign-off.

### Acceptance

- Verify zero, one and many parameters from bytes alone, including order, IDs, ranges, defaults, interval, skew, inversion, converter, page, subgroup, dispatch and setter behavior. Reject truncated or noncanonical blocks, duplicate/empty IDs, nonconsecutive indices, invalid converters, nonfinite values, nonpositive skew, negative interval and missing, duplicate or wrong-signature setters.
- Release caller references, process two independent instances, replace with SNEX or C++, then destroy. Check callback/property setup, existing C++ nodes and DLL layout. Verify conflicts, filtered indices, origin-specific teardown, error reporting and clearing stale errors on retry.
- Check `getModuleList()`, `hasLoadedButUncompiledEffect()` and `setEffect()` in `HardcodedMasterFX`, `HardcodedPolyphonicFX`, `HardcodedTimeVariantModulator`, `HardcodedEnvelopeModulator` and `HardcodedSynthesiser`. Select via editor and script, including SNOB-only restore. Check runtime target connections, defaults, ranges, modulation properties, editor notifications and `Network` persistence.
- Verify `project.MyFilter` alongside compiled DLL, XML and third-party nodes. Edit and persist `InterpretedNode` and `InterpretedModNode`; check failure before initialization and `postInit()` in `initFromDll()`. Verify explicit C++ network export rejection.
- Check `validate --agent` output `parameterEnums` and source-free multi-node dispatch. Reject old versions, malformed definitions, excess bytes, wrong unit cardinality, duplicate scopes, empty name lists, duplicate names within a scope or `NumParameters`. Do not assume nested `StaticNodeProperties` version mismatch guarantees rejection.
- Distinguish byte snapshot, preprocessor selection, metadata validation, full artifact validation and local compilation. Exercise truncated, malformed and wrong-dictionary frames, capacity and ABI mismatch, invalid setter signatures, missing active libraries and missing or incompatible bindings. Confirm local debug disabling does not waive binding and finalization precedes activation.
- Inspect decoded source for removal of inactive code, comments and private names while retaining literals, token separation and directive lines. Compare nested deferred branches before/after cleanup, including shadowing, collisions and member access. Check unsupported mixed conditions, raw MIR and unbound host object export rejection.
- Retain local lowering/reload tests for frame indices, heap, FFT and production parity; CLI scalar dispatch with comma-separated `run` args, channel mismatch, hash, native DSP, wrapped indices and initializers. Retain `index_source_parity`, including three- and four-lane frames in one source-free O3 artifact, span/dyn `toSimd()` and `isSimdable()` resolution negatives, OpenAPI/completion parity and native C++ array support.
- Verify backend with and without `HISE_INCLUDE_SNOB`, discovery guards, frontend/DLL isolation, Debug/Release parity, native layouts, callbacks, bounded load costs and binary footprint. Record v9 producer/consumer exchange evidence rather than relying on v8 measurements.

## B.replacement - Production B - specialize and replace processors safely

- Supply actual rate, maximum block size, channels and voices. Preserve defaults when unavailable (CLI 44100/512). Keep `CreateData::numChannels` capacity distinct from current channels.
- Recompile or reuse only for changed referenced values such as `RUNTIME_SAMPLE_RATE` or `RUNTIME_MAX_BLOCKSIZE`. Overlay only listed IDs on stored definitions. With no dependencies skip preprocessing and use stored libraries; otherwise preprocess once and replace the list with active includes.
- Use `killVoicesAndCall()` on the loading path. Compare parameters, order, ranges, defaults, bindings, callback signatures, per-type slots, channels and all node properties in the replacement path. Account for `SnobRuntime.cpp` checking unique `(id, abiSignature)` sets and serialized properties rather than descriptions reconstructed from code. Check setters and use qualified signatures for overloads.
- Restore parameters, data and connections, prepare/reset and publish only a valid replacement. Demonstrate rollback before specifying opt-in numeric runtime configuration, distinct from authoring preprocessing and ordinary parameter automation.

### Acceptance

- Reject missing or nonfinite specialization values. Exercise conditional libraries, numeric algorithm overrides and nested branches.
- Exercise compatible internal code/state changes and deliberately incompatible branches. Reject differences with a field-specific error without adapting host metadata.
- Inject failures and demonstrate the previous processor still works. Verify no compilation occurs on the audio thread.
- For any eligible reuse, retain per-artifact validation and demonstrate simultaneous isolation and safe teardown; sequential reset alone is insufficient.

## C - Production C - define distribution ownership, trust and compatibility

- Define product, expansion and preset ownership, lookup, collisions, missing content, unload and version rules. Keep `SnobCollection` independent of discovery.
- Decide backend authoring versus distribution trust, including Q7. Compare `hi_snex/snex_public/snex_Session.cpp` and `snex_jit_JitCompiler.{h,cpp}` (raw checks default off) with `hi_snex/snex_cpp_builder/snex_jit_SnexSessionExporter.cpp` (exclusive C++ export rejected).
- Specify compatibility diagnostics for older expansions, format, ABI, language, libraries and key changes.
- Define how distributed content is authenticated before compilation or reuse. No distribution mechanism has been selected.

## D - Production D - deliver opt-in headless frontend consumption

- Apply the relevant B loading and replacement contracts and C authorization contracts. Build `SnobCollection` from approved embedded bytes and reuse the factory and instance paths without backend scanning or IDE code.
- Support embedded hardcoded processors. Define exported network resolution before lifting explicit rejection.
- Diagnose trust, compatibility, dependency and compilation cost issues. Obtain maintainer frontend, Release, headless and real-host audio evidence for product delivery.

### Acceptance

- Cover expansion/preset switching, absent or unauthorized content, teardown and multiple plugin instances. Reauthorize even on cache hits.
- Preserve `DspNetwork::createStaticFactory()`, project DLL ABI and compiler-free products without SNOBs. Verify frontend/DLL isolation and absence of IDE dependencies from the source runtime.
