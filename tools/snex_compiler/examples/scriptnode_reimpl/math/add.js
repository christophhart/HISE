
/** MIDI events, in declaration order after parameter changes at the same sample.
    type: Array[JSON], [optional]
*/
var HiseEvents = [
  {
    // The event type of the MIDI message. (enum:NoteOn,NoteOff,Controller)
    Type: "NoteOn",
    // The MIDI channel (1-based!). (int) [optional]
    Channel: 1,
    // The note (or controller) number from 0-127. (int)
    Number: 64,
    // The velocity or controller value from 0-127. (int)
    Value: 64,
    // Additional note transpose for note on messages. (int) [optional]
    TransposeAmount: 0,
    // the sample position where the event will be injected. This is sample accurate. (int) [optional]
    Timestamp: 0
  }
];

/** Parameter changes, in declaration order before MIDI events at the same sample.
    type: Array[JSON], [optional]
*/
var ParameterEvents = [
  {
    // The parameter ID from the XML file. (String)
    ID: "Original",
    // the sample position where the event will be injected. This is sample accurate. (int)
    Timestamp: 512,
    // The value that will be sent. (int|double)
    Value: 1.0
  }
];

/** A list of Javascript functions that will be registered as callables in SNEX.
    type: Array[JSON], [optional]
*/
var RuntimeCallables = [
  {
    // The SNEX typed function signature with Class.methodName. (String)
    signature: "double Custom.addValues(double, int)",
    // The Javascript function that is executed with the given signature. (function)
    callback: function(value1, value2) { return value1 + value2; },
    // Strip this void callback when NoDebugCalls is enabled. (int) [optional]
    isDebugCall: 0,
    // Explicitly declare the callback safe for realtime use. (int) [optional]
    realtimeSafe: 0
  }
];

/** The input signal that will be processed.
    type: JSON
*/
var TestSignal = {
  // the filename to load. Either absolute path or relative to this file. (String) [optional]
  file: "",
  // The sample rate to use for the test signal (will also be the processing sample rate). (int|double) [optional]
  sampleRate: 44100.0,
  // A list of channels with audio data (required unless file is set). (Array[Signal]) [optional]
  data: [Signal.sine(44100, 440, 0.5, 0, 44100), Signal.sine(44100, 440, 0.5, 0, 44100)]
};

/** A list of external data objects that are registered before processing.
    type: Array[JSON], [optional]
*/
var ExternalData = [
  {
    // The HISE complex data type to create. (enum:Table,SliderPack,AudioFile,Filter,DisplayBuffer)
    DataType: "AudioFile",
    // Slot index within this type (0-255). Sparse slots are allowed. (int) [optional]
    index: 0,
    // AudioFile path relative to the metadata file or absolute. Omit data when set. (String) [optional]
    file: "",
    // The actual float array data - interpreted depending on the data type. Mutually exclusive with `file`. (Array[Signal]) [optional]
    data: [Signal.sine(44100, 440, 0.5, 0, 44100), Signal.sine(44100, 440, 0.5, 0, 44100)],
    // The samplerate for the synthesised signal (requires AudioFile mode). File samplerate takes precedence. (int|double) [optional]
    sampleRate: 44100.0
  }
];

/** Optional simulator callbacks. Omit unused methods.
    type: JSON, [optional]
*/
var Listeners = {
  /** void Listeners.onPrepare(JSON specs)
   * Called after preparation with the DSP processing specs.
   * @param {JSON} specs
   * @param {double} specs.sampleRate - Processing rate in Hz.
   * @param {int} specs.blockSize - Maximum DSP block size.
   * @param {int} specs.numChannels - Channel count.
   * @returns {void}
   */
  "onPrepare": function(specs) {},
  /** void Listeners.onReset()
   * Reports the initial node reset after onPrepare.
   * @returns {void}
   */
  "onReset": function() {},
  /** void Listeners.onParameterChange(String parameterId, double value)
   * Called after each scheduled parameter change.
   * @param {String} parameterId - Parameter ID from the XML file.
   * @param {double} value - Scheduled value.
   * @returns {void}
   */
  "onParameterChange": function(parameterId, value) {},
  /** void Listeners.onDumpBuffer(int id, Signal buffer)
   * Called synchronously by Console.dumpBuffer unless stripped.
   * @param {int} id - User-defined buffer identifier.
   * @param {Signal} buffer - Borrowed until return. Use Signal.toArray to retain a snapshot.
   * @returns {void}
   */
  "onDumpBuffer": function(id, buffer) {},
  /** void Listeners.onFinish(JSON result)
   * Called after rendering and profiling, even without --output.
   * @param {JSON} result - Rendered audio at the host rate and per-channel statistics.
   * @param {double} result.sampleRate - Sample rate in Hz.
   * @param {int} result.numSamples - Samples per channel.
   * @param {int} result.numChannels - Channel count.
   * @param {Array[Signal]} result.data - Owned channel buffers in source order.
   * @param {int} result.blockSize - Maximum host block size.
   * @param {double} result.processingRate - DSP rate including oversampling, in Hz.
   * @param {int} result.processingBlockSize - Maximum DSP block size including oversampling.
   * @param {int} result.debugCallsEnabled - True if SNEX debug instrumentation is enabled.
   * @param {Array[JSON]} result.channels - Linear amplitude statistics for each channel.
   * @param {int} result.channels[].channelIndex - Zero-based index.
   * @param {double} result.channels[].magnitude - Absolute peak.
   * @param {double} result.channels[].rms - Root mean square.
   * @param {Array[double]} result.channels[].peakRange - Minimum and maximum sample values.
   * @returns {void}
   */
  "onFinish": function(result) {}
};
