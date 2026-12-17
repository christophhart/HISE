// An identity channel and a stateful channel share a rectangular window.
var left = [];
var right = [];
for (var i = 0; i < 16384; ++i) {
    left.push(i == 0 ? 1 : i == 14001 ? -0.75 : i == 16382 ? 0.5 : 0);
    right.push(((i * 17) % 103) / 103 - 0.5);
}
var ExternalData = [{ DataType: "AudioFile", index: 0, sampleRate: 48000, data: [left, right] }];
var HiseEvents = [{ Type: "NoteOn", Number: 60, Value: 100, Timestamp: 16384 }];
var length = 16384 + 32779;
var TestSignal = { sampleRate: 48000, data: [Signal.silence(length), Signal.silence(length)] };
var expectedLeft = [];
var expectedRight = [];
function nearest(x) { return x < 0 ? -Math.floor(0.5 - x) : Math.floor(0.5 + x); }
function segment(count, anchor, hin, hout) {
    // Both grids start at k = -1. Sum every window containing sample t.
    for (var t = 0; t < count; ++t) {
        var l = 0;
        var r = 0;
        var weights = 0;
        for (var k = Math.floor(t / hout) - 2; k <= Math.floor(t / hout) + 2; ++k) {
            var j = t - nearest(k * hout) + 128;
            if (j < 0 || j >= 256) continue;
            var index = anchor + nearest(k * hin) - 128 + j;
            if (index >= 0 && index < 16384) {
                l += left[index];
                r += (1 + (k + 1) % 3) * 0.25 * right[index];
            }
            weights++;
        }
        expectedLeft.push(hin == hout ? left[t] : l / weights);
        expectedRight.push(r / weights);
    }
}
segment(16384, 0, 96, 96);
segment(32779, 14001, -32.5, 95.5);
var Listeners = {
    onFinish: function(result) {
        Test.expectSignalEquals(result.data[0], expectedLeft, 0.00001, "Unity impulses and centred reads");
        Test.expectSignalEquals(result.data[1], expectedRight, 0.00001, "Stateful overlap");
    }
};
