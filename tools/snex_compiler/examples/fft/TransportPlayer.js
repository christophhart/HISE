// Left: known DC, bin 5 and Nyquist. Right: a unique value at each source position.
var left = [];
var right = [];
var omega = 2 * Math.PI * 5 / 256;
for (var i = 0; i < 1024; ++i) {
    left.push(0.125 + 0.5 * Math.cos(omega * i + 0.3) + (i % 2 == 0 ? 0.0625 : -0.0625));
    right.push(i / 1024 - 0.5);
}
var ExternalData = [{ DataType: "AudioFile", index: 0, sampleRate: 48000, data: [left, right] }];
var ParameterEvents = [
    { ID: "InputHop", Timestamp: 0, Value: 0.5 },
    { ID: "InputHop", Timestamp: 173, Value: 1 },
    { ID: "Position", Timestamp: 173, Value: 413 / 1024 },
    { ID: "Loop", Timestamp: 501, Value: 1 },
    { ID: "InputHop", Timestamp: 501, Value: 2 },
    { ID: "Position", Timestamp: 501, Value: 967 / 1024 },
    { ID: "InputHop", Timestamp: 865, Value: -1 },
    { ID: "Position", Timestamp: 865, Value: 91 / 1024 },
    { ID: "InputHop", Timestamp: 1221, Value: 0 },
    { ID: "Position", Timestamp: 1221, Value: 277 / 1024 },
    { ID: "InputHop", Timestamp: 1581, Value: 1 },
    { ID: "Loop", Timestamp: 1581, Value: 0 },
    { ID: "Position", Timestamp: 1581, Value: 759 / 1024 }
];
var HiseEvents = [{ Type: "NoteOn", Number: 60, Value: 100, Timestamp: 339 }];
var TestSignal = { sampleRate: 48000, data: [Signal.silence(1910), Signal.silence(1910)] };

// Reference in sample coordinates, independent of host callback boundaries.
// A negative hop reverses window origins, not the samples within each window.
var expectedLeft = [];
var expectedRight = [];
var positions = [];
var deltas = [];
var angles = [];
var cursors = [0];
function segment(start, speed, loop, length) {
    // Probe the full window at output origin 0 (128 for the half-speed attack).
    angles.push(omega * (speed == 0.5 ? start : start + (speed - 1) * 128) + 0.3);
    for (var k = -1; k * 64 - 128 < length; ++k) {
        positions.push(k + 1, start + speed * k * 64 - 128, k * 64 - 128);
        deltas.push(k + 1, k == -1 ? 0 : speed * 64, k == -1 ? 0 : 64);
    }
    for (var n = 0; n < length; ++n) {
        var l = 0;
        var r = 0;
        var newest = Math.floor(n / 64);
        for (var w = newest - 3; w <= newest; ++w) {
            var index = start + n + (speed - 1) * (w * 64 + 128);
            if (loop) index = (index + 1024) % 1024;
            if (index >= 0 && index < 1024) {
                l += left[index];
                r += right[index];
            }
        }
        var cursor = start + speed * (n + 1);
        cursors.push(loop ? ((cursor + 1024) % 1024) / 1024 : Math.min(1, cursor / 1024));
        expectedLeft.push(l / 4);
        expectedRight.push(r / 4);
    }
}
// Effective boundaries for the standard 8-sample HISE event raster.
segment(0, 0.5, false, 176);
segment(413, 1, false, 336 - 176);
segment(0, 1, false, 504 - 336);     // MIDI retrigger
segment(967, 2, true, 864 - 504);    // forward seam
segment(91, -1, true, 1224 - 864);   // reverse seam
segment(277, 0, true, 1584 - 1224);  // freeze
segment(759, 1, false, 1910 - 1584); // one-shot tail and silence

var actualPositions = [];
var actualDeltas = [];
var shapes = 0;
var bins = 0;
var phases = 0;
var rendered = 0;
var cursorOK = true;
var RuntimeCallables = [
    { signature: "void Probe.cursor(int, double)", isDebugCall: true,
      callback: function(count, position) {
          rendered += count;
          cursorOK = cursorOK && position == cursors[rendered];
      } },
    { signature: "void Probe.position(int, double, double)", isDebugCall: true,
      callback: function(index, input, output) { actualPositions.push(index, input, output); } },
    { signature: "void Probe.delta(int, double, double)", isDebugCall: true,
      callback: function(index, input, output) { actualDeltas.push(index, input, output); } },
    { signature: "void Probe.shape(int, int, int)", isDebugCall: true,
      callback: function(size, count, hop) {
          Test.expect(size == 256 && count == 129 && hop == 64, "FFT shape");
          shapes++;
      } },
    { signature: "void Probe.bins(float, float, float)", isDebugCall: true,
      callback: function(dc, tone, nyquist) {
          Test.expectSignalEquals([dc, tone, nyquist], [0.125, 0.5, 0.0625], 0.00001, "Normalised bins");
          bins++;
      } },
    { signature: "void Probe.phase(float)", isDebugCall: true,
      callback: function(angle) {
          Test.expectAlmostEquals(Math.cos(angle - angles[phases]), 1, 0.0000001, "Bin 5 phase modulo one turn");
          phases++;
      } }
];
var Listeners = {
    onFinish: function(result) {
        Test.expectSignalEquals(result.data[0], expectedLeft, 0.00001, "Transport left");
        Test.expectSignalEquals(result.data[1], expectedRight, 0.00001, "Transport right");
        var count = result.debugCallsEnabled ? angles.length : 0;
        Test.expect(shapes == count && bins == count && phases == count, "Restart probes");
        Test.expect(cursorOK && rendered == (result.debugCallsEnabled ? 1910 : 0), "Audible block cursor");
        if (result.debugCallsEnabled) {
            Test.expectSignalEquals(actualPositions, positions, 0, "Unwrapped frame origins");
            Test.expectSignalEquals(actualDeltas, deltas, 0, "Child reset and signed deltas");
        } else {
            Test.expect(actualPositions.length == 0 && actualDeltas.length == 0, "No debug probes at O3");
        }
    }
};
