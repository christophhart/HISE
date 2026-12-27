// Setup: converted global signals, a sparse extra slot and direct control-rate pitch data.
// Scenario: change the global slot at 24, send a note at 64 and finish inside a control interval.
// Expected: all three native ramps follow the absolute timeline, including the partial tail.
var length = 1035;
var input = [];
var pitch = [];
var extra = [];
for (var i = 0; i < length; ++i) {
    input.push(i / 2048);
    if (i % 8 == 0) {
        pitch.push(1 + i / 2048);
        extra.push(i / 4096);
    }
}
var TestSignal = { sampleRate: 48000, data: [Signal.silence(length), Signal.silence(length)] };
var RuntimeTargets = {
    GlobalModulators: [
        { index: 0, signal: Signal.mod(Signal.silence(length)) },
        { index: 2, signal: Signal.mod(Signal.fromArray(input)) }
    ],
    ExtraModulators: [{ index: 1, signal: extra }],
    PitchModulation: Signal.fromArray(pitch)
};
var ParameterEvents = [{ ID: "Slot", Value: 2, Timestamp: 24 }];
var HiseEvents = [{ Type: "NoteOn", Number: 60, Value: 96, Timestamp: 64 }];
var Listeners = {
    onFinish: function(result) {
        var a = [];
        var b = [];
        for (var i = 0; i < length; ++i) {
            var delayed = i < 8 ? 0 : i - 8;
            var globalValue = i < 24 ? 0 : (i < 32 ? (i - 24) * 3 : delayed);
            b.push(globalValue / 2048 + delayed / 4096);
            var position = i >= 64 && i < 72 ? 64 : delayed;
            a.push(i < 8 ? i / 8 : 1 + position / 2048);
        }
        Test.expectSignalEquals(result.data[0], a, 0.00001, "Pitch and note-on phase");
        Test.expectSignalEquals(result.data[1], b, 0.00001, "Global and extra slot alignment");
    }
};
