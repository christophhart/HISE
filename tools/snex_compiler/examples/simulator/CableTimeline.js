// Setup: two A subscribers and an event-only B on a short mono timeline.
// Scenario: send through A, then collide automation, two cable updates and MIDI at 64.
// Expected: the sender ignores its own send, both receive host changes, and MIDI sees the last update.
var TestSignal = { sampleRate: 48000, data: [Signal.silence(131)] };
var RuntimeTargets = { GlobalCables: { A: 0.125 } };
var HiseEvents = [{ Type: "NoteOn", Number: 60, Value: 96, Timestamp: 64 }];
var GlobalCableEvents = [
    { ID: "A", Timestamp: 64, Value: 0.5 },
    { ID: "B", Timestamp: 96, Value: 0.125 },
    { ID: "A", Timestamp: 64, Value: 0.25 }
];
var ParameterEvents = [
    { ID: "Send", Timestamp: 23, Value: 0.5 },
    { ID: "Send", Timestamp: 64, Value: 1.0 }
];
var Listeners = {
    onFinish: function(result) {
        var expected = [];
        for (var i = 0; i < 131; ++i)
            expected.push(i < 24 ? 0.25 : (i < 64 ? 0.625 : (i < 96 ? 0.75 : 0.875)));
        Test.expectSignalEquals(result.data[0], expected, 0.00001, "Cable delivery and ordering");
    }
};
