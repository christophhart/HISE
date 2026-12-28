namespace snex
{
namespace jit
{
struct OperatorParityTests : public FilterableUnitTest
{
	OperatorParityTests() : FilterableUnitTest("operator_parity", "snex") {}

	/** Setup: Compile identical probes with both backends and with no or all optimization passes.
	 *  Scenario: Compare a numeric expression and the type deduced for a mutable local against C++17.
	 *  Expected: Exact results for representable inputs, including the independent type witness.
	 */
	void runTest() override
	{
		for (bool interpret : { true, false })
		{
			for (bool optimized : { false, true })
			{
				mode = String(interpret ? "interpreter" : "JIT") + (optimized ? " O3" : " O0");
				GlobalScope scope;
				if (optimized)
					for (auto pass : OptimizationIds::Helpers::getAllIds())
						scope.addOptimization(pass);

				auto compile = [&](const String& source, auto check)
				{
					Compiler compiler(scope);
					compiler.setUseInterpreter(interpret);
					auto object = compiler.compileJitObject(source);
					check(compiler.getCompileResult(), object);
				};

				auto numeric = [&](const String& expression, auto expected)
				{
					if (!shouldRunTest(expression + " " + mode))
						return;

					String source;
					source << "double value(double x) { return " << expression << "; }\n"
					       << "double witness(double x) { auto a = " << expression
					       << "; a = 16777217.75; return a; }";
					compile(source, [&](Result result, auto& object)
					{
						expect(result.wasOk(), result.getErrorMessage());
						if (result.failed())
							return;

						// Conversion produces 16777217 (int), 16777218 (float), or the original double.
						auto witness = static_cast<decltype(expected)>(16777217.75);
						expectEquals(object["value"].template call<double>(10000.0), double(expected));
						expectEquals(object["witness"].template call<double>(10000.0), double(witness));
					});
				};

				const double x = 10000.0;
#define SNEX_PARITY(expr) numeric(#expr, (expr))
				SNEX_PARITY(x / 20000.0);
				SNEX_PARITY(x / 20000);
				SNEX_PARITY(5000 / x);
				SNEX_PARITY((float)x / 20000);
				SNEX_PARITY(5000 / (float)x);
				SNEX_PARITY(x + 0.125f);
				SNEX_PARITY(0.125f + x);
				SNEX_PARITY(1 / 2 * 3.0);
				SNEX_PARITY(1 * 3.0 / 2);
				SNEX_PARITY(1 / 2.0);
				SNEX_PARITY(10000.0 / 20000);
				SNEX_PARITY(0.5 + 1);
				SNEX_PARITY(1 + 0.5);
				SNEX_PARITY(16777217 - 16777216.0f);
				SNEX_PARITY(-(x / 20000));
				SNEX_PARITY(1 / 2);
				SNEX_PARITY(1.0f / 2.0f);
				SNEX_PARITY(2 + 3 * 4);
				SNEX_PARITY((2 + 3) * 4);
				SNEX_PARITY(10 - 3 - 2);
				SNEX_PARITY(12 / 3 * 2);
				SNEX_PARITY(17 % 5 * 3);
				SNEX_PARITY(-x * 2.0 + 1.0);
				SNEX_PARITY((int)x / 3 + 1);
				SNEX_PARITY(x > 0.0 ? 2 : 1 ? 3 : 4);
				SNEX_PARITY(x > 0.0 || x < 0.0 && x == 0.0 ? 1 : 2);
				SNEX_PARITY(2 == 3 < 4 ? 1 : 2);
#undef SNEX_PARITY

				if (shouldRunTest("const assignment " + mode))
				{
					compile("int test(int x) { const int a = x; a = 2; return a; }", [&](Result result, auto&)
					{
						expect(result.wasOk() == std::is_assignable_v<const int&, int>);
						if (result.failed())
							expect(result.getErrorMessage().containsIgnoreCase("const"), result.getErrorMessage());
					});
				}
			}
		}
	}

	String mode;
};
}
}
