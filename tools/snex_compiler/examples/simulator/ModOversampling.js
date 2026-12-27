// Setup: host-rate ramps for ModTimeline.snex with the default control factor of 8.
// Scenario: resample at the CLI DSP rate, switching global slots inside a host block.
// Expected: exact control samples, and the same host-time slopes after the decimator settles.
var length = 1035;
var input = [];
for (var i = 0; i < length; ++i)
    input.push(i / 2048);
var control = Signal.mod(Signal.fromArray(input));
var TestSignal = { sampleRate: 48000, data: [Signal.silence(length), Signal.silence(length)] };
var RuntimeTargets = {
    GlobalModulators: [
        { index: 0, signal: Signal.mod(Signal.silence(length)) },
        { index: 2, signal: control }
    ],
    ExtraModulators: [{ index: 1, signal: control }],
    PitchModulation: control
};
var ParameterEvents = [{ ID: "Slot", Value: 2, Timestamp: 248 }];
var Listeners = {
    onPrepare: function(specs) {
        var expected = [];
        var stride = 8 * 48000 / specs.sampleRate;
        for (var i = 0; i < length; i += stride)
            expected.push((i > length - 1 ? length - 1 : i) / 2048);
        Test.expectSignalEquals(control, expected, 0, "DSP control grid and held final sample");
    },
    onFinish: function(result) {
        var a = Signal.toArray(result.data[0]);
        var b = Signal.toArray(result.data[1]);
        Test.expectAlmostEquals(a[960] - a[448], 0.25, 0.0001, "Pitch slope");
        Test.expectAlmostEquals(b[192], a[192], 0.0001, "Extra only before switch");
        Test.expectAlmostEquals(b[960] - b[448], 0.5, 0.0001, "Global plus extra slope");
    }
};
