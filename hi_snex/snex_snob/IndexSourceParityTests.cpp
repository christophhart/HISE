/*  ===========================================================================
*
*   This file is part of HISE.
*   Copyright 2026 Christoph Hart
*
*   HISE is free software: you can redistribute it and/or modify
*   it under the terms of the GNU General Public License as published by
*   the Free Software Foundation, either version 3 of the License, or
*   (at your option) any later version.
*
*   HISE is distributed in the hope that it will be useful,
*   but WITHOUT ANY WARRANTY; without even the implied warranty of
*   MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
*   GNU General Public License for more details.
*
*   You should have received a copy of the GNU General Public License
*   along with HISE.  If not, see <http://www.gnu.org/licenses/>.
*
*   Commercial licences for using HISE in a closed source project are
*   available on request. Please visit the project's website to get more
*   information about commercial licensing:
*
*   http://www.hartinstruments.net/hise/
*
*   HISE is based on the JUCE library,
*   which also must be licensed for commercial applications:
*
*   http://www.juce.com
*
*   ===========================================================================
*/

namespace snex
{
namespace snob
{
using namespace juce;
using namespace hise;

class IndexSourceParityTests : public jit::FilterableUnitTest
{
public:
	IndexSourceParityTests() : FilterableUnitTest("index_source_parity", "snex_index") {}

	/** Setup: Native index types and matching SNEX declarations over fixed and dynamic buffers.
	 *  Scenario: Compile directly and reload from a SNOB, sampling negative positions and both sides of seams.
	 *  Expected: Both implementations match native getFrom bitwise without overwriting adjacent lanes.
	 */
	void runTest() override
	{
		checkPolicy<index::wrapped<7, false>>(false);
		checkPolicy<index::clamped<7, false>>(false);
		for (bool dynamicBuffer : {false, true})
		{
			checkPolicy<index::wrapped<0, false>>(dynamicBuffer);
			checkPolicy<index::clamped<0, false>>(dynamicBuffer);
		}
	}

private:
	template <class Base> void checkPolicy(bool dynamicBuffer)
	{
		check<Base, float, 0>(dynamicBuffer);
		checkCoordinate<index::normalised<float, Base>>(dynamicBuffer);
		checkCoordinate<index::unscaled<float, Base>>(dynamicBuffer);
		checkCoordinate<index::normalised<double, Base>>(dynamicBuffer);
		checkCoordinate<index::unscaled<double, Base>>(dynamicBuffer);
	}

	template <class Coordinate> void checkCoordinate(bool dynamicBuffer)
	{
		using Scalar = typename Coordinate::Type;
		check<Coordinate, Scalar, 0>(dynamicBuffer);
		check<index::lerp<Coordinate>, Scalar, 0>(dynamicBuffer);
		check<index::hermite<Coordinate>, Scalar, 0>(dynamicBuffer);
		// Three and four lanes can have the same padded stride but must not share a logical width.
		check<index::lerp<Coordinate>, Scalar, 3>(dynamicBuffer);
		check<index::hermite<Coordinate>, Scalar, 4>(dynamicBuffer);
	}

	template <class Index, typename Scalar, int Width> void check(bool dynamicBuffer)
	{
		using Input = typename Index::Type;
		using Element = std::conditional_t<Width == 0, Scalar, Types::span<Scalar, Width>>;
		constexpr int capacity = 11;
		String element = Types::Helpers::getTypeNameFromTypeId<Scalar>();
		if constexpr (Width > 0)
			element = "span<" + element + ", " + String(Width) + ">";
		String bufferType = dynamicBuffer ? String("dyn<Element>") : "span<Element, " + String(capacity) + ">";
		if (!shouldRunTest(Index::toString() + " " + bufferType + " " + element))
			return;

		String source;
		source << "using Element = " << element << ";\nusing Index = " << Index::toString() << ";\n";
		if constexpr (Width == 0)
			source << "Element sample(" << bufferType << "& buffer, Index& idx) { return buffer[idx]; }";
		else
			source << "void sample(Element& output, " << bufferType << "& buffer, Index& idx) { "
			       << "int channel = 0; for(auto& value: buffer[idx]) output[channel++] = value; }";

		jit::GlobalScope scope;
		scope.addOptimization(jit::OptimizationIds::Inlining);
		jit::Compiler compiler(scope);
		compiler.setUseInterpreter(false);
		Types::SnexObjectDatabase::registerObjects(compiler, 2, {});
		auto object = compiler.compileJitObject(source);
		auto result = compiler.getCompileResult();
		MemoryBlock artifact;
		Runtime runtime;
		if (result.wasOk())
			result = Exporter::write(compiler, object, source, scope.getOptimizationPassList(), {}, 2, artifact);
		if (result.wasOk())
			result = runtime.load(artifact, 2);
		expect(result.wasOk(), result.getErrorMessage());
		if (result.failed())
			return;

		Types::span<Element, capacity> storage;
		for (int i = 0; i < capacity; ++i)
		{
			if constexpr (Width == 0)
				storage[i] = Scalar((i * 17) % 43) * Scalar(0.125) - Scalar(2);
			else
				for (int lane = 0; lane < Width; ++lane)
					storage[i][lane] = Scalar((i * 17 + lane * 11) % 43) * Scalar(0.125) - Scalar(2);
		}
		Types::dyn<Element> view(storage.begin(), capacity);
		void* buffer = dynamicBuffer ? static_cast<void*>(&view) : static_cast<void*>(storage.begin());
		const int bound = Index::LogicType::getUpperLimit();
		const int limit = bound == 0 ? capacity : bound;
		auto jitSample = object["sample"];
		auto boundSample = runtime.findFunction("sample");
		for (bool useRuntime : {false, true})
		{
			const bool available = useRuntime ? boundSample != nullptr : jitSample.function != nullptr;
			expect(available);
			if (!available)
				continue;
			int mismatches = 0;
			auto compare = [&](Input input)
			{
				Index native;
				native = input;
				auto expected = native.getFrom(view);
				if constexpr (Width == 0)
				{
					auto actual = useRuntime ? boundSample.call<Scalar>(buffer, &input)
					                         : jitSample.call<Scalar>(buffer, &input);
					if (std::memcmp(&actual, &expected, sizeof(Scalar)) != 0)
						++mismatches;
				}
				else
				{
					struct Output
					{
						uint64 before = 0x12345678;
						Element frame;
						uint64 after = 0x87654321;
					} output;
					if (useRuntime)
						boundSample.call<void>(&output.frame, buffer, &input);
					else
						jitSample.callVoid(&output.frame, buffer, &input);
					if (output.before != 0x12345678 || output.after != 0x87654321 ||
					    std::memcmp(output.frame.begin(), expected.begin(), Width * sizeof(Scalar)) != 0)
						++mismatches;
				}
			};
			for (int i = -512; i <= 512; ++i)
				compare(std::is_integral_v<Input> ? Input(i) : Input(i) / Input(64));
			for (int edge : {-limit, -1, 0, 1, limit - 1, limit, 2 * limit})
			{
				compare(Input(edge));
				if constexpr (std::is_floating_point_v<Input>)
				{
					compare(std::nextafter(Input(edge), Input(-1000)));
					compare(std::nextafter(Input(edge), Input(1000)));
				}
			}
			expectEquals(mismatches, 0, useRuntime ? "SNOB" : "JIT");
		}
	}
};
} // namespace snob
} // namespace snex
