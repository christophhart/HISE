// Metadata assertions run before the first SNEX callback.
Test.expectSignalEquals(Signal.sum([0, 0.5], Signal.fromArray([1, 0])), [1, 0.5], 0, "Mixed signal inputs");

var TestSignal = {
    sampleRate: 48000,
    data: [Signal.silence(131)]
};

// This note must see both parameter changes at sample 64, even though HiseEvents appears first.
var HiseEvents = [
    { Type: "NoteOn", Number: 60, Value: 96, Timestamp: 64 }
];

// Deliberately unordered. Same-sample changes must run in declaration order.
var ParameterEvents = [
    { ID: "Gain", Timestamp: 64, Value: 0.625 },
    { ID: "Gain", Timestamp: 0, Value: 0.25 },
    { ID: "Gain", Timestamp: 64, Value: 0.75 },
    { ID: "Gain", Timestamp: 130, Value: 1.0 },
    { ID: "Gain", Timestamp: 23, Value: 0.5 }
];

var ExternalData = [
    { DataType: "AudioFile", index: 2, sampleRate: 32000, data: [Signal.silence(31)] },
    { DataType: "AudioFile", index: 0, sampleRate: 44100, data: [Signal.silence(17)] }
];

var RuntimeCallables = [
    { signature: "int Probe.echo(int)", isDebugCall: false, realtimeSafe: false,
      callback: function(value) {
          Test.expectEquals(value, 42, "Runtime callable argument");
          return value;
      } }
];

var prepared = false;
var resetSeen = false;
var changes = [];
var dumped = [];

var Listeners = {
    onPrepare: function(specs) {
        Test.expectEquals(specs.sampleRate, 48000, "DSP rate");
        prepared = true;
    },
    onReset: function() {
        Test.expect(prepared, "Preparation precedes reset");
        resetSeen = true;
    },
    onParameterChange: function(parameterId, value) {
        Test.expect(resetSeen && parameterId == "Gain", "Scheduled gain after reset");
        changes.push(value);
    },
    onDumpBuffer: function(id, buffer) {
        Test.expectEquals(id, 42, "Buffer ID");
        var snapshot = Signal.toArray(buffer);
        for (var i = 0; i < snapshot.length; ++i)
            dumped.push(snapshot[i]);
    },
    onFinish: function(result) {
        Test.expectSignalEquals(changes, [0.25, 0.5, 0.625, 0.75, 1], 0, "Stable automation order");
        Test.expectEquals(result.numSamples, 131, "Independent render duration");
        Test.expectAlmostEquals(result.channels[0].magnitude, 1, 0.00001, "Peak level");
        var expected = [];
        for (var i = 0; i < 131; ++i)
            expected.push(i < 23 ? 0.25 : (i < 64 ? 0.5 : (i < 130 ? 0.75 : 1)));
        Test.expectSignalEquals(result.data[0], expected, 0.00001, "Rendered timeline");
        if (result.debugCallsEnabled)
            Test.expectSignalEquals(dumped, expected, 0.00001, "Borrowed signal snapshots");
        else
            Test.expectEquals(dumped.length, 0, "No debug dumps when stripped");
    }
};
