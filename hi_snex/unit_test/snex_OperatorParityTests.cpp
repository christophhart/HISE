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
					compile(source, [this, expected](Result result, auto& object)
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
				SNEX_PARITY(1 < x / 8000.0 ? 1 : 0);
				SNEX_PARITY(x > 0.0 ? 0.5 : 1);
				SNEX_PARITY(x < 0.0 ? 1 : 0.5);
				SNEX_PARITY(+(x < 0.0));
				SNEX_PARITY((true ? 1 : 0.5) / 2);
				SNEX_PARITY((false ? 0.5 : 1) / 2);
				SNEX_PARITY(x / 3.0);
				SNEX_PARITY((float)x / 3.0f);
				SNEX_PARITY(x / 3.0f);
				SNEX_PARITY(16777216.0f == 16777217 ? 1 : 0);
#undef SNEX_PARITY

				for (String expr : { "x < 1", "!x", "x && 2", "true", "x ? false : x == 0" })
				{
					if (!shouldRunTest("boolean deduction " + expr + " " + mode))
						continue;

					String body = " b = " + expr + "; b = 2; return b; }";
					compile("int test(int x) { auto" + body, [&](Result result, auto&)
					{
						expect(result.failed() && result.getErrorMessage().contains("explicit int"),
						       result.getErrorMessage());
					});
					compile("int test(int x) { int" + body, [&](Result result, auto& object)
					{
						expect(result.wasOk(), result.getErrorMessage());
						if (result.wasOk())
							expectEquals(object["test"].template call<int>(0), 2);
					});
				}

				auto statement = [&](String body, double expected)
				{
					if (!shouldRunTest(body + " " + mode))
						return;
					compile("double test(int x) { " + body + " }", [this, expected](Result result, auto& object)
					{
						expect(result.wasOk(), result.getErrorMessage());
						if (result.wasOk())
							expectEquals(object["test"].template call<double>(3), expected);
					});
				};

				statement("float a = 1.5f; return ++a;", 2.5);
				statement("double a = 1.5; double b = a--; return a + b;", 2.0);
				statement("x += x++; return x;", 7);
				statement("return !0.5;", 0);
				statement("return 0.5 && x;", 1);
				statement("return x || x++;", 1);
				statement("int a = x || x++; return x + a;", 4);
				statement("int a = !x && x++; return x + a;", 3);
				statement("if (x / 6.0) return 1; return 0;", 1);
				statement("x *= 0.5; return x;", int(3 * 0.5));
				statement("x /= 1.5f; return x;", int(3 / 1.5f));
				statement("float a = 1.0f; a -= 0.999999999; return a;", float(1.0f - 0.999999999));
				statement("span<float, 4> a = { 1.0f }; a *= 0.5f; return a[0];", 0.5);

				auto reject = [&](String body, String diagnostic)
				{
					if (!shouldRunTest(body + " " + mode))
						return;
					compile("int test(int x) { " + body + " }", [&](Result result, auto&)
					{
						expect(result.failed() && result.getErrorMessage().contains(diagnostic),
						       result.getErrorMessage());
					});
				};

				reject("span<float, 4> a = { 1.0f }; a *= 0.5; return x;", "span element type");
				reject("x %= 1.5; return x;", "integer operands");
				reject("return x % 1.5;", "integer operands");
				reject("return 5 % 1.5;", "integer operands");
				statement("static const double a = 1 / 2.0; return a;", 0.5);

				if (shouldRunTest("argument conversion " + mode))
				{
					compile("double combine(double a, int b) { return a + b; }\n"
					        "double test(int x) { return combine(x, 2.75); }", [&](Result result, auto& object)
					{
						expect(result.wasOk(), result.getErrorMessage());
						if (result.wasOk())
							expectEquals(object["test"].template call<double>(3), 5.0);
					});
				}

				if (shouldRunTest("ambiguous conversion " + mode))
				{
					compile("int pick(float a) { return 1; } int pick(double a) { return 2; }\n"
					        "int test(int x) { return pick(x); }", [&](Result result, auto&)
					{
						expect(result.failed() && result.getErrorMessage().contains("Ambiguous"),
						       result.getErrorMessage());
					});
				}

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
