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
namespace mir_runtime
{
using namespace juce;
using namespace hise;

class MathScalarSemanticsTests : public jit::FilterableUnitTest
{
public:
	MathScalarSemanticsTests() : FilterableUnitTest("scalar_math_semantics", "snex_portable") {}

	void runTest() override
	{
		testType<float>("float");
		testType<double>("double");
		testWrap<int>("int");
		testWrap<float>("float");
		testWrap<double>("double");
		testMinMaxRange<int>("int");
		testMinMaxRange<float>("float");
		testMinMaxRange<double>("double");
	}

private:
	template <typename T> void compare(T actual, T expected, const String& context)
	{
		if (std::isnan(expected))
			expect(std::isnan(actual), context + " must propagate NaN");
		else
			expect(actual == expected, context + " numeric result");
		expect(std::signbit(actual) == std::signbit(expected), context + " sign bit");
	}

	/** Setup: Native fallback and high-level min/max/range for every scalar overload.
	 *  Scenario: Test both argument orders, equal values, signed zeros, infinities and NaNs.
	 *  Expected: Exact JUCE comparison/selection semantics in JIT and interpreter modes.
	 */
	template <typename T> void testMinMaxRange(const String& name)
	{
		std::vector<T> values{T(-1), T(0), T(1), std::numeric_limits<T>::lowest(), std::numeric_limits<T>::max()};
		if constexpr (std::is_floating_point<T>::value)
		{
			values.push_back(T(-0.0));
			values.push_back(std::numeric_limits<T>::infinity());
			values.push_back(-std::numeric_limits<T>::infinity());
			values.push_back(std::numeric_limits<T>::quiet_NaN());
			values.push_back(-std::numeric_limits<T>::quiet_NaN());
			values.push_back(std::numeric_limits<T>::denorm_min());
			values.push_back(-std::numeric_limits<T>::denorm_min());
		}
		for (bool interpreter : {false, true})
			for (bool inlining : {false, true})
			{
				if (!shouldRunTest(name + (interpreter ? " interpreter" : " JIT") +
				          (inlining ? " high-level min/max/range" : " native min/max/range fallback")))
					continue;
				jit::GlobalScope scope;

				scope.clearOptimizations();
				if (inlining)
					scope.addOptimization(jit::OptimizationIds::Inlining);
				jit::Compiler compiler(scope);

				compiler.setUseInterpreter(interpreter);
				Types::SnexObjectDatabase::registerObjects(compiler, 2, {});
				auto binaryArgs = "(" + name + " a, " + name + " b)";
				auto source = name + " testMin" + binaryArgs + " { return Math.min(a,b); } " + name + " testMax" +
				              binaryArgs + " { return Math.max(a,b); } " + name + " testRange(" + name + " value) { " +
				              name + " lower = -1; " + name + " upper = 1; return Math.range(value,lower,upper); } " +
				              name + " testZeroRange(" + name + " value, " + name + " lower) { " + name +
				              " upper = 0; return Math.range(value,lower,upper); }";
				auto object = compiler.compileJitObject(source);

				expect(compiler.getCompileResult().wasOk(), compiler.getCompileResult().getErrorMessage());
				if (compiler.getCompileResult().failed())
					continue;
				auto min = object["testMin"], max = object["testMax"], range = object["testRange"],
				     zeroRange = object["testZeroRange"];

				for (T a : values)
				{
					for (T b : values)
					{
						compare(min.template call<T>(a, b), hmath::min(a, b), name + " min");
						compare(max.template call<T>(a, b), hmath::max(a, b), name + " max");
					}

					compare(range.template call<T>(a), hmath::range(a, T(-1), T(1)), name + " range");
					compare(zeroRange.template call<T>(a, T(-0.0)), hmath::range(a, T(-0.0), T(0)),
					        name + " zero range");
				}
			}
	}

	/** Setup: Native fallback and high-level wrap expansion for all scalar overloads.
	 *  Scenario: Compare both JIT and interpreter results against the hmath reference.
	 *  Expected: Signed remainder, zero, nonfinite values and the configured wrap policy agree.
	 */
	template <typename T> void testWrap(const String& name)
	{
		std::vector<T> inputs{T(-1000001), T(-190), T(-151), T(-1), T(0), T(1), T(151), T(1000001)};
		if constexpr (std::is_floating_point<T>::value)
		{
			inputs.push_back(T(-0.0));
			inputs.push_back(T(-0.5));
			inputs.push_back(T(0.5));
			inputs.push_back(std::numeric_limits<T>::infinity());
			inputs.push_back(-std::numeric_limits<T>::infinity());
			inputs.push_back(std::numeric_limits<T>::quiet_NaN());
			inputs.push_back(-std::numeric_limits<T>::quiet_NaN());
		}
		for (bool interpreter : {false, true})
			for (bool inlining : {false, true})
			{
				if (!shouldRunTest(name + (interpreter ? " interpreter" : " JIT") +
				          (inlining ? " high-level wrap" : " native wrap fallback")))
					continue;
				jit::GlobalScope scope;

				scope.clearOptimizations();
				if (inlining)
					scope.addOptimization(jit::OptimizationIds::Inlining);
				jit::Compiler compiler(scope);

				compiler.setUseInterpreter(interpreter);
				Types::SnexObjectDatabase::registerObjects(compiler, 2, {});
				auto object = compiler.compileJitObject(name + " test(" + name + " value, " + name +
				                                        " limit) { return Math.wrap(value, limit); }");
				expect(compiler.getCompileResult().wasOk(), compiler.getCompileResult().getErrorMessage());
				if (compiler.getCompileResult().failed())
					continue;
				auto function = object["test"];
				for (T bound : {T(-190), T(-151), T(-2), T(-1), T(1), T(2), T(127), T(150), T(151), T(190)})
					for (T input : inputs)
					{
						auto expected = hmath::wrap(input, bound);
						auto actual = function.template call<T>(input, bound);
						if constexpr (std::is_floating_point<T>::value)
						{
							// Wrap propagates NaN; payload/sign are not a separate API contract.
							if (std::isnan(expected))
								expect(std::isnan(actual));
							else
								compare(actual, expected, name + " wrap");
						}
						else
							expectEquals(actual, expected, name + " wrap");
					}
			}
	}

	template <typename T> void testType(const String& name)
	{
		/** Setup: Both scalar precisions and the native, JIT and interpreter math paths.
		 *  Scenario: Evaluate signs, zeros, infinities, NaNs, subnormals and finite extremes.
		 *  Expected: sign follows Math.sign and abs follows std::fabs, including sign bits.
		 */
		const bool runNative = shouldRunTest(name + " native sign/abs edge cases");
		const T infinity = std::numeric_limits<T>::infinity();
		const T nan = std::numeric_limits<T>::quiet_NaN();
		const T inputs[] = {T(0),
		                    T(-0.0),
		                    T(1),
		                    T(-1),
		                    T(0.5),
		                    T(-0.5),
		                    infinity,
		                    -infinity,
		                    nan,
		                    -nan,
		                    std::numeric_limits<T>::denorm_min(),
		                    -std::numeric_limits<T>::denorm_min(),
		                    std::numeric_limits<T>::max(),
		                    std::numeric_limits<T>::lowest()};

		if (runNative)
		for (T input : inputs)
		{
			T expectedSign = input > T(0) ? T(1) : input < T(0) ? T(-1) : input;

			compare(hmath::sign(input), expectedSign, name + " native sign");
			compare(hmath::abs(input), std::fabs(input), name + " native abs");
		}

		for (bool interpreter : {false, true})
		{
			if (!shouldRunTest(name + (interpreter ? " interpreter" : " JIT") + " sign/abs edge cases"))
				continue;
			jit::GlobalScope scope;
			jit::Compiler compiler(scope);

			compiler.setUseInterpreter(interpreter);
			Types::SnexObjectDatabase::registerObjects(compiler, 2, {});
			const auto source = name + " testSign(" + name + " input) { return Math.sign(input); } " + name +
			                    " testAbs(" + name + " input) { return Math.abs(input); }";
			auto object = compiler.compileJitObject(source);

			expect(compiler.getCompileResult().wasOk(), compiler.getCompileResult().getErrorMessage());
			if (compiler.getCompileResult().failed())
				continue;
			auto sign = object["testSign"], abs = object["testAbs"];

			for (T input : inputs)
			{
				T expectedSign = input > T(0) ? T(1) : input < T(0) ? T(-1) : input;

				compare(sign.template call<T>(input), expectedSign, name + " sign");
				compare(abs.template call<T>(input), std::fabs(input), name + " abs");
			}
		}
	}
};

} // namespace mir_runtime
} // namespace snex
