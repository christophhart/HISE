// The test runner substitutes this path for each fixture.
var source = "../wave_files/beat.wav";
var reference = File.loadAudioFile(source);
Test.expectEquals(reference.numChannels, 2, "Stereo source");

// Silent host input rules out accidental pass-through. The player reads slot zero.
var TestSignal = {
    sampleRate: reference.sampleRate,
    data: [Signal.silence(reference.numSamples), Signal.silence(reference.numSamples)]
};
var ExternalData = [{ DataType: "AudioFile", index: 0, file: source }];

var Listeners = {
    onFinish: function(result) {
        Test.expectEquals(result.numSamples, reference.numSamples, "Full duration");
        Test.expectSignalEquals(result.data[0], reference.data[0], 0.00001, "Left from sample zero");
        Test.expectSignalEquals(result.data[1], reference.data[1], 0.00001, "Right from sample zero");
    }
};
