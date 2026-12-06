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

class PortableProductionParityTests : public UnitTest
{
public:
	PortableProductionParityTests() : UnitTest("Production portable SNEX parity", "snex") {}

	void runTest() override
	{
		/** Setup: Programs using ordinary shared-lowerer features, not a portable subset.
		 *  Scenario: Export, destroy the compiler, execute repeatedly in independent runtimes and reload.
		 *  Expected: Initializers, references, constructors/destructors and state match ordinary MIR.
		 */
		const String sources[] = {
		    "span<double,4> a = {(double)1,(double)2,(double)3,(double)4}; "
		    "int test(int x) { return (int)a[x % 4]; }",
		    "int inc(int& x) { return ++x; } int test(int x) { int value = x; inc(value); return value; }",
		    "int count = 0; struct S { int v = 2; S(int x) { v = x; count++; } "
		    "~S() { count += v; } }; int test(int x) { { S s(x); } return count; }",
		    "int count = 0; struct Empty { ~Empty() { count++; } }; "
		    "int test(int x) { { Empty a; Empty b; } return count + x; }",
		    "span<int,1024> a = {7}; int test(int x) { a[1023] += x; return a[1023]; }",
		    "span<int,4> a = {1,2,3,4}; dyn<int> d; int test(int x) { d.referTo(a,4,0); "
		    "index::wrapped<0,false> i(x); return d[i]; }",
		    "span<float,4> a = {1.f,2.f,3.f,4.f}; int test(int x) { "
		    "index::wrapped<4,false> i(x); return (int)a[i]; }",
		    "#include <core>\ncore::peak first; core::gain<1> second; int count = 0; "
		    "int test(int x) { first.reset(); second.reset(); count += x; return count; }"};

		for (const auto& source : sources)
		{
			beginTest(source);
			MemoryBlock artifact;
			Array<int> expected;
			const int inputs[] = {1, 3, 5, 2};
			{
				jit::GlobalScope scope;

				scope.addOptimization(jit::OptimizationIds::Inlining);
				jit::Compiler compiler(scope);

				compiler.setUseInterpreter(false);
				auto libraries = Types::SnexObjectDatabase::parseIncludes(compiler, 2, source, false);

				Types::SnexObjectDatabase::registerObjects(compiler, 2, libraries);
				auto object = compiler.compileJitObject(source);

				expect(compiler.getCompileResult().wasOk(), compiler.getCompileResult().getErrorMessage());
				if (compiler.getCompileResult().failed())
					continue;
				auto result = PortableMirExporter::write(compiler, object, source, scope.getOptimizationPassList(), {},
				                                         2, artifact);
				expect(result.wasOk(), result.getErrorMessage());
				if (result.failed())
					continue;
				// Repeated AST snapshots must not lose already-folded initializer values.
				MemoryBlock again;
				result =
				    PortableMirExporter::write(compiler, object, source, scope.getOptimizationPassList(), {}, 2, again);
				expect(result.wasOk(), result.getErrorMessage());
				expect(again == artifact);
				for (int input : inputs)
					expected.add(object["test"].call<int>(input));
			}
			if (expected.size() != (int)std::size(inputs))
				continue;
			PortableMirRuntime first, second;

			for (auto* runtime : {&first, &second})
			{
				auto result = runtime->load(artifact, 2);

				expect(result.wasOk(), result.getErrorMessage());
				if (result.failed())
					continue;
				auto function = reinterpret_cast<int (*)(int)>(runtime->findFunction("test"));

				expect(function != nullptr);
				if (function == nullptr)
					continue;
				for (int i = 0; i < expected.size(); ++i)
					expectEquals(function(inputs[i]), expected[i]);
			}

			auto result = first.load(artifact, 2);

			expect(result.wasOk(), result.getErrorMessage());
			if (result.failed())
				continue;
			auto function = reinterpret_cast<int (*)(int)>(first.findFunction("test"));

			expect(function != nullptr);
			if (function != nullptr)
				expectEquals(function(inputs[0]), expected[0]);
		}

		/** Setup: A real compiler snapshot containing a root object and memory references.
		 *  Scenario: Forge an explicit offset beyond the root allocation, without executing it.
		 *  Expected: The starting-address guard rejects it; no access-width proof is claimed.
		 */
		beginTest("Explicit address starts are checked without executing malformed input");
		mir::LoweringInput input;
		input.ast = ValueTree("SyntaxTree");
		ValueTree declaration("ComplexTypeDefinition"), address("MemoryReference"), variable("VariableReference");

		declaration.setProperty("Ids", "data,", nullptr);
		declaration.setProperty("Type", "data", nullptr);
		declaration.setProperty("NumBytes", 16, nullptr);
		input.ast.addChild(declaration, -1, nullptr);
		mir::LoweringTypeUse type;
		type.type = mir::LoweringType(Types::ID::Pointer);
		type.symbolId = NamespacedIdentifier("data");
		input.types.emplace("data", type);
		variable.setProperty("Symbol", "data", nullptr);
		address.setProperty("Offset", 16, nullptr);
		address.addChild(variable, -1, nullptr);
		input.ast.addChild(address, -1, nullptr);
		PortableMirArtifact::Metadata metadata;
		String text;
		auto result = PortableAst::lower(input, metadata, text);

		expect(result.failed() && result.getErrorMessage().contains("outside JIT allocation"));
	}
};

static PortableProductionParityTests portableProductionParityTests;
} // namespace mir_runtime
} // namespace snex
