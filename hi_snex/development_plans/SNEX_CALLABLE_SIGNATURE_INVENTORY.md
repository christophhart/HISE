# SNEX-callable HiseScript API inventory

This project tries to publish all DSP-related API methods from HiseScript to SNEX. The goal is to extend the way you can interact with HISE from within SNEX without redesigning a new API or violating the boundaries to JIT compilation / C++ compilation.

## Example

```javascript
function onTimer()
{
  // call a custom method in SNEX
  snexObj.onTimerCallback(Message.getTimestamp());
}

// SNEX
void onTimerCallback(int timestamp)
{
  // play a note
  Synth.playNote(64, 127);

  // stop the arpeggiator if no key is present
  if(Synth.getNumPressedKeys() == 0)
    Synth.stopTimer();
}
```

This example shows how a arpeggiator could be implemented in SNEX with the bulk of the logic being implemented in SNEX and just calling back to HiseScript API for interacting / controlling the HISE event dispatch.

The rest of the document is the result of a preliminary inventory of all API classes and their usefulness in SNEX. The actual work would be to expose them to SNEX optionally with a good metadata scheme for nice autocompletion.

This is a candidate inventory, not an instruction to annotate every listed
method. Review both the API wrapper and its implementation before adding
`ADD_CALLABLE_SIGNATURE(name, "return(arg,...)")`. Existing SNEX signatures
support at most three arguments; scalar arguments use `int`, `float`, or
`double`, and `Block` arguments borrow a `VariantBuffer` for a synchronous
call. Use `int` for boolean arguments and returns. Do not expose a `var`
return without checking its actual values. Use the existing MIDI-callback
policy for thread suitability, but exclude allocations, string conversion,
I/O, heavyweight work, and methods restricted to initialization. A method
being registered with `ADD_API_METHOD` does not imply it is suitable.

Relevant source: `ScriptingApi.cpp`, `ScriptingApiObjects.cpp`,
`ScriptingApiContent.cpp`, `ScriptBroadcaster.cpp`, and
`scriptnode/api/DspNetwork.cpp`. `ADD_CALLABLE_SIGNATURE` is a separate
opt-in runtime ABI declaration, not a diagnostics type annotation.

## Strong candidates

| API class | Useful methods and suggested signatures | Notes |
| --- | --- | --- |
| `Engine` | `getHostBpm double()`, `getSampleRate double()`, `getBufferSize int()`, `getNumPluginChannels int()`, `getControlRateDownsamplingFactor double()`, `getGlobalPitchFactor double()`, `getLatencySamples int()` | Existing `getUptime double()` and `setHostBpm void(double)` are already annotated. Confirm each setter separately. |
| `Engine` | `getSamplesForMilliSeconds double(double)`, `getMilliSecondsForSamples double(double)`, `getQuarterBeatsForSamples double(double)`, `getQuarterBeatsForMilliSeconds double(double)`, `getSamplesForQuarterBeats double(double)`, `getMilliSecondsForQuarterBeats double(double)` | Numeric conversion methods, with host tempo where needed. |
| `Engine` | `getQuarterBeatsForSamplesWithTempo double(double,double)`, `getQuarterBeatsForMilliSecondsWithTempo double(double,double)`, `getSamplesForQuarterBeatsWithTempo double(double,double)`, `getMilliSecondsForQuarterBeatsWithTempo double(double,double)` | Explicit-tempo variants; verify return types against `ScriptingApi.h`. |
| `Engine` | `getGainFactorForDecibels double(double)`, `getDecibelsForGainFactor double(double)`, `getFrequencyForMidiNoteNumber double(int)`, `getPitchRatioFromSemitones double(double)`, `getSemitonesFromPitchRatio double(double)`, `getMilliSecondsForTempo double(int)` | Scalar math/tempo calculations, good first additions. |
| `Message` | `getNoteNumber`, `getVelocity`, `getChannel`, `getEventId`, `getTimestamp`, `getStartOffset`, `getGain`, `getTransposeAmount`, `getCoarseDetune`, `getFineDetune` as `int()` | MIDI-event context only; some getters reject use outside the appropriate callback. |
| `Message` | Corresponding `setNoteNumber`, `setVelocity`, `setChannel`, `setGain`, `setTransposeAmount`, `setCoarseDetune`, `setFineDetune`, `setStartOffset`, `delayEvent` as `void(int)`; `ignoreEvent void(int)` | Existing audio/MIDI callback operations. Prefer the already supported integer representation for bool. |
| `Message` | `isProgramChange`, `isMonophonicAfterTouch`, `isPolyAftertouch`, `isArtificial` as `int()`; aftertouch getter/setter pairs as `int()` / `void(int)` | Include two-argument poly-aftertouch setter `void(int,int)` if useful. `getControllerNumber/Value` return `var`; verify their branches before declaring `int()`. |
| `MessageHolder` | Integer getters/setters and predicates mirroring `Message`, including `isNoteOn`, `isNoteOff`, `isController`, `getTimestamp`, `setTimestamp`, `setType`, and `setStartOffset` | `ScriptingMessageHolder` owns an `HiseEvent`. Do not annotate `clone` or `dump` (allocation/string). |
| `MidiList` | `getValue int(int)`, `getValueAmount int(int)`, `getIndex int(int)`, `setValue void(int,int)`, `setRange void(int,int,int)`, `fill void(int)`, `clear void()`, `isEmpty int()`, `getNumSetValues int()` | Fixed 128-element storage; check negative/out-of-range behavior in each method. |
| `GlobalCable` (`GlobalCableReference`) | `getValue double()`, `getValueNormalised double()`, `setValue void(double)`, `setValueNormalised void(double)` | Scalar cable data flow. `sendData(var)` serializes through `MemoryOutputStream` and is not suitable. Range configuration is not a processing callback operation. |
| `TransportHandler` | `isPlaying int()`, `getGridLengthInSamples double()`, `getGridPosition int(int)`, `startInternalClock void(int)`, `stopInternalClock void(int)` | Clock start/stop are scalar state changes designed to handle calls from audio rendering. They belong in the candidate set; callback registration is a separate init-time operation. |
| `ScriptSlider`, `ScriptButton` | Existing `getValue` / `setValue` signatures; slider `getValueNormalized double()`, `contains int(double)`, `getMinValue double()`, `getMaxValue double()` | The getter/setter pair is already approved. Check variant/override behavior before generalizing the pair to `ScriptComponent` or `ScriptLabel`. |
| `ScriptRoutingMatrix` | `addConnection int(int,int)`, `removeConnection int(int,int)`, `addSendConnection int(int,int)`, `removeSendConnection int(int,int)`, `clear void()`, `getSourceGainValue float(int)`, `getNumSourceChannels int()`, `getNumDestinationChannels int()`, `getDestinationChannelForSource int(int)`, `setNumChannels void(int)`, `setForcePeakMeters void(int)` | Connection storage is fixed; changing a connection does not allocate. The destination lookup must be bound with a scalar input; its array-input branch is outside the ABI. |
| `Effect`, `Modulator`, `SynthModule`, `MidiProcessor`, `AudioSampleProcessor` | `getAttribute float(int)`, `setAttribute void(int,float)`, `getNumAttributes int()`, `isBypassed int()`, plus other registered scalar intensity/level/bypass methods | See `ScriptingEffect`, `ScriptingModulator`, `ScriptingSynth`, `ScriptingMidiProcessor`, `ScriptingAudioSampleProcessor`. These module references are realtime-safe and useful for SNEX modulation; verify signatures and identifier names, not thread suitability in the abstract. |
| `NodeBase::Parameter` | `getValue double()`, `setValue void(double)` | `setValue` is realtime-safe with `externalConnection == true`: it calls `setValueAsync`, which invokes the dynamic parameter without a ValueTree write. Configure external-connection mode during initialization. |
| `ScriptingApi::Synth` | `getAttribute float(int)`, `setAttribute void(int,float)`, `setMacroControl void(int,float)`, `sendController void(int,int)`, `playNote int(int,int)`, `noteOffByEventId void(int)`, `isTimerRunning int()`, `getTimerInterval double()` | Useful from MIDI callbacks; confirm the actual registered wrapper names and source context. Four-argument event methods exceed the current three-argument ABI. |

## Conditional candidates: inspect implementation and usage first

| API class | Potential methods | Reason to defer |
| --- | --- | --- |
| `Sampler` | `getActiveRRGroup`, `getActiveRRGroupForEventId`, `getNumActiveGroups`, `getRRGroupsForMessage`, `isNoteNumberMapped`, `setActiveGroupForEventId` | Some require a particular round-robin mode or sampler context; failure branches call `reportScriptError`. Do not treat bulk sample-map/selection APIs as DSP-safe. |
| `ScriptedMidiPlayer` | `getPlayState`, `getNumTracks`, `getNumSequences`, `getTicksPerQuarter`, `play`, `stop`, `record`, `setTrack`, `setSequence` | `play int(int)` and `stop int(int)` are useful scalar commands, but transitions out of recording can call `finishRecording`; `record int(int)` can call `prepareForRecording`, with allocation/edit work. Check these paths and listener dispatch before promising audio-thread safety. `getPlaybackPosition` returns `var`, not a guaranteed native `double`. |
| `ScriptingComplexGroupManager` | `getNumGroupsInLayer`, `getCurrentPeak`, `setActiveGroup`, `setGroupVolume`, `delayGroupEvent` | Some three-scalar methods fit the ABI. Confirm group-index validation and voice-state operations; `isNoteNumberMapped` dereferences its map lookup after reporting a missing map. |
| `ScriptUnorderedStack` | `size`, `isEmpty`, `contains`, `insert`, `remove`, `clear` | Fixed storage can be attractive, but methods accept `var` and event comparisons can invoke a callback. Check scalar-only mode and recursion before exposing them. |
| `ScriptBroadcaster` | `bindCallback(id, broadcaster)` exposes a callable broadcaster rather than binding individual broadcaster API methods | Its `createCallable()` requires realtime mode and metadata with at most three fully annotated scalar arguments (including zero arguments). The callable dispatches directly through the preallocated `lastValues` array. |

## Exclusions with the current ABI

- `Settings`, `File`, `Download`, `Server`, `Console`, `BackgroundTask`,
  `Builder`, `NKSManager`, `Expansion`, `UserPresetHandler`, and similar
  project/UI/I/O APIs: settings mutations, allocations, networking, string
  operations, disk access, or non-DSP purpose. Scalar-looking getters in
  these classes are not an automatic exception.
- `DspNetwork`, node construction, and factory APIs: graph mutation and
  processing with complex buffer objects, not a primitive callback ABI.
  The existing `NodeBase::Parameter.setValue` has a distinct scalar direct
  modulation path when `externalConnection` is enabled.
- `ScriptFFT`/`ScriptNeuralNetwork`: processing uses arrays, buffers, or
  complex state. Their callback bodies need separate argument-shape analysis.
- Complex data management APIs (`ScriptTable`, `Table`, `ScriptSliderPack`,
  `SliderPackData`, and related waveform/file objects): prefer the SNEX
  `ExternalData` interface for read-only access and display-index messages.
  Binding data-management methods would invert that ownership model.
- `ScriptPanel`, drawing, web view, interface layout, and timer APIs:
  message-thread or GUI-facing. `ScriptComponent.setControlCallback` has a
  hard inline-function check, but its `(component, value)` callback includes
  an object argument that SNEX `createCallback` cannot represent yet.
- `ScriptLabel.getValue()` can contain text. Do not lift the numeric
  `ScriptSlider`/`ScriptButton` signatures to the shared base class.
- `ScriptRoutingMatrix.getSourceChannelsForDestination` builds an array even
  for a numeric destination. `getDestinationChannelForSource` can return a
  scalar for scalar input, but its `var` argument also accepts arrays; limit
  any signature to the scalar case.
- `String`, JSON, arrays, events, and methods taking or returning HiseScript
  API objects exceed the present callable ABI. Single-channel float buffers
  can cross as borrowed `Block` arguments; general buffer returns remain
  unsupported. `Buffer.createPooled(int)` is the explicit owned-block return.

## Float-buffer callable bridge

`snexObj.bindApiMethod("Buffer.createPooled")` registers the one explicit
factory adapter. `Buffer.createPooled(int)` allocates an owned float buffer and
returns a `dyn<float>` view. Call it during preparation, never during audio
rendering. The script engine's Buffer factory retains the allocation until
HiseScript recompilation replaces the engine; SNEX-only recompilation does not
replace that factory. This native factory is not a general `ApiClass`.

A HiseScript `VariantBuffer` passed to a SNEX `dyn<float>` parameter is pinned
for the synchronous call. A bound HiseScript callback receiving a SNEX block
gets a preallocated `VariantBuffer` view, invalidated on return. Do not retain
borrowed views in HiseScript or SNEX; retain the factory-owned buffer instead
if storage must outlive a call. Returning a SNEX `dyn<float>` / `span` to
HiseScript remains unsupported.

## Realtime callback-consumer audit

`HiseJavascriptEngine::isJavascriptFunction()` currently accepts any
`WeakCallbackHolder::CallableObject`, including a SNEX `createCallback()`
wrapper. `WeakCallbackHolder` dispatches through `CallableObject::call()`.
Consumers still need to validate realtime safety, argument count, and any
non-scalar arguments they pass.

| Consumer | Current behavior | Action |
| --- | --- | --- |
| `GlobalCable.registerCallback` | `ScriptingApiObjects.cpp` already casts to `CallableObject` and checks `RealtimeSafetyInfo` on the backend, `isRealtimeSafe()` in the frontend. The error says "inline function" but this is not an inline-only restriction. | Accept SNEX scalar `(value)` callbacks; correct the message and exercise synchronous and asynchronous cases. |
| `TransportHandler.setOnTempoChange` / `setOnBeatChange` / `setOnGridChange` / `setOnSignatureChange` / `setOnTransportChange` | Constructor now accepts realtime-safe `CallableObject` for synchronous callbacks. | Test each callback's actual argument count and scalar payload. `setOnBypass` also needs its own argument review. |
| `MidiPlayer.setPlaybackCallback` | Uses `isJavascriptFunction`, so SNEX callables pass; backend sync mode uses `RealtimeSafetyInfo`. | Frontend sync mode currently has no explicit `isRealtimeSafe()` check. Add one, and test the two integer arguments. |
| `MidiPlayer.setRecordEventCallback` | Accepts `CallableObject` and checks realtime safety. Error still says "inline function". | Callback payload is an event/object, not a scalar; SNEX callbacks are not ready without an object ABI. |
| `Message.setAllNotesOffCallback`, `ComplexGroupManager.registerGroupStartCallback` | Both use the generic callable abstraction and backend safety analysis. | Check zero-argument behavior for Message. Verify ComplexGroup callback argument shape before advertising SNEX support. |
| `Broadcaster.addListener` in realtime mode | Uses `CallableObject` and backend safety analysis; message says "inline functions". | SNEX callbacks work for matching scalar argument lists. The current realtime gate checks `isRealtimeSafe()` only if the value casts to `CallableObject`; reject unsupported callback values explicitly. |
| `FFT.setMagnitudeFunction` / `setPhaseFunction` | Uses generic `isJavascriptFunction`; backend safety analysis is present. | The actual payload uses buffers. Do not claim support under the primitive-only ABI. |
| `ScriptComponent.setControlCallback` | Hard-casts to `InlineFunction::Object`. | Not convertible by a cast change alone: the callback receives a component object. Defer until object arguments are supported. |
| `ScriptBroadcaster` validator and `LightweightDiagnostics::shadowParseCallbackWithArgType` | Shadow-parse the body of inline/ordinary JS functions only. | A SNEX callable has no HiseScript body to parse; accept it through argument/scope metadata instead of pretending it is an inline function. |
| JS array function consumers in `JavascriptEngineObjects.cpp` | Some use hard `InlineFunction::Object` casts and custom invocation. | Array sorting/iteration creates JS scope/objects and is not a realtime callback integration target. |

Before adding a batch of signatures, check that the registered API method's
argument count and wrapper conversions agree with each signature on backend
and frontend. Test callable lifetime and recompilation as well as dispatch.
Neither an `ADD_CALLABLE_SIGNATURE` entry nor `isRealtimeSafe()` alone proves
that a callback's arguments fit the three-scalar `Callable` representation.
