# snex-hisescript-interop - HiseScript and SNEX callable integration

North Star: Give HiseScript a safe interface to run performance-critical tasks in SNEX in HISE and exported plugins.

The new ability of deploying SNEX code in plugins opens a new integration stream for SNEX where you
can use a fast DSP language within the (slower) HiseScript interpreter for dedicated and scoped tasks. 

This project tries to define the interface layer on how these two languages interact with each other.

## Start with the existing bridge

This project owns the callable boundary in both directions. First establish which bindings are safe in each
consumer and target, then expand useful DSP-facing coverage in verified batches. The working spec's original
'design only' label is too broad. Conversely, an API registration or passing layout assertion is not evidence
that a method is safe to invoke during audio rendering.

Paths under `api/` below are relative to `hi_scripting/scripting/`.

- During `onInit`, `Engine.createSnexObject(fileName, instanceId)` creates a `ScriptSnexObject` through the
  processor's factory (`api/ScriptingApi.cpp`, `api/ScriptingApiObjects.cpp`). Use both arguments, not the
  historical single-filename example. Sharing a source document must not share mutable instance state.
- To call HiseScript from SNEX, register runtime bindings before `finalise()` using `bindCallback`,
  `bindApiMethod`, `bindObjectMethod` or `autolinkApiMethods` as appropriate. `ADD_CALLABLE_SIGNATURE` is
  a runtime ABI opt-in, not equivalent to `ADD_API_METHOD` or a diagnostic annotation. Inspect registered
  names, wrapper conversions and actual return values, including every relevant `var` branch.
- To pass a SNEX function to a HiseScript consumer, use `createCallback(id, expectedArity)` after finalizing.
  `CallbackWrapper::call` checks its weak parent, argument count and stale index, resolving by ID again and
  rejecting missing or changed-arity functions. Its `isRealtimeSafe()` result alone cannot certify a receiver.
- `hi_dsp_library/snex_basics/snex_Callable.{h,cpp}` limits arguments to three. Numeric scalars and supported
  borrowed float blocks are not a general object ABI. Use integer representations for boolean signatures.
  `hi_snex/snex_public/snex_Session.cpp::getCallables` filters exposed functions and converts buffers.
  Ordinary block returns, events as callable arguments and arbitrary pointer transfers are not supported.

For example, the inventory sketches an arpeggiator, not a passing fixture. HiseScript `onTimer()` forwards
`Message.getTimestamp()` to `snexObj.onTimerCallback(int timestamp)`. SNEX calls `Synth.playNote(64, 127)`
and, if `Synth.getNumPressedKeys() == 0`, `Synth.stopTimer()`. Check timer-context access to Message and
availability of each binding first. The intent is to keep event logic in SNEX and reuse host dispatch.

## First review: reproduce the contract and check lifetime

Use a fixed Scripts filename and distinct IDs even after child-location sanitization. For example, given
`Meter.h` with a compatible one-argument `observe`, the HiseScript consumer direction is:

```javascript
const var meter = Engine.createSnexObject("Meter.h", "leftMeter");
// Register any calls back into HiseScript here.
meter.finalise();
const var observe = meter.createCallback("observe", 1);
```

Keep `meter` alive. Start at `api/ScriptingApi.cpp:3497`, `api/ScriptingApiObjects.cpp:8097-8131,8287-8342`,
`snex_Callable.h:44,110-122,193-200`, `snex_Callable.cpp:139-150` and `snex_Session.cpp:482-565` (Q8).

Use the smallest scalar and buffer cases across editor JIT, interpreter and exported native dispatch. Record
which target was actually exercised. For each binding distinguish successful registration, invocation,
realtime suitability and behavior after receiver or code replacement.

- Verify an existing scalar signature such as `Engine.getUptime` (`double()`) and a wrong count or type.
  Check two instances of one file for independent state. Recompile with the same ID, then remove the method
  or change its arity. Check stale indices and parent destruction without calling a stale target.
- Pass a HiseScript Buffer to `void modify(dyn<float> data)` and observe a write to sample 1 in the original
  storage. In the reverse direction, a retained callback wrapper must no longer expose samples after return.
  Pin the incoming `VariantBuffer` only for synchronous dispatch. The outgoing single-channel `Block` uses a
  preallocated `VariantBuffer` invalidated on exit from `Callable::callStatic`. Reject events, a fourth slot
  and ordinary `dyn<float>` / `span` returns; do not retain borrowed samples on either side.
- `hi_scripting/scripting/ScriptProcessor.cpp` explicitly registers `Buffer.createPooled(int)` as non-realtime.
  `hi_tools/hi_tools/VariantBuffer.cpp` requires a positive size and retains the allocation in the factory.
  Use `bindApiMethod("Buffer.createPooled")` (special adapter, not a general `ApiClass`, lines 1447-1459
  in `ScriptProcessor.cpp`). Check rejection of zero and negative sizes. Allocate during preparation only.
  Verify the inventory's expectation that SNEX-only recompilation leaves factory storage intact, whereas
  HiseScript recompilation replaces the engine/factory. Do not dereference old views after owner teardown.
- `hi_snex/unit_test/snex_jit_SnexComplexTests.cpp` contains `testCallableBlockConversion`,
  `testSessionBufferCallback` and `testHardcodedCallableReset`. The last covers dispatch and receiver reset;
  the Windows runner sweep is not a recorded pass of that test. Existing fixture code is not live acceptance.

Fixture oracles in that `.cpp` (not a record of execution):

- `:90-169` clearing runtime bindings takes the count from one to zero but preserves `native`. `buildIndexes`
  must not match `int Other.read(int)` or `int Probe.read(double)` for `int Probe.read(int)`. With the exact
  bindings, `RuntimeDispatch` sees 3 outside, 13 in nested scriptnode reset and 3 again after return;
  `ScopedRuntimeContext<true>::current` ends null. Nested restoration is not simultaneous instance isolation.
- `:178-227` a three-sample stack block sees sample 1 become 7 and retained wrapper size become zero.
  A length-three pooled view keeps sample 0 at 4 across another allocation via the pointer descriptor path.
- `:229-256` compile `BlockCallableTest.h` via `SnexSession::ValueCodeProvider`, find `modify` through
  `getCallables()` and check sample 1 in the caller's three-sample `VariantBuffer` becomes 9.

Exit with a target-by-target record of supported shapes, failure cases and unresolved lifetime assumptions.
Preserve the distinction between the IDE's session and native factory dispatch. Do not introduce a compiler
dependency into a frontend merely to obtain parity.

## Consumer audit before advertising support

The old inventory's final 'three scalars' summary misses the borrowed-buffer path. Recheck each use rather
than removing hard casts wholesale. A callback that fits the count can still receive an unsupported object.

`HiseJavascriptEngine::isJavascriptFunction()` accepts `WeakCallbackHolder::CallableObject` and the holder
invokes `CallableObject::call()`. That answers only the dispatch question. For each consumer try a matching
wrapper, wrong arity, unsafe synchronous receiver and unsupported value; check rejection before invocation.

- `GlobalCable.registerCallback`: backend `RealtimeSafetyInfo`, frontend `isRealtimeSafe()`. Exercise one
  scalar `(value)` sync and async. Correct stale "inline function" wording, not a real inline-only gate.
- `TransportHandler`: the sync constructor accepts realtime-safe callables. Record count and actual types for
  `setOnTempoChange`, `setOnBeatChange`, `setOnGridChange`, `setOnSignatureChange`, `setOnTransportChange`
  and separately `setOnBypass`. Registration during init is distinct from clock control during processing.
- `MidiPlayer.setPlaybackCallback`: test two integers. `api/ScriptingApiObjects.cpp:7109-7128` checks sync
  safety under `USE_BACKEND`; close the frontend gap with equivalent rejection of unsafe receivers.
  `setRecordEventCallback` checks callable safety despite inline wording but delivers an event object.
- `ScriptComponent.setControlCallback` really casts to `InlineFunction::Object`; `(component, value)` still
  needs object support. JS array consumers in `JavascriptEngineObjects.cpp` create scopes/objects and use
  custom invocation. Neither is a cast-only fix; sorting and iteration are outside this audit.
- `Message.setAllNotesOffCallback` and `ComplexGroupManager.registerGroupStartCallback` use generic dispatch
  and backend analysis. Test zero arguments for Message; inspect actual group-start payload before enabling.
- Realtime `Broadcaster.addListener`: `api/ScriptBroadcaster.cpp:3430-3451` checks safety only on successful
  callable cast. Reject failed casts explicitly and test matching scalar lists despite inline-only wording.
- `FFT.setMagnitudeFunction` / `setPhaseFunction`: generic function acceptance and backend analysis do not
  prove payload compatibility. Check buffer count, shape, borrowing and lifetime against actual dispatch.
- `ScriptBroadcaster` validation and `LightweightDiagnostics::shadowParseCallbackWithArgType` shadow-parse
  JS bodies. For a SNEX wrapper validate argument and scope metadata instead; there is no JS body.

Check synchronous execution for allocation, locks, I/O, string conversion, heavy operations and invalid
callback contexts. Exercise unsupported signatures and failure paths in both targets. Preserve callback
thread restrictions even when a method is callable during initialization. Keep real host and frontend
verification with the maintainer; do not infer acceptance from a signature table.

## Candidate coverage, not a promise to expose every API

Use the source inventory as a lookup table. Prioritize a small, useful family at a time; first compare
current registrations to avoid duplicating work. Verify normal, boundary and invalid arguments, exact
registered names, conversion, target parity and lifetime before recording an addition as supported.

Inspect `api/ScriptingApi.{h,cpp}`, `api/ScriptingApiObjects.cpp`, `api/ScriptingApiContent.cpp`,
`api/ScriptBroadcaster.cpp` and `hi_scripting/scripting/scriptnode/api/DspNetwork.cpp` against the MIDI
callback policy. Below, signatures group proposed wrapper shapes, not verified native declarations.

### Numeric Engine batch

Inventory baseline: `getUptime double()` and `setHostBpm void(double)` already annotated. Review setters
individually. Compare implicit host tempo with explicit tempo and verify results against `ScriptingApi.h`.

- `double()`: `getHostBpm`, `getSampleRate`, `getControlRateDownsamplingFactor`, `getGlobalPitchFactor`.
- `int()`: `getBufferSize`, `getNumPluginChannels`, `getLatencySamples`.
- `double(double)`: `getSamplesForMilliSeconds`, `getMilliSecondsForSamples`, `getQuarterBeatsForSamples`,
  `getQuarterBeatsForMilliSeconds`, `getSamplesForQuarterBeats`, `getMilliSecondsForQuarterBeats`.
- `double(double,double)`: `getQuarterBeatsForSamplesWithTempo`, `getQuarterBeatsForMilliSecondsWithTempo`,
  `getSamplesForQuarterBeatsWithTempo`, `getMilliSecondsForQuarterBeatsWithTempo`.
- `double(double)`: `getGainFactorForDecibels`, `getDecibelsForGainFactor`, `getPitchRatioFromSemitones`,
  `getSemitonesFromPitchRatio`. `double(int)`: `getFrequencyForMidiNoteNumber`, `getMilliSecondsForTempo`.

### Events and fixed storage

- `Message int()`: `getNoteNumber`, `getVelocity`, `getChannel`, `getEventId`, `getTimestamp`, `getStartOffset`,
  `getGain`, `getTransposeAmount`, `getCoarseDetune`, `getFineDetune`, `isProgramChange`,
  `isMonophonicAfterTouch`, `isPolyAftertouch`, `isArtificial`. Test wrong event and outside MIDI callbacks.
  Inspect all `var` paths in `getControllerNumber` and `getControllerValue` before assuming integers.
- `Message void(int)`: `setNoteNumber`, `setVelocity`, `setChannel`, `setGain`, `setTransposeAmount`,
  `setCoarseDetune`, `setFineDetune`, `setStartOffset`, `delayEvent`, `ignoreEvent`. Check aftertouch pairs
  as `int()` / `void(int)` and the poly-aftertouch setter as `void(int,int)`.
- `ScriptingMessageHolder` owns an `HiseEvent`: review matching integer accessors, `isNoteOn`, `isNoteOff`,
  `isController`, `getTimestamp`, `setTimestamp`, `setType`, `setStartOffset`. Exclude `clone` and `dump`.
- `MidiList`: `int(int)` for `getValue`, `getValueAmount`, `getIndex`; `setValue void(int,int)`,
  `setRange void(int,int,int)`, `fill void(int)`, `clear void()`, `isEmpty int()`, `getNumSetValues int()`.
  Check negative indices, 0, 127, 128 and ranges crossing the fixed 128-element boundary per method.
- `ScriptingApi::Synth`: `getAttribute float(int)`, `setAttribute void(int,float)`,
  `setMacroControl void(int,float)`, `sendController void(int,int)`, `playNote int(int,int)`,
  `noteOffByEventId void(int)`, `isTimerRunning int()`, `getTimerInterval double()`. Check registered names
  and source MIDI context. Never wrap four event arguments in a hidden allocation to bypass the limit.

### Control, routing and modulation

- `GlobalCableReference`: `getValue`, `getValueNormalised` as `double()`; `setValue`, `setValueNormalised`
  as `void(double)`. Not range setup or `sendData(var)` (serializes via `MemoryOutputStream`).
- `TransportHandler`: `isPlaying int()`, `getGridLengthInSamples double()`, `getGridPosition int(int)`,
  `startInternalClock` / `stopInternalClock void(int)` (designed for rendering).
- `ScriptSlider` and `ScriptButton` already have `getValue` / `setValue`. Slider: `getValueNormalized`,
  `getMinValue`, `getMaxValue` as `double()`, `contains int(double)`. Check overrides; `ScriptLabel` can
  return text, so do not promote numeric signatures to `ScriptComponent`.
- `ScriptRoutingMatrix` uses fixed connection storage. `int(int,int)`: `addConnection`, `removeConnection`,
  `addSendConnection`, `removeSendConnection`; `clear void()`, `getSourceGainValue float(int)`,
  `getNumSourceChannels` / `getNumDestinationChannels int()`, `setNumChannels` / `setForcePeakMeters void(int)`.
  `getDestinationChannelForSource int(int)` only for scalar input; reject its array branch. The reverse
  `getSourceChannelsForDestination` builds an array even for numeric input.
- `ScriptingEffect`, `ScriptingModulator`, `ScriptingSynth`, `ScriptingMidiProcessor`,
  `ScriptingAudioSampleProcessor`: check registered identifiers for `getAttribute float(int)`,
  `setAttribute void(int,float)`, `getNumAttributes int()`, `isBypassed int()` and scalar intensity, level
  and bypass operations on these realtime module references.
- `NodeBase::Parameter`: `getValue double()`, `setValue void(double)`. Configure `externalConnection == true`
  during init and verify `setValueAsync` invokes the dynamic parameter directly without a ValueTree write.
  Do not infer safety for the other path.

### Conditional probes

- `Sampler`: `getActiveRRGroup`, `getActiveRRGroupForEventId`, `getNumActiveGroups`, `getRRGroupsForMessage`,
  `isNoteNumberMapped`, `setActiveGroupForEventId`. Exercise missing sampler and wrong round-robin mode,
  including `reportScriptError` paths. Exclude bulk sample-map and selection work.
- `ScriptedMidiPlayer`: `getPlayState`, `getNumTracks`, `getNumSequences`, `getTicksPerQuarter`, `setTrack`,
  `setSequence`. `getPlaybackPosition` returns `var`. For `play`, `stop`, `record` proposed as `int(int)`,
  inspect listeners and transitions: leaving recording can call `finishRecording`; `prepareForRecording`
  can allocate or edit. A scalar command is not proof of safety.
- `ScriptingComplexGroupManager`: `getNumGroupsInLayer`, `getCurrentPeak`, `setActiveGroup`, `setGroupVolume`,
  `delayGroupEvent`. Check group indices and voice state. Inventory flags `isNoteNumberMapped` dereferencing
  a missing map after reporting the error; inspect before use.
- `ScriptUnorderedStack`: `size`, `isEmpty`, `contains`, `insert`, `remove`, `clear`. Verify scalar-only
  `var` use and guard against recursive callbacks from event comparison despite fixed storage.
- Reverse direction: `bindCallback(id, broadcaster)`, not individual API methods. Check `createCallable()`
  requires realtime mode and fully annotated scalar metadata (zero through three arguments), dispatching via
  preallocated `lastValues`. Reject incomplete metadata, excess arguments and non-realtime mode.

### Outside this ABI

Exclude settings, file/network, logging, background and project management (`Settings`, `File`, `Download`,
`Server`, `Console`, `BackgroundTask`, `Builder`, `NKSManager`, `Expansion`, `UserPresetHandler`), including
scalar-looking getters. Leave panels, drawing, web views, layout and GUI timers on the message thread.
No general strings, JSON, arrays, events or API objects. Exclude `DspNetwork` graph construction, factories
and complex processing, including `ScriptFFT` / `ScriptNeuralNetwork` processing methods. Callback payloads
are a separate question. Keep tables, slider packs, waveforms and file data under `ExternalData` ownership
(read-only access and display-index messages), not script data-management bindings.

## Boundaries and evidence

The original interop design reports plain-struct layout fixtures with static checks. `StaticAssertBuilder`
compares native size, alignment, offsets and strides against finalized SNEX layouts. A matching layout does
not establish that a pointer-bearing type is transferable. Named schemas, general reference arguments,
initializer policy and cross-language stepping remain design notes, not approved implementation tasks.

### Historical design notes only (not roadmap or acceptance gates)

- The proposed IDE source provider holds `MainController`'s cached `ExternalScriptFile::Ptr` and shares
  `CodeDocument` with `SnexSessionEditor`, not per-instance `SnexSession` runtime/debugger state. Resolve
  methods off the hot path. The export sketch converts a `/Scripts` class (optional voice template) into
  `AdditionalSourceCode`, omitting development-only hidden instance/forwarders. A generated filename factory
  and typed thunks replace IDE `JitObject` / `FunctionData`, not a compiler in the plugin. Reuse `Types::ID`
  and `VariableStorage`; `Block` may require a temporary view pointer for backend invocation. Historical
  `FrontendSnexFactory` / `SnexCallable` names are design vocabulary, not required implementation names.
- Packed `FixLayoutObject` lacks double and native alignment. Do not equate it with native reference
  storage. The existing contextual spelling `reg type = 90; type = 10;` matters for backwards compatibility.
  Unchosen syntax and initializer alternatives remain in the interop working spec, not this project's scope.
- `hi_snex/snex_cpp_builder/`: `snex::cppgen::StaticAssertBuilder` uses finalized `ComplexType` metadata
  and `getActualTypeString()` to check converted C++, not C++ against itself or runtime plugin metadata.
  Check `SpanType` alignment/padded size and `StructType` maximum alignment, field sizes, offsets and tail
  padding. Playground `static_includes` regeneration uses `SNEX_STATIC_CHECKS` off, assertion compilation on.
  Keep controls, mixed field orders, nested structs/spans, `sfloat`, `PrepareSpecs` and `ExternalData` cases.
  External layout parity is internal evidence only; exclude inheritance, pointer owners and nonstandard layout.
- `SnexCppConverter` rewrites whole `bool` tokens to `int` (MSVC one byte vs SNEX four), not substrings,
  comments or quoted text. No implicit Console rule. In a struct `span<int, 3> x = 90` can parse but fail
  initialization; `x = {90}` works in both languages. Do not silently rewrite unrelated syntax.
- `UriBreakpoint::Owner` ancestry does not identify a live invocation. Do not infer synchronous frames,
  interpreter reentry or cross-language stepping support from shared ownership.

### Coordination

Legacy node editor retirement is independent. Do not wait for a `SnexSource` session cutover or delete shared
network builders. Obsolete `ValueTreeBuilder` network-JIT execution is distinct from shared `wrap`,
`container` and `parameter` registrations; audit ordinary classes, FFT player and C++ DLL export first.
Coordinate callable lifetime with `snex-mir-instance-pointers`: active host receivers must
not be shared or retained by a cache. External protocol work belongs to `snex-external-editor`; API reference
publishing belongs to `snex-api-catalogue`. These are handovers, not blanket prerequisites.

Proposed project-level document relationships, to register after initialization:

- `maintains` [guidelines/snex/callables.md](../../../../guidelines/snex/callables.md) for verified bindings,
  consumer restrictions and ownership changes.
- `references` [guidelines/snex/runtime.md](../../../../guidelines/snex/runtime.md) for instance and backend changes.
- `references` [guidelines/development/HiseScriptSnex.md](../../../../guidelines/development/HiseScriptSnex.md)
  for design rationale only, not current API availability.
- `references` [guidelines/development/threading-system.md](../../../../guidelines/development/threading-system.md)
  for realtime and teardown constraints.

Provenance: [signature and consumer inventory](../../SNEX_CALLABLE_SIGNATURE_INVENTORY.md),
[historical session proposal](../../WORKBENCH_REFACTOR.md), [Q7/Q8](../CLAIM_RESEARCH.md),
[inventory](../INVENTORY.md) and [ownership map](../ARCHITECTURE.md).
