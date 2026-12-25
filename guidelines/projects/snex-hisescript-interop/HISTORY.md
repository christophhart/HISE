# History - snex-hisescript-interop

### Source-reported history

Source: `hi_snex/development_plans/migration/drafts/snex-hisescript-interop.md`. The working spec's original 'design only' characterization was superseded by a bridge-first review, consumer audit and verified DSP-facing expansion. Provenance: [signature and consumer inventory](../../../hi_snex/development_plans/SNEX_CALLABLE_SIGNATURE_INVENTORY.md), [historical session proposal](../../../hi_snex/development_plans/WORKBENCH_REFACTOR.md), [Q7/Q8](../../../hi_snex/development_plans/migration/CLAIM_RESEARCH.md), [inventory](../../../hi_snex/development_plans/migration/INVENTORY.md) and [ownership map](../../../hi_snex/development_plans/migration/ARCHITECTURE.md).

### Illustrative use case, not a passing fixture
The inventory sketches HiseScript `onTimer()` forwarding `Message.getTimestamp()` to `snexObj.onTimerCallback(int timestamp)`. SNEX calls `Synth.playNote(64, 127)` and, if `Synth.getNumPressedKeys() == 0`, `Synth.stopTimer()`. The intent is to keep event logic in SNEX and reuse host dispatch. Timer-context Message access and binding availability were not established.

### Historical design notes, not an execution roadmap
- The proposed IDE provider holds `MainController`'s cached `ExternalScriptFile::Ptr` and shares `CodeDocument` with `SnexSessionEditor`, not per-instance `SnexSession` runtime/debugger state. The sketch resolves methods off the hot path and converts a `/Scripts` class with optional voice template into `AdditionalSourceCode`, omitting development-only hidden instance/forwarders. A generated filename factory and typed thunks replace IDE `JitObject` / `FunctionData`; the sketch reuses `Types::ID` and `VariableStorage` and notes a possible temporary view pointer for `Block` backend invocation. `FrontendSnexFactory` / `SnexCallable` are historical vocabulary, not required implementation names.
- The original design reports plain-struct layout fixtures. In `hi_snex/snex_cpp_builder/`, `snex::cppgen::StaticAssertBuilder` uses finalized `ComplexType` metadata and `getActualTypeString()` to compare converted C++ size, alignment, offsets and strides against SNEX layouts, not C++ against itself or runtime plugin metadata. Historical coverage includes `SpanType` alignment/padded size and `StructType` maximum alignment, field sizes, offsets and tail padding. Playground `static_includes` regeneration uses `SNEX_STATIC_CHECKS` off and assertion compilation on. Cases include controls, mixed field orders, nested structs/spans, `sfloat`, `PrepareSpecs` and `ExternalData`. External layout parity is internal evidence only, excluding inheritance, pointer owners and nonstandard layout.
- `SnexCppConverter` rewrites whole `bool` tokens to `int` (MSVC one byte versus SNEX four), not substrings, comments or quoted text. In a struct, `span<int, 3> x = 90` can parse but fail initialization; `x = {90}` works in both languages.

## bridge-lifetime - Reproduce the existing callable contract and verify lifetime

The bridge and fixture code already exist. The fixture oracles are not a record of execution. In particular, the Windows runner sweep is not a recorded pass of `testHardcodedCallableReset`, which covers dispatch and receiver reset.

## consumer-audit - Audit HiseScript callback consumers before advertising support

`HiseJavascriptEngine::isJavascriptFunction()` accepts `WeakCallbackHolder::CallableObject` and the holder invokes `CallableObject::call()`. This establishes dispatch only. The sync `TransportHandler` constructor accepts realtime-safe callables. The old inventory's final 'three scalars' summary omitted the borrowed-buffer path.

## dsp-coverage - Expand DSP-facing callable coverage in verified batches

The inventory reports `Engine.getUptime double()` and `setHostBpm void(double)` already annotated. `ScriptSlider` and `ScriptButton` already have `getValue` / `setValue`. These baselines do not certify invocation or realtime safety.
