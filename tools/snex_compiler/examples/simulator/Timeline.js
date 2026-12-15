var Tests = ["host rate", "JS callable", "MIDI timing", "MIDI data", "gain at sample", "one note", "sparse sources"];

var TestSignal = {
    sampleRate: 48000,
    data: [Signal.silence(131)]
};

// Deliberately unordered. Both parameter changes at sample 64 must run in declaration order.
var EventList = [
    { Type: "Parameter", Index: 0, Timestamp: 64, Value: 0.625 },
    { Type: "Parameter", Index: 0, Timestamp: 0, Value: 0.25 },
    { Type: "NoteOn", Number: 60, Value: 96, Timestamp: 64 },
    { Type: "Parameter", Index: 0, Timestamp: 64, Value: 0.75 },
    { Type: "Parameter", Index: 0, Timestamp: 130, Value: 1.0 },
    { Type: "Parameter", Index: 0, Timestamp: 23, Value: 0.5 }
];

var ExternalData = [
    { DataType: "AudioFile", index: 2, sampleRate: 32000, data: [Signal.silence(31)] },
    { DataType: "AudioFile", index: 0, sampleRate: 44100, data: [Signal.silence(17)] }
];

var RuntimeCallables = [
    { signature: "int Probe.echo(int)", isDebugCall: false, realtimeSafe: false,
      callback: function(value) { return value; } }
];
