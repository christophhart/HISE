#include "snex_TestSignalGenerator.h"

#include <cmath>
#include <limits>

namespace snex {
namespace cli {
using namespace juce;

namespace {
constexpr int maxSignalSamples = 10000000;
constexpr double twoPi = MathConstants<double>::twoPi;

double number(const var::NativeFunctionArgs& args, int index, const char* name)
{
	const auto& value = args.arguments[index];
	if (value.isBool())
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

hise::ValidatedJSON TestSignalGenerator::create(int oversampling)
{
	using Schema = hise::ValidatedJSON;
	using K = Schema::MetadataItem::Key;
	Schema signal({ { K::id, "Signal" }, { K::type, "JSON" },
		{ K::description, "Generate mono signals. Signal inputs accept buffers or numeric arrays" } });

	auto method = [&](const char* name, var::NativeFunction fn, const char* description,
	                  const char* result = "Signal")
	{
		auto f = signal.addProperty({ { K::id, name }, { K::type, "function" }, { K::description, description } });
		f.setReturnType({ { K::type, result } });
		f.setCallback(fn);
		return f;
	};
	auto generator = [&](const char* name, var::NativeFunction fn, const char* description)
	{
		auto f = method(name, fn, description);
		f.addArgs({ { K::id, "length" }, { K::type, "int" }, { K::description, "Sample count (1 to 10000000)" } });
		return f;
	};
	auto scalar = [](Schema& f, const char* name, const char* description, var fallback = {})
	{
		f.addArgs({ { K::id, name }, { K::type, "int|double" }, { K::description, description },
			{ K::optional, !fallback.isVoid() }, { K::defaultValue, fallback } });
	};
	auto gain = [&](Schema& f) { scalar(f, "amplitude", "Amplitude from -1 to 1", 1.0); };
	auto rate = [&](Schema& f) { scalar(f, "sampleRate", "Generator sample rate in Hz", 44100.0); };

	auto control = method("mod", [oversampling](const var::NativeFunctionArgs& args)
	{
		return mod(args, oversampling);
	}, "Resample a host signal at the DSP control rate, including --oversample");
	control.addArgs({ { K::id, "input" }, { K::type, "Signal" }, { K::description, "Audio-rate signal" } });
	auto array = method("toArray", toArray, "Snapshot a signal into an independent array", "Array[double]");
	array.addArgs({ { K::id, "buffer" }, { K::type, "Signal" }, { K::description, "Live input signal" } });
	auto buffer = method("fromArray", fromArray, "Copy numeric samples into an owned float buffer");
	buffer.addArgs({ { K::id, "samples" }, { K::type, "Array[int|double]" }, { K::description, "Sample values" } });

	generator("silence", silence, "Generate silence");
	for (bool isStep : { false, true })
	{
		auto f = isStep ? generator("step", step, "Hold the amplitude from position onwards")
		                : generator("impulse", impulse, "Set a single sample to the amplitude");
		f.addArgs({ { K::id, "position" }, { K::type, "int" }, { K::description, "Zero-based sample index" } });
		gain(f);
	}
	auto oscillator = [&](const char* name, var::NativeFunction fn, const char* description)
	{
		auto f = generator(name, fn, description);
		scalar(f, "frequency", "Frequency in Hz above zero and below Nyquist");
		gain(f);
		scalar(f, "phase", "Initial phase in radians", 0.0);
		rate(f);
	};
	oscillator("sine", sine, "Generate a sine wave");
	oscillator("saw", saw, "Generate a sawtooth without anti-aliasing");
	oscillator("square", square, "Generate a square wave without anti-aliasing");
	auto random = generator("noise", noise, "Generate reproducible noise");
	random.addArgs({ { K::id, "seed" }, { K::type, "int" }, { K::description, "Non-negative random seed" } });
	gain(random);
	auto chirp = generator("sweep", sweep, "Generate a logarithmic sine sweep");
	scalar(chirp, "startHz", "Starting frequency in Hz");
	scalar(chirp, "endHz", "Ending frequency in Hz");
	gain(chirp);
	rate(chirp);

	for (bool product : { false, true })
	{
		auto f = product ? method("multiply", multiply, "Multiply equal-length signals without modifying them")
		                 : method("sum", sum, "Add equal-length signals without modifying them");
		f.addArgs({ { K::id, "a" }, { K::type, "Signal" }, { K::description, "First signal" } });
		f.addArgs({ { K::id, "b" }, { K::type, "Signal" }, { K::description, "Second signal" } });
	}
	auto envelope = generator("decay", decay, "Generate a power decay from unity to silence");
	envelope.addArgs({ { K::id, "time" }, { K::type, "int" }, { K::description, "Decay duration in samples" } });
	scalar(envelope, "slope", "Positive exponent, 1 for linear", 1.0);
	auto line = generator("ramp", ramp, "Interpolate linearly and hold the endpoint gains outside the ramp");
	line.addArgs({ { K::id, "startTime" }, { K::type, "int" }, { K::description, "Start sample" } });
	line.addArgs({ { K::id, "stopTime" }, { K::type, "int" }, { K::description, "End sample" } });
	scalar(line, "startGain", "Initial gain");
	scalar(line, "stopGain", "Final gain");
	auto delayed = method("delay", delay, "Delay with zero padding and truncate to the original length");
	delayed.addArgs({ { K::id, "input" }, { K::type, "Signal" }, { K::description, "Input signal" } });
	delayed.addArgs({ { K::id, "delaySamples" }, { K::type, "int" }, { K::description, "Non-negative delay" } });
	return signal;
}

var TestSignalGenerator::defaultSignal()
{
	Array<var> s;
	s.add(new VariantBuffer(44100));
	s.add(new VariantBuffer(44100));
	return s;
}

int TestSignalGenerator::controlLength(int hostSamples, int oversampling)
{
	constexpr int factor = HISE_CONTROL_RATE_DOWNSAMPLING_FACTOR;
	const auto count = ((int64)hostSamples * oversampling + factor - 1) / factor;
	if (count > std::numeric_limits<int>::max())
		throw String("Control signal too long");
	return (int)count;
}

var TestSignalGenerator::mod(const var::NativeFunctionArgs& args, int oversampling)
{
	constexpr int factor = HISE_CONTROL_RATE_DOWNSAMPLING_FACTOR;
	auto* input = args.arguments[0].getBuffer();
	const int count = controlLength(input->size, oversampling);
	var result(new VariantBuffer(count));
	auto* output = result.getBuffer()->begin();
	const auto* samples = input->begin();
	for (int i = 0; i < count; ++i)
	{
		const auto position = (int64)i * factor;
		const int index = (int)(position / oversampling);
		const auto fraction = (float)(position % oversampling) / (float)oversampling;
		output[i] = samples[index];
		if (fraction != 0.0f && index + 1 < input->size)
			output[i] += fraction * (samples[index + 1] - samples[index]);
	}
	return result;
}

var TestSignalGenerator::toArray(const var::NativeFunctionArgs& args)
{
	auto* buffer = args.arguments[0].getBuffer();

	Array<var> samples;
	samples.ensureStorageAllocated(buffer->size);
	for (int i = 0; i < buffer->size; ++i)
		samples.add((double)buffer->begin()[i]);
	return var(std::move(samples));
}

var TestSignalGenerator::fromArray(const var::NativeFunctionArgs& args)
{

	auto* samples = args.arguments[0].getArray();
	if (samples == nullptr || samples->size() > maxSignalSamples)
		throw String("Signal.fromArray requires an array of at most ") + String(maxSignalSamples) + " samples";

	var result(new VariantBuffer(samples->size()));
	auto* buffer = result.getBuffer();
	for (int i = 0; i < samples->size(); ++i)
	{
		const auto& value = samples->getReference(i);
		if ((!value.isInt() && !value.isInt64() && !value.isDouble())
		    || !(std::abs((double)value) <= std::numeric_limits<float>::max()))
			throw String("Signal.fromArray requires a finite float at index ") + String(i);
		buffer->begin()[i] = (float)value;
	}
	return result;
}

var TestSignalGenerator::silence(const var::NativeFunctionArgs& args)
{
	return var(new VariantBuffer(length(args)));
}

var TestSignalGenerator::impulse(const var::NativeFunctionArgs& args)
{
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
	auto* a = args.arguments[0].getBuffer();
	auto* b = args.arguments[1].getBuffer();
	if (a->size != b->size)
		throw String("Signal.sum requires buffers of equal length");

	auto* result = new VariantBuffer(a->size);
	result->addSum(*a, *b);
	return var(result);
}

var TestSignalGenerator::multiply(const var::NativeFunctionArgs& args)
{
	auto* a = args.arguments[0].getBuffer();
	auto* b = args.arguments[1].getBuffer();
	if (a->size != b->size)
		throw String("Signal.multiply requires buffers of equal length");

	auto* result = new VariantBuffer(a->size);
	FloatVectorOperations::multiply(result->buffer.getWritePointer(0), a->buffer.getReadPointer(0),
	                                b->buffer.getReadPointer(0), a->size);
	return var(result);
}

var TestSignalGenerator::decay(const var::NativeFunctionArgs& args)
{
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
	auto* input = args.arguments[0].getBuffer();
	auto delaySamples = integer(args, 1, "delaySamples");

	auto* result = new VariantBuffer(input->size);
	if (delaySamples < input->size)
		FloatVectorOperations::copy(result->buffer.getWritePointer(0) + delaySamples,
		                            input->buffer.getReadPointer(0), input->size - delaySamples);
	return var(result);
}

} // namespace cli
} // namespace snex
