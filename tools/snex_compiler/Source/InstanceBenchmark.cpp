// Included by Main.cpp only for local Release benchmarks.
#include <chrono>
#if JUCE_MAC
#include <mach/mach.h>
#include <sys/resource.h>
#else
#include <windows.h>
#include <psapi.h>
#endif

namespace snex::instanceBenchmark
{
using Clock = std::chrono::steady_clock;

double elapsedMs(Clock::time_point start)
{
	return std::chrono::duration<double, std::milli>(Clock::now() - start).count();
}

struct Memory
{
	uint64_t resident = 0, peak = 0;
};

Memory sampleMemory()
{
#if JUCE_MAC
	mach_task_basic_info_data_t info {};
	mach_msg_type_number_t count = MACH_TASK_BASIC_INFO_COUNT;
	rusage usage {};
	if (task_info(mach_task_self(), MACH_TASK_BASIC_INFO, (task_info_t)&info, &count) == KERN_SUCCESS
		&& getrusage(RUSAGE_SELF, &usage) == 0)
		return { info.resident_size, (uint64_t)usage.ru_maxrss };
#else
	PROCESS_MEMORY_COUNTERS info {};
	if (GetProcessMemoryInfo(GetCurrentProcess(), &info, sizeof(info)))
		return { info.WorkingSetSize, info.PeakWorkingSetSize };
#endif
	return {};
}

#include "InstanceEchoCheck.cpp"

int run(const String& modeName, const String& path)
{
	MemoryBlock bytes;
	if (!File::getCurrentWorkingDirectory().getChildFile(path).loadFileAsData(bytes))
		return 1;

	if (modeName == "check")
		return checkEcho(bytes) ? 0 : 1;
	const bool explicitMode = modeName == "explicit";
	const bool automatic = modeName == "automatic";
	const bool shared = explicitMode || automatic;
	if (!shared && modeName != "independent")
		return 1;

	constexpr int count = 16;
	std::unique_ptr<snob::Runtime> instances[count];
	double loads[count];
	Memory memory[count + 1];
	memory[0] = sampleMemory();
	for (int i = 0; i < count; ++i)
	{
		instances[i] = std::make_unique<snob::Runtime>();
		auto& rt = *instances[i];
		const bool instantiate = explicitMode && i != 0;
		if (!automatic && !instantiate)
			rt.setProgramReuseEnabled(false);

		auto start = Clock::now();
		auto result = instantiate ? instances[0]->instantiate(rt) : rt.load(bytes, 2);
		loads[i] = elapsedMs(start); // Runtime::load has already destroyed its local Compiler.
		if (result.failed())
		{
			std::cerr << result.getErrorMessage() << std::endl;
			return 1;
		}
		if (!instantiate && rt.didReuseProgram() != (automatic && i != 0))
		{
			std::cerr << "Unexpected program reuse in " << modeName << " at index " << i << std::endl;
			return 1;
		}
		memory[i + 1] = sampleMemory();
	}

	const auto footprint = instances[0]->getProgramMemory();
	if (!footprint.codeUsed || footprint.codeReserved < footprint.codeUsed || !footprint.rootBytes)
		return 1;
	const auto first = instances[0]->findFunction("process");
	for (int i = 1; i < count; ++i)
	{
		auto entry = instances[i]->findFunction("process");
		if (!entry || entry.object == first.object || (entry.function == first.function) != shared)
		{
			std::cerr << "Unexpected code or root identity" << std::endl;
			return 1;
		}
	}

	auto start = Clock::now();
	for (int i = count - 1; i > 0; --i)
		instances[i].reset();
	auto dropMany = elapsedMs(start);
	auto survivor = sampleMemory();

	// Exercise the first runtime after the other compilers and runtimes have gone away.
	auto& rt = *instances[0];
	using Frame = Types::span<float, 2>;
	using Block = Types::ProcessData<2>;
	using Specs = Types::PrepareSpecs;
	auto prepare = rt.findFunction("prepare", "void(PrepareSpecs*)");
	auto reset = rt.findFunction("reset", "void()");
	auto setData = rt.findFunction("setExternalData", "void(ExternalData*,int)");
	auto process = rt.findFunction("process", "void(ProcessData<2>*)");
	auto frame = rt.findFunction("processFrame", "void(span<float, 2>*)");
	if (!prepare || !reset || !setData || !process || !frame)
	{
		std::cerr << "Missing InstanceEcho callback" << std::endl;
		return 1;
	}

	constexpr int size = 64, iterations = 32768;
	Specs specs { 48000.0, size, 2 };
	Frame wet = { 0.25f, 0.125f };
	ExternalData levels(wet, ExternalData::DataType::SliderPack);
	prepare.call<void>(&specs);
	setData.call<void>(&levels, 0);
	float left[size], right[size];
	float* channels[] = { left, right };
	Block block(channels, size);
	Frame sample;
	double times[2];
	for (int mode = 0; mode < 2; ++mode)
	{
		reset.call<void>();
		for (int i = -128; i < iterations; ++i)
		{
			if (i == 0)
				start = Clock::now();
			if (mode == 0)
			{
				std::fill_n(left, size, 0.5f);
				std::fill_n(right, size, -0.5f);
				process.call<void>(&block);
			}
			else
			{
				for (int j = 0; j < size; ++j)
				{
					sample[0] = 0.5f;
					sample[1] = -0.5f;
					frame.call<void>(&sample);
				}
			}
		}
		times[mode] = elapsedMs(start) * 1.0e6 / (iterations * size);
		if ((mode ? sample[0] : left[size - 1]) != 0.5f || (mode ? sample[1] : right[size - 1]) != -0.375f)
		{
			std::cerr << "Unexpected steady-state echo output" << std::endl;
			return 1;
		}
	}

	auto parameter = rt.findFunction("setParameter0", "void(double)");
	if (!parameter)
		return 1;
	start = Clock::now();
	for (int i = 0; i < iterations * size; ++i)
		parameter.call<void>((i & 1) ? 0.25 : 0.75);
	const auto parameterNs = elapsedMs(start) * 1.0e6 / (iterations * size);

	start = Clock::now();
	instances[0].reset();
	auto dropLast = elapsedMs(start);
	auto empty = sampleMemory();
	for (auto m : memory)
		if (!m.resident || !m.peak)
			return 1;
	if (!survivor.resident || !empty.resident)
		return 1;

	std::cout << "cold_ms repeated_ms drop15_ms drop1_ms rss0 rss1 rss16 peak16 survivor1 final0 peak "
	          << "block_ns frame_ns code_used code_reserved root_bytes parameter_ns\n";
	std::sort(loads + 1, loads + count);
	std::cout << loads[0] << ' ' << loads[count / 2] << ' ' << dropMany << ' ' << dropLast << ' '
	          << memory[0].resident << ' ' << memory[1].resident << ' ' << memory[count].resident << ' '
	          << memory[count].peak << ' ' << survivor.resident << ' ' << empty.resident << ' ' << empty.peak
	          << ' ' << times[0] << ' ' << times[1] << ' ' << footprint.codeUsed << ' ' << footprint.codeReserved
	          << ' ' << footprint.rootBytes << ' ' << parameterNs << std::endl;
	return 0;
}
}
