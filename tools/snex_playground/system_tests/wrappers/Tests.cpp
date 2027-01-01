namespace wrappers
{
namespace wrap = scriptnode::wrap;
namespace math = scriptnode::math;
namespace core = scriptnode::core;
namespace container = scriptnode::container;
namespace parameter = scriptnode::parameter;
using scriptnode::ObjectWithValueTree;
using Types::ProcessData;
using Types::PrepareSpecs;

namespace frame_tanh
{
#include "frame_tanh.h"
}
namespace event_tanh
{
#include "event_tanh.h"
}
namespace fixed_tanh
{
#include "fixed_tanh.h"
}

namespace chain_tanh
{
#include "chain_tanh.h"
}

namespace slice_peaks
{
#include "slice_peaks.h"
}

namespace outer_chain
{
#include "outer_chain.h"
}

namespace nested_slices
{
#include "nested_slices.h"
}

namespace mono_chain
{
#include "mono_chain.h"
}

enum class Probe { Tanh, SlicePeaks, OuterChain, NestedSlices };

/** Setup: Mono or stereo audio with distinct channel values and events around the eight-sample boundary.
 *  Scenario: Prepare and process a short block and a block with two full chunks and a tail.
 *  Expected: Native and compiled samples match the transfer curve and the last slice has the expected peak.
 */
template <int Channels>
void check(SystemTests& suite, const String& name, int (*native)(ProcessData<Channels>&, PrepareSpecs&),
           int stages = 1, Probe probe = Probe::Tanh, const String& imported = {},
           jit::SourceLibraries::Provider::Ptr provider = {})
{
	String includes = "#include <math>\n#include <wrap>\n";
	const bool outer = probe == Probe::OuterChain;
	const bool nested = probe == Probe::NestedSlices;
	if (probe == Probe::SlicePeaks || outer)
		includes << "#include <core>\n";
	if (stages > 1)
		includes << "#include <parameter>\n#include <container>\n";
	SystemTests::Coverage coverage;
	coverage.provider = provider;
	if ((outer || nested) && !provider)
		coverage.smoke.add("snob-o3");
	suite.runCases(provider ? name : "wrappers/" + name, coverage, Channels, includes,
	               [&](const String& replay, auto first, auto second, int instances)
	{
		for (int length : { 5, 16, 19 })
		{
			const int firstTime = length == 16 ? 0 : 7;
			const int secondTime = length == 16 ? 0 : 8;
			const int ignoredTime = length == 16 ? 8 : 16;
			float reference[Channels][19] = {};
			for (int instance = 0; instance <= instances; ++instance)
			{
				float samples[Channels][19] = {};
				float* channels[Channels];
				auto input = [=](int c, int i)
				{
					if (stages == 0 || outer)
						return (length - i) * (c == 0 ? 1.0f : -0.5f) / 32.0f;
					return (c == 0 ? 0.125f : -0.25f) * (i + 1);
				};
				for (int c = 0; c < Channels; ++c)
				{
					channels[c] = samples[c];
					for (int i = 0; i < length; ++i)
						samples[c][i] = input(c, i);
				}
				ProcessData<Channels> data(channels, length);
				HiseEvent notes[] = { { HiseEvent::Type::NoteOn, 60, 100, 1 },
				                      { HiseEvent::Type::NoteOff, 60, 0, 1 },
				                      { HiseEvent::Type::NoteOn, 64, 100, 1 } };
				notes[0].setTimeStamp(firstTime);
				notes[1].setTimeStamp(secondTime);
				notes[2].setTimeStamp(ignoredTime);
				notes[2].ignoreEvent(true);
				Types::dyn<HiseEvent> events(notes, 3);
				if (length != 5)
					data.setEventBuffer(events);
				PrepareSpecs ps { 48000.0, 19, Channels };
				auto result = instance == 0 ? native(data, ps)
				                            : (instance == 1 ? first : second).template call<int>(&data, &ps);
				// With descending samples the last frame, event slice and fixed chunk peak at
				// 1, 11 and 3 units respectively. A short block has no events or chunk split.
				int expectedResult = 19;
				const int eventPeak = length == 5 ? length : length - secondTime;
				const int fixedPeak = 1 + (length - 1) % 8;
				if (outer)
					expectedResult = eventPeak * 100 + fixedPeak;
				else if (probe == Probe::SlicePeaks)
					expectedResult = 10000 + eventPeak * 100 + fixedPeak;
				suite.expectEquals(result, expectedResult, replay + " length=" + String(length));
				suite.expect(ps.blockSize == 19, replay + " caller block size changed");
				suite.expect(notes[0].getTimeStamp() == firstTime && notes[1].getTimeStamp() == secondTime
				             && notes[2].getTimeStamp() == ignoredTime && notes[2].isIgnored(), replay + " event metadata");
				for (int c = 0; c < Channels; ++c)
				{
					for (int i = 0; i < length; ++i)
					{
						auto expected = input(c, i);
						for (int stage = 0; stage < stages; ++stage)
							expected = std::tanh(expected);
						if (nested)
						{
							// Both traces start with block size 8. At sample 8 the fixed outer
							// receives local time 0, while the event outer receives time 8.
							if (length == 5)
								expected += 2 * (8 * 32 + 5);
							else if (length == 16)
								expected += 2 * (2000 + 8);
							else if (i < 7)
								expected += 2 * (8 * 32 + 7);
							else if (i == 7)
								expected += 2 * (1000 + 7 * 32 + 1);
							else
								expected += 4000 + 8 * 32 + 2 * (i < 16 ? 8 : 3);
						}
						auto actual = samples[c][i];
						if (instance == 0)
							reference[c][i] = actual;
						if (std::abs(actual - expected) <= 1.0e-6f && std::abs(actual - reference[c][i]) <= 1.0e-6f)
							continue;
						String message;
						message << replay << " length=" << length << " channel=" << c << " sample=" << i
						        << " input=" << input(c, i) << " expected=" << expected << " native=" << reference[c][i]
						        << " actual=" << actual;
						suite.expect(false, message);
						break;
					}
				}
			}
		}
	}, provider ? includes + imported : String());
}

void run(SystemTests& suite)
{
	check(suite, "frame_tanh", frame_tanh::test);
	check(suite, "event_tanh", event_tanh::test);
	check(suite, "fixed_tanh", fixed_tanh::test);
	check(suite, "chain_tanh", chain_tanh::test, 3);
	check(suite, "slice_peaks", slice_peaks::test, 0, Probe::SlicePeaks);
	check(suite, "outer_chain", outer_chain::test, 2, Probe::OuterChain);
	check(suite, "nested_slices", nested_slices::test, 0, Probe::NestedSlices);
	check(suite, "mono_chain", mono_chain::test, 2);
}
}
