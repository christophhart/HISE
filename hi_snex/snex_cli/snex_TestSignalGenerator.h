#pragma once

namespace snex {
namespace cli {

/** Native JS helpers that produce mono VariantBuffers for test fixtures.

    Use them in test.js, for example:
    var TestSignal = {
        sampleRate: 44100,
        data: [Signal.sine(44100, 440, 0.5, 0, 44100), Signal.sine(44100, 440, 0.5, 0, 44100)]
    };

    All lengths and positions are in samples; phase is in radians. Sweep frequency
    progresses logarithmically. Noise is reproducible for a given integer seed.
    Signal.saw and Signal.square use sine's arguments (phase in radians) and
    are intentionally naive, without anti-aliasing.
    Signal.toArray(buffer) snapshots samples into a Javascript array, even for
    borrowed callback buffers. Signal.fromArray(samples) copies numeric values
    into an owned float buffer. Neither conversion shares sample storage.
    Signal.sum(a, b) and Signal.multiply(a, b) combine equally sized buffers
    into a new buffer without changing either input. Signal.decay(length, time, slope)
    uses a power curve (slope 1 is linear) and reaches zero at time samples.
    Signal.ramp(length, startTime, stopTime, startGain, stopGain) holds the
    start gain before startTime and the stop gain from stopTime onward.
    Signal.delay(input, delaySamples) shifts a buffer with zero padding and
    truncates it to the original length.
*/
struct TestSignalGenerator
{
	static hise::ValidatedJSON create(int oversampling = 1);
	static int controlLength(int hostSamples, int oversampling);
	static juce::var defaultSignal();

private:
	static juce::var toArray(const juce::var::NativeFunctionArgs& args);
	static juce::var mod(const juce::var::NativeFunctionArgs& args, int oversampling);
	static juce::var fromArray(const juce::var::NativeFunctionArgs& args);
	static juce::var silence(const juce::var::NativeFunctionArgs& args);
	static juce::var impulse(const juce::var::NativeFunctionArgs& args);
	static juce::var step(const juce::var::NativeFunctionArgs& args);
	static juce::var sine(const juce::var::NativeFunctionArgs& args);
	static juce::var saw(const juce::var::NativeFunctionArgs& args);
	static juce::var square(const juce::var::NativeFunctionArgs& args);
	static juce::var noise(const juce::var::NativeFunctionArgs& args);
	static juce::var sweep(const juce::var::NativeFunctionArgs& args);
	static juce::var sum(const juce::var::NativeFunctionArgs& args);
	static juce::var multiply(const juce::var::NativeFunctionArgs& args);
	static juce::var decay(const juce::var::NativeFunctionArgs& args);
	static juce::var ramp(const juce::var::NativeFunctionArgs& args);
	static juce::var delay(const juce::var::NativeFunctionArgs& args);
};

} // namespace cli
} // namespace snex
