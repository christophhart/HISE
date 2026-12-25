# Outstanding work - snex-hisescript-interop

### Initialization review

- The candidate coverage families are an inventory rather than an agreed set of independently committed milestones. The exact first batch and any further split of numeric Engine, events and fixed storage, control/routing/modulation and conditional probes remain unspecified.

### Outstanding notes

- Coordinate callable lifetime with `snex-mir-instance-pointers`. External protocol work belongs to `snex-external-editor`; API reference publishing belongs to `snex-api-catalogue`. These are handovers, not blanket prerequisites. See the [ownership map](../../../hi_snex/development_plans/migration/ARCHITECTURE.md).
- Before changing legacy network-JIT execution or shared registrations, the owner of that change must check ordinary classes, FFT player and C++ DLL export. This is not a prerequisite for retiring the legacy node editor. Coordinate changes to shared builders with `snex-network-to-snob`.
- Named schemas, general reference arguments, initializer policy, unchosen syntax alternatives and cross-language stepping remain historical design ideas, not approved implementation tasks or acceptance gates. See [guidelines/development/HiseScriptSnex.md](../../development/HiseScriptSnex.md).

## bridge-lifetime - Reproduce the existing callable contract and verify lifetime

- Reproduce the smallest scalar and borrowed-buffer cases across editor JIT, interpreter and exported native dispatch. Record the target actually exercised and distinguish registration, invocation, realtime suitability and behavior after receiver or code replacement.
- Use a fixed Scripts filename and distinct instance IDs even after child-location sanitization. Keep the parent alive while using its callback. Start at `api/ScriptingApi.cpp:3497`, `api/ScriptingApiObjects.cpp:8097-8131,8287-8342`, `snex_Callable.h:44,110-122,193-200`, `snex_Callable.cpp:139-150` and `snex_Session.cpp:482-565` ([Q7/Q8](../../../hi_snex/development_plans/migration/CLAIM_RESEARCH.md), Q8).
- Reproduce the HiseScript consumer direction with a compatible one-argument `observe` in `Meter.h`:
```javascript
const var meter = Engine.createSnexObject("Meter.h", "leftMeter");
// Register any calls back into HiseScript here.
meter.finalise();
const var observe = meter.createCallback("observe", 1);
```
- Inspect `hi_scripting/scripting/ScriptProcessor.cpp:1447-1459` and `hi_tools/hi_tools/VariantBuffer.cpp` for the special pooled-buffer adapter, allocation ownership and teardown behavior. Verify the inventory's recompilation assumptions without dereferencing views after owner teardown.
- Exercise `testCallableBlockConversion`, `testSessionBufferCallback` and `testHardcodedCallableReset` in `hi_snex/unit_test/snex_jit_SnexComplexTests.cpp`. Distinguish nested context restoration from simultaneous instance isolation.

### Acceptance

- Produce a target-by-target record of supported shapes, failure cases and unresolved lifetime assumptions, distinguishing IDE session dispatch from native factory dispatch.
- Invoke an existing scalar signature such as `Engine.getUptime` (`double()`); check wrong argument count or type. Verify independent state for two instances of one file. Recompile with the same ID, then remove the method or change its arity. Check stale indices and parent destruction without invoking a stale target.
- Pass a HiseScript Buffer to `void modify(dyn<float> data)` and observe a write to sample 1 in the original storage. In the reverse direction, a retained callback wrapper must no longer expose samples after return. Reject events, a fourth argument and ordinary `dyn<float>` / `span` returns.
- With `bindApiMethod("Buffer.createPooled")`, reject zero and negative sizes. Check whether SNEX-only recompilation preserves factory storage and HiseScript recompilation replaces the engine/factory.
- `snex_jit_SnexComplexTests.cpp:90-169`: clearing runtime bindings reduces the count from one to zero while preserving `native`. `buildIndexes` must not match `int Other.read(int)` or `int Probe.read(double)` for `int Probe.read(int)`. Exact bindings give `RuntimeDispatch` values 3 outside, 13 in nested scriptnode reset and 3 again after return; `ScopedRuntimeContext<true>::current` ends null.
- `:178-227`: sample 1 of a three-sample stack block becomes 7 and retained wrapper size becomes zero. A length-three pooled view retains sample 0 at 4 across another allocation via the pointer descriptor path.
- `:229-256`: compile `BlockCallableTest.h` via `SnexSession::ValueCodeProvider`, find `modify` through `getCallables()` and check that sample 1 in the caller's three-sample `VariantBuffer` becomes 9.

## consumer-audit - Audit HiseScript callback consumers before advertising support

- Recheck actual payloads and invocation paths against the [signature and consumer inventory](../../../hi_snex/development_plans/SNEX_CALLABLE_SIGNATURE_INVENTORY.md). Do not remove hard casts wholesale or assume a callback within the argument limit can receive objects.
- `GlobalCable.registerCallback`: compare backend `RealtimeSafetyInfo` with frontend `isRealtimeSafe()`. Correct stale inline-function wording rather than treating it as a real inline-only gate.
- `TransportHandler`: record counts and actual types for `setOnTempoChange`, `setOnBeatChange`, `setOnGridChange`, `setOnSignatureChange`, `setOnTransportChange` and separately `setOnBypass`. Distinguish init registration from clock control during processing.
- `MidiPlayer.setPlaybackCallback`: close the frontend gap in synchronous safety rejection relative to `api/ScriptingApiObjects.cpp:7109-7128` under `USE_BACKEND`. Account for the event object delivered by `setRecordEventCallback` despite its callable safety check and inline wording.
- Document the real `InlineFunction::Object` cast and `(component, value)` object requirement in `ScriptComponent.setControlCallback`. JS array consumers in `JavascriptEngineObjects.cpp` create scopes/objects and use custom invocation; neither case is a cast-only fix. Sorting and iteration are outside this audit.
- `Message.setAllNotesOffCallback` and `ComplexGroupManager.registerGroupStartCallback`: inspect generic dispatch and backend analysis; determine the group-start payload before enabling it.
- Realtime `Broadcaster.addListener`: explicitly reject failed callable casts at `api/ScriptBroadcaster.cpp:3430-3451`, where safety is checked only after a successful cast. Distinguish actual acceptance from inline-only wording.
- `FFT.setMagnitudeFunction` / `setPhaseFunction`: inspect buffer count, shape, borrowing and lifetime against actual dispatch rather than relying on generic function acceptance or backend analysis.
- For SNEX wrappers in `ScriptBroadcaster` validation and `LightweightDiagnostics::shadowParseCallbackWithArgType`, validate argument and scope metadata instead of shadow-parsing a nonexistent JS body.
- Check synchronous paths for allocation, locks, I/O, string conversion, heavy operations and invalid callback contexts. Leave real host and frontend verification with the maintainer.

### Acceptance

- For each consumer, exercise a matching wrapper, wrong arity, unsafe synchronous receiver and unsupported value. Verify rejection of invalid cases before invocation, including unsupported signatures and failure paths in both backend and frontend.
- Exercise `GlobalCable.registerCallback` with one scalar `(value)` synchronously and asynchronously; `MidiPlayer.setPlaybackCallback` with two integers; `Message.setAllNotesOffCallback` with zero arguments; and realtime `Broadcaster.addListener` with matching scalar lists.
- Verify actual transport and group-start payload compatibility and FFT buffer behavior before claiming support. Preserve callback thread restrictions regardless of initialization-time callability.

## dsp-coverage - Expand DSP-facing callable coverage in verified batches

Use the [signature and consumer inventory](../../../hi_snex/development_plans/SNEX_CALLABLE_SIGNATURE_INVENTORY.md) as a lookup table, not a commitment to expose every API. Select a small useful family at a time and compare current registrations first. Inspect `api/ScriptingApi.{h,cpp}`, `api/ScriptingApiObjects.cpp`, `api/ScriptingApiContent.cpp`, `api/ScriptBroadcaster.cpp` and `hi_scripting/scripting/scriptnode/api/DspNetwork.cpp` against the MIDI callback policy. The following are candidate wrapper shapes, not verified native declarations.

### Numeric Engine batch
- Review setters individually and compare implicit host tempo with explicit tempo against `ScriptingApi.h`.
- `double()`: `getHostBpm`, `getSampleRate`, `getControlRateDownsamplingFactor`, `getGlobalPitchFactor`. `int()`: `getBufferSize`, `getNumPluginChannels`, `getLatencySamples`.
- `double(double)`: `getSamplesForMilliSeconds`, `getMilliSecondsForSamples`, `getQuarterBeatsForSamples`, `getQuarterBeatsForMilliSeconds`, `getSamplesForQuarterBeats`, `getMilliSecondsForQuarterBeats`.
- `double(double,double)`: `getQuarterBeatsForSamplesWithTempo`, `getQuarterBeatsForMilliSecondsWithTempo`, `getSamplesForQuarterBeatsWithTempo`, `getMilliSecondsForQuarterBeatsWithTempo`.
- `double(double)`: `getGainFactorForDecibels`, `getDecibelsForGainFactor`, `getPitchRatioFromSemitones`, `getSemitonesFromPitchRatio`. `double(int)`: `getFrequencyForMidiNoteNumber`, `getMilliSecondsForTempo`.

### Events and fixed storage
- `Message int()`: `getNoteNumber`, `getVelocity`, `getChannel`, `getEventId`, `getTimestamp`, `getStartOffset`, `getGain`, `getTransposeAmount`, `getCoarseDetune`, `getFineDetune`, `isProgramChange`, `isMonophonicAfterTouch`, `isPolyAftertouch`, `isArtificial`. Inspect every `var` branch of `getControllerNumber` and `getControllerValue` before assuming integers.
- `Message void(int)`: `setNoteNumber`, `setVelocity`, `setChannel`, `setGain`, `setTransposeAmount`, `setCoarseDetune`, `setFineDetune`, `setStartOffset`, `delayEvent`, `ignoreEvent`. Check aftertouch pairs as `int()` / `void(int)` and the poly-aftertouch setter as `void(int,int)`.
- `ScriptingMessageHolder` owns an `HiseEvent`: review matching integer accessors, `isNoteOn`, `isNoteOff`, `isController`, `getTimestamp`, `setTimestamp`, `setType`, `setStartOffset`. Exclude `clone` and `dump`.
- `MidiList`: `int(int)` for `getValue`, `getValueAmount`, `getIndex`; `setValue void(int,int)`, `setRange void(int,int,int)`, `fill void(int)`, `clear void()`, `isEmpty int()`, `getNumSetValues int()`.
- `ScriptingApi::Synth`: `getAttribute float(int)`, `setAttribute void(int,float)`, `setMacroControl void(int,float)`, `sendController void(int,int)`, `playNote int(int,int)`, `noteOffByEventId void(int)`, `isTimerRunning int()`, `getTimerInterval double()`. Check registered names and source MIDI context.

### Control, routing and modulation
- `GlobalCableReference`: `getValue`, `getValueNormalised` as `double()`; `setValue`, `setValueNormalised` as `void(double)`. Exclude range setup and `sendData(var)`, which serializes via `MemoryOutputStream`.
- `TransportHandler`: `isPlaying int()`, `getGridLengthInSamples double()`, `getGridPosition int(int)`, `startInternalClock` / `stopInternalClock void(int)` (designed for rendering).
- `ScriptSlider`: `getValueNormalized`, `getMinValue`, `getMaxValue` as `double()`, `contains int(double)`. Check overrides; `ScriptLabel` can return text, so do not promote numeric signatures to `ScriptComponent`.
- `ScriptRoutingMatrix` uses fixed connection storage. `int(int,int)`: `addConnection`, `removeConnection`, `addSendConnection`, `removeSendConnection`; `clear void()`, `getSourceGainValue float(int)`, `getNumSourceChannels` / `getNumDestinationChannels int()`, `setNumChannels` / `setForcePeakMeters void(int)`. Consider `getDestinationChannelForSource int(int)` only for scalar input. `getSourceChannelsForDestination` builds an array even for numeric input.
- `ScriptingEffect`, `ScriptingModulator`, `ScriptingSynth`, `ScriptingMidiProcessor`, `ScriptingAudioSampleProcessor`: check registered identifiers for `getAttribute float(int)`, `setAttribute void(int,float)`, `getNumAttributes int()`, `isBypassed int()` and scalar intensity, level and bypass operations on realtime module references.
- `NodeBase::Parameter`: `getValue double()`, `setValue void(double)`. Configure `externalConnection == true` during init; do not infer safety for the other path.

### Conditional probes
- `Sampler`: `getActiveRRGroup`, `getActiveRRGroupForEventId`, `getNumActiveGroups`, `getRRGroupsForMessage`, `isNoteNumberMapped`, `setActiveGroupForEventId`. Exclude bulk sample-map and selection work.
- `ScriptedMidiPlayer`: `getPlayState`, `getNumTracks`, `getNumSequences`, `getTicksPerQuarter`, `setTrack`, `setSequence`. Inspect the `var` return of `getPlaybackPosition`. For `play`, `stop`, `record` proposed as `int(int)`, inspect listeners and transitions: leaving recording can call `finishRecording`; `prepareForRecording` can allocate or edit.
- `ScriptingComplexGroupManager`: `getNumGroupsInLayer`, `getCurrentPeak`, `setActiveGroup`, `setGroupVolume`, `delayGroupEvent`. Inspect the inventory's warning that `isNoteNumberMapped` dereferences a missing map after reporting the error.
- `ScriptUnorderedStack`: `size`, `isEmpty`, `contains`, `insert`, `remove`, `clear`. Verify scalar-only `var` use and guard against recursive callbacks from event comparison despite fixed storage.
- Reverse direction: probe `bindCallback(id, broadcaster)`, not individual API methods. Inspect `createCallable()` and dispatch via preallocated `lastValues`.

### Acceptance

- Before recording any addition as supported, verify normal, boundary and invalid arguments, exact registered names, wrapper conversion, actual returns including relevant `var` branches, target parity, realtime context and lifetime.
- For Engine conversions compare implicit and explicit tempo results against `ScriptingApi.h`. For Message exercise wrong event types and use outside MIDI callbacks.
- For each applicable `MidiList` method check negative indices, 0, 127, 128 and ranges crossing the fixed 128-element boundary.
- Reject the array branch of `getDestinationChannelForSource`. For `NodeBase::Parameter` with `externalConnection == true`, verify `setValueAsync` invokes the dynamic parameter directly without a ValueTree write.
- Exercise missing sampler and wrong round-robin mode, including `reportScriptError` paths. Check complex group indices and voice state. Check MIDI player recording transitions and stack comparison recursion before treating scalar operations as safe.
- For broadcaster `createCallable()`, check realtime mode and fully annotated scalar metadata for zero through three arguments; reject incomplete metadata, excess arguments and non-realtime mode.
