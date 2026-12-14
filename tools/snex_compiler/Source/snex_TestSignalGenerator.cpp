#include "snex_TestSignalGenerator.h"

#include <cmath>
#include <limits>

namespace snex {
namespace cli {
using namespace juce;

namespace {
constexpr int maxSignalSamples = 10000000;
constexpr double twoPi = MathConstants<double>::twoPi;

void requireCount(const var::NativeFunctionArgs& args, int count, const char* name)
{
	if (args.numArguments != count)
		throw String(name) + " requires " + String(count) + " arguments";
}

double number(const var::NativeFunctionArgs& args, int index, const char* name)
{
	const auto& value = args.arguments[index];
	if (!value.isInt() && !value.isInt64() && !value.isDouble())
		throw String(name) + " must be a number";

	auto result = (double)value;
	if (!std::isfinite(result))
		throw String(name) + " must be finite";
	return result;
}

int integer(const var::NativeFunctionArgs& args, int index, const char* name)
{
	auto value = number(args, index, name);
	if (value < 0.0 || value > (double)std::numeric_limits<int>::max() || std::floor(value) != value)
		throw String(name) + " must be a non-negative integer";
	return (int)value;
}

int length(const var::NativeFunctionArgs& args)
{
	auto n = integer(args, 0, "length");
	if (n == 0 || n > maxSignalSamples)
		throw String("length must be between 1 and ") + String(maxSignalSamples);
	return n;
}

double amplitude(const var::NativeFunctionArgs& args, int index)
{
	auto value = number(args, index, "amplitude");
	if (std::abs(value) > 1.0)
		throw String("amplitude must be between -1 and 1");
	return value;
}

double sampleRate(const var::NativeFunctionArgs& args, int index)
{
	auto value = number(args, index, "sampleRate");
	if (value <= 0.0)
		throw String("sampleRate must be positive");
	return value;
}

void frequency(double value, double sr)
{
	if (value <= 0.0 || value >= sr * 0.5)
		throw String("frequency must be above 0 and below Nyquist");
}
} // namespace

DynamicObject* TestSignalGenerator::create()
{
	auto* object = new DynamicObject();
	object->setProperty("silence", var(var::NativeFunction(silence)));
	object->setProperty("impulse", var(var::NativeFunction(impulse)));
	object->setProperty("step", var(var::NativeFunction(step)));
	object->setProperty("sine", var(var::NativeFunction(sine)));
	object->setProperty("saw", var(var::NativeFunction(saw)));
	object->setProperty("square", var(var::NativeFunction(square)));
	object->setProperty("noise", var(var::NativeFunction(noise)));
	object->setProperty("sweep", var(var::NativeFunction(sweep)));
	object->setProperty("sum", var(var::NativeFunction(sum)));
	object->setProperty("multiply", var(var::NativeFunction(multiply)));
	object->setProperty("decay", var(var::NativeFunction(decay)));
	object->setProperty("ramp", var(var::NativeFunction(ramp)));
	object->setProperty("delay", var(var::NativeFunction(delay)));
	return object;
}

var TestSignalGenerator::defaultSignal()
{
	Array<var> s;
	s.add(new VariantBuffer(44100));
	s.add(new VariantBuffer(44100));
	return s;
}

var TestSignalGenerator::silence(const var::NativeFunctionArgs& args)
{
	requireCount(args, 1, "Signal.silence(length)");
	return var(new VariantBuffer(length(args)));
}

var TestSignalGenerator::impulse(const var::NativeFunctionArgs& args)
{
	requireCount(args, 3, "Signal.impulse(length, position, amplitude)");
	auto n = length(args);
	auto position = integer(args, 1, "position");
	auto value = amplitude(args, 2);
	if (position >= n)
		throw String("position must be less than length");
	auto* buffer = new VariantBuffer(n);
	(*buffer)[position] = (float)value;
	return var(buffer);
}

var TestSignalGenerator::step(const var::NativeFunctionArgs& args)
{
	requireCount(args, 3, "Signal.step(length, position, amplitude)");
	auto n = length(args);
	auto position = integer(args, 1, "position");
	auto value = amplitude(args, 2);
	if (position >= n)
		throw String("position must be less than length");
	auto* buffer = new VariantBuffer(n);
	for (int i = position; i < n; ++i)
		(*buffer)[i] = (float)value;
	return var(buffer);
}

var TestSignalGenerator::sine(const var::NativeFunctionArgs& args)
{
	requireCount(args, 5, "Signal.sine(length, frequency, amplitude, phase, sampleRate)");
	auto n = length(args);
	auto hz = number(args, 1, "frequency");
	auto gain = amplitude(args, 2);
	auto phase = number(args, 3, "phase");
	auto sr = sampleRate(args, 4);
	frequency(hz, sr);
	auto* buffer = new VariantBuffer(n);
	for (int i = 0; i < n; ++i)
		(*buffer)[i] = (float)(gain * std::sin(phase + twoPi * hz * i / sr));
	return var(buffer);
}

var TestSignalGenerator::saw(const var::NativeFunctionArgs& args)
{
	requireCount(args, 5, "Signal.saw(length, frequency, amplitude, phase, sampleRate)");
	auto n = length(args);
	auto hz = number(args, 1, "frequency");
	auto gain = amplitude(args, 2);
	auto phase = number(args, 3, "phase");
	auto sr = sampleRate(args, 4);
	frequency(hz, sr);

	auto cycle = std::fmod(phase / twoPi, 1.0);
	if (cycle < 0.0)
		cycle += 1.0;

	auto* buffer = new VariantBuffer(n);
	for (int i = 0; i < n; ++i)
	{
		(*buffer)[i] = (float)(gain * (2.0 * cycle - 1.0));
		cycle += hz / sr;
		if (cycle >= 1.0)
			cycle -= 1.0;
	}
	return var(buffer);
}

var TestSignalGenerator::square(const var::NativeFunctionArgs& args)
{
	requireCount(args, 5, "Signal.square(length, frequency, amplitude, phase, sampleRate)");
	auto n = length(args);
	auto hz = number(args, 1, "frequency");
	auto gain = amplitude(args, 2);
	auto phase = number(args, 3, "phase");
	auto sr = sampleRate(args, 4);
	frequency(hz, sr);

	auto cycle = std::fmod(phase / twoPi, 1.0);
	if (cycle < 0.0)
		cycle += 1.0;

	auto* buffer = new VariantBuffer(n);
	for (int i = 0; i < n; ++i)
	{
		(*buffer)[i] = (float)(cycle < 0.5 ? gain : -gain);
		cycle += hz / sr;
		if (cycle >= 1.0)
			cycle -= 1.0;
	}
	return var(buffer);
}

var TestSignalGenerator::noise(const var::NativeFunctionArgs& args)
{
	requireCount(args, 3, "Signal.noise(length, seed, amplitude)");
	auto n = length(args);
	auto seed = integer(args, 1, "seed");
	auto gain = amplitude(args, 2);
	auto state = (uint32_t)seed;
	auto* buffer = new VariantBuffer(n);
	for (int i = 0; i < n; ++i)
	{
		state = state * 1664525u + 1013904223u;
		(*buffer)[i] = (float)(gain * ((double)(state >> 8) / 8388608.0 - 1.0));
	}
	return var(buffer);
}

var TestSignalGenerator::sweep(const var::NativeFunctionArgs& args)
{
	requireCount(args, 5, "Signal.sweep(length, startHz, endHz, amplitude, sampleRate)");
	auto n = length(args);
	auto startHz = number(args, 1, "startHz");
	auto endHz = number(args, 2, "endHz");
	auto gain = amplitude(args, 3);
	auto sr = sampleRate(args, 4);
	frequency(startHz, sr);
	frequency(endHz, sr);
	auto* buffer = new VariantBuffer(n);
	double phase = 0.0;
	const double ratio = n > 1 ? std::log(endHz / startHz) / (n - 1) : 0.0;
	for (int i = 0; i < n; ++i)
	{
		(*buffer)[i] = (float)(gain * std::sin(phase));
		phase = std::fmod(phase + twoPi * startHz * std::exp(ratio * i) / sr, twoPi);
	}
	return var(buffer);
}

var TestSignalGenerator::sum(const var::NativeFunctionArgs& args)
{
	requireCount(args, 2, "Signal.sum(a, b)");
	auto* a = args.arguments[0].getBuffer();
	auto* b = args.arguments[1].getBuffer();
	if (a == nullptr || b == nullptr)
		throw String("Signal.sum requires two VariantBuffers");
	if (a->size != b->size)
		throw String("Signal.sum requires buffers of equal length");

	auto* result = new VariantBuffer(a->size);
	result->addSum(*a, *b);
	return var(result);
}

var TestSignalGenerator::multiply(const var::NativeFunctionArgs& args)
{
	requireCount(args, 2, "Signal.multiply(a, b)");
	auto* a = args.arguments[0].getBuffer();
	auto* b = args.arguments[1].getBuffer();
	if (a == nullptr || b == nullptr)
		throw String("Signal.multiply requires two VariantBuffers");
	if (a->size != b->size)
		throw String("Signal.multiply requires buffers of equal length");

	auto* result = new VariantBuffer(a->size);
	FloatVectorOperations::multiply(result->buffer.getWritePointer(0), a->buffer.getReadPointer(0),
	                                b->buffer.getReadPointer(0), a->size);
	return var(result);
}

var TestSignalGenerator::decay(const var::NativeFunctionArgs& args)
{
	requireCount(args, 3, "Signal.decay(length, time, slope)");
	auto n = length(args);
	auto time = integer(args, 1, "time");
	auto slope = number(args, 2, "slope");
	if (time == 0 || time > n)
		throw String("time must be between 1 and length");
	if (slope <= 0.0)
		throw String("slope must be positive");

	auto* result = new VariantBuffer(n);
	for (int i = 0; i < time; ++i)
		(*result)[i] = (float)std::pow(1.0 - (double)i / time, slope);
	return var(result);
}

var TestSignalGenerator::ramp(const var::NativeFunctionArgs& args)
{
	requireCount(args, 5, "Signal.ramp(length, startTime, stopTime, startGain, stopGain)");
	auto n = length(args);
	auto startTime = integer(args, 1, "startTime");
	auto stopTime = integer(args, 2, "stopTime");
	auto startGain = number(args, 3, "startGain");
	auto stopGain = number(args, 4, "stopGain");
	if (startTime >= stopTime || stopTime > n)
		throw String("ramp requires startTime < stopTime <= length");

	auto* result = new VariantBuffer(n);
	for (int i = 0; i < n; ++i)
	{
		if (i <= startTime)
			(*result)[i] = (float)startGain;
		else if (i >= stopTime)
			(*result)[i] = (float)stopGain;
		else
			(*result)[i] = (float)(startGain + (stopGain - startGain) *
			                       ((double)(i - startTime) / (stopTime - startTime)));
	}
	return var(result);
}

var TestSignalGenerator::delay(const var::NativeFunctionArgs& args)
{
	requireCount(args, 2, "Signal.delay(input, delaySamples)");
	auto* input = args.arguments[0].getBuffer();
	if (input == nullptr)
		throw String("Signal.delay requires a VariantBuffer input");
	auto delaySamples = integer(args, 1, "delaySamples");

	auto* result = new VariantBuffer(input->size);
	if (delaySamples < input->size)
		FloatVectorOperations::copy(result->buffer.getWritePointer(0) + delaySamples,
		                            input->buffer.getReadPointer(0), input->size - delaySamples);
	return var(result);
}

} // namespace cli
} // namespace snex
