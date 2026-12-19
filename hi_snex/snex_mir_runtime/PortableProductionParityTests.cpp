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

class PortableProductionParityTests : public jit::FilterableUnitTest
{
public:
	PortableProductionParityTests() : FilterableUnitTest("portable_production_parity", "snex_portable") {}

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
			if (!shouldRunTest(source))
				continue;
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
				StringArray includes;
				for (auto* library : libraries)
					includes.add(library->getFactoryId().toString());
				const auto passes = scope.getOptimizationPassList();
				auto result = PortableMirExporter::write(compiler, object, source, passes, includes, 2, artifact);
				expect(result.wasOk(), result.getErrorMessage());
				if (result.failed())
					continue;
				// Repeated source exports must be deterministic.
				MemoryBlock again;
				result = PortableMirExporter::write(compiler, object, source, passes, includes, 2, again);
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

		/** Setup: One callback-bearing program and two independent live callback receivers.
		 *  Scenario: Export a symbolic binding, reject missing bindings, then link each instance.
		 *  Expected: The same artifact calls the correct receiver without exporting its address.
		 */
		if (shouldRunTest("Instance-owned callback bindings"))
		{
			const String source = "int test(int x) { return Host.calc(x); }";
			MemoryBlock artifact;
			SnexCallableObjectBase::RuntimeCallable callback;
			callback.classId = "Host";
			callback.methodName = "calc";
			callback.callback.fillSignature(Callable::Signature().withReturnType(Types::ID::Integer)
			                                             .withArgument(Types::ID::Integer));
			callback.callback.callback = [](const var::NativeFunctionArgs& args) -> var
			{
				return (int)args.arguments[0] + 10;
			};
			SnexCallableObjectBase::RuntimeCallableList callables{callback};
			{
				jit::GlobalScope scope;
				auto classes = scope.addRuntimeCallables(callables);
				jit::Compiler compiler(scope);
				compiler.setUseInterpreter(false);
				auto object = compiler.compileJitObject(source);
				expect(compiler.getCompileResult().wasOk(), compiler.getCompileResult().getErrorMessage());
				if (compiler.getCompileResult().wasOk())
				{
					auto result = PortableMirExporter::write(compiler, object, source,
					                                         scope.getOptimizationPassList(), {}, 2, artifact, callables);
					expect(result.wasOk(), result.getErrorMessage());
				}
			}
			if (artifact.getSize() != 0)
			{
				PortableMirRuntime first, second;
				expect(first.load(artifact, 2).failed());
				auto mismatched = callables;
				mismatched[0].callback = Callable();
				mismatched[0].callback.fillSignature(Callable::Signature().withReturnType(Types::ID::Float)
				                                                     .withArgument(Types::ID::Integer));
				expect(first.load(artifact, 2, mismatched).failed());
				auto duplicates = callables;
				duplicates.push_back(callables[0]);
				expect(first.load(artifact, 2, duplicates).failed());
				auto result = first.load(artifact, 2, callables);
				expect(result.wasOk(), result.getErrorMessage());
				auto secondCallables = callables;
				secondCallables[0].callback.callback = [](const var::NativeFunctionArgs& args) -> var
				{
					return (int)args.arguments[0] + 20;
				};
				result = second.load(artifact, 2, secondCallables);
				expect(result.wasOk(), result.getErrorMessage());
				callables.clear();
				secondCallables.clear();
				if (result.wasOk())
				{
					auto f1 = reinterpret_cast<int (*)(int)>(first.findFunction("test"));
					auto f2 = reinterpret_cast<int (*)(int)>(second.findFunction("test"));
					expect(f1 != nullptr && f2 != nullptr);
					if (f1 != nullptr && f2 != nullptr)
					{
						expectEquals(f1(3), 13);
						expectEquals(f2(3), 23);
					}
				}
			}
		}

		/** Setup: Two runtime callbacks whose names share a prefix.
		 *  Scenario: Export a program that calls both callbacks and load the artifact.
		 *  Expected: Each referenced call binds to its exact descriptor.
		 */
		if (shouldRunTest("Callback names with shared prefixes"))
		{
			const String source = "int test(int x) { Console.expect(x); Console.expectEquals(x); return x; }";
			SnexCallableObjectBase::RuntimeCallableList callables;
			for (const auto& name : { "expect", "expectEquals" })
			{
				SnexCallableObjectBase::RuntimeCallable callback;
				callback.classId = "Console";
				callback.methodName = name;
				callback.callback.fillSignature(Callable::Signature().withReturnType(Types::ID::Void)
				                                               .withArgument(Types::ID::Integer));
				callback.callback.callback = [](const var::NativeFunctionArgs&) -> var { return {}; };
				callables.push_back(callback);
			}
			jit::GlobalScope scope;
			auto classes = scope.addRuntimeCallables(callables);
			jit::Compiler compiler(scope);
			compiler.setUseInterpreter(false);
			auto object = compiler.compileJitObject(source);
			expect(compiler.getCompileResult().wasOk(), compiler.getCompileResult().getErrorMessage());
			if (compiler.getCompileResult().wasOk())
			{
				MemoryBlock artifact;
				auto result = PortableMirExporter::write(compiler, object, source,
				                                         scope.getOptimizationPassList(), {}, 2, artifact, callables);
				expect(result.wasOk(), result.getErrorMessage());
				if (result.wasOk())
				{
					PortableMirRuntime runtime;
					result = runtime.load(artifact, 2, callables);
					expect(result.wasOk(), result.getErrorMessage());
				}
			}
		}

		/** Setup: Resolved node entry points with reference and instantiated complex arguments.
		 *  Scenario: Export, reload and inspect their MIR and native invocation signatures.
		 *  Expected: Typed pointer ABIs remain distinct from the internal MIR register signature.
		 */
		if (shouldRunTest("Typed native entry point signatures"))
		{
			const String source = "void prepare(PrepareSpecs ps) {} "
			                      "int handleModulation(double& e) { return 1; } "
			                      "void process(ProcessData<1>& pd) {} "
			                      "void process(ProcessData<2>& pd) {} "
			                      "void process(ProcessDataDyn& pd) {}";
			jit::GlobalScope scope;
			jit::Compiler compiler(scope);
			compiler.setUseInterpreter(false);
			auto libraries = Types::SnexObjectDatabase::parseIncludes(compiler, 2, source, true);
			Types::SnexObjectDatabase::registerObjects(compiler, 2, libraries);
			auto object = compiler.compileJitObject(source);
			expect(compiler.getCompileResult().wasOk(), compiler.getCompileResult().getErrorMessage());
			if (compiler.getCompileResult().wasOk())
			{
				MemoryBlock artifact;
				auto result = PortableMirExporter::write(compiler, object, source,
				                                         scope.getOptimizationPassList(), {}, 2, artifact);
				expect(result.wasOk(), result.getErrorMessage());
				if (result.wasOk())
				{
					PortableMirRuntime runtime;
					result = runtime.load(artifact, 2);
					expect(result.wasOk(), result.getErrorMessage());
					if (result.wasOk())
					{
						int matched = 0;
						StringArray processAbis;
						for (const auto& function : runtime.getMetadata()->functions)
						{
							if (function.id == "prepare")
							{
								++matched;
								expectEquals(function.abiSignature, String("void(PrepareSpecs*)"));
								expectEquals(function.mirSignature, String("void(p)"));
							}
							if (function.mirName.startsWith("process_"))
							{
								expectEquals(function.id, String("process"));
								++matched;
								processAbis.add(function.abiSignature);
								expectEquals(function.mirSignature, String("void(p)"));
							}
							if (function.id == "handleModulation")
							{
								++matched;
								expectEquals(function.abiSignature, String("int(double*)"));
								expectEquals(function.mirSignature, String("i64(i64)"));
							}
						}
						expectEquals(matched, 5);
						expect(processAbis.contains("void(ProcessData<1>*)"));
						expect(processAbis.contains("void(ProcessData<2>*)"));
						expect(processAbis.contains("void(ProcessDataDyn*)"));
					}
				}
			}
		}

		/** Setup: Adjacent void debug runtime calls with argument side effects.
		 *  Scenario: Compile with and without NoDebugCalls and load with both runtime settings.
		 *  Expected: Either gate removes both calls and their argument evaluations.
		 */
		if (shouldRunTest("Debug runtime callable gates"))
		{
			const String source = "int counter = 0; int test(int x) { Debug.inspect(++counter, x, x); "
			                      "Debug.inspect(x, x, ++counter); return counter; }";
			SnexCallableObjectBase::RuntimeCallable debug;
			debug.classId = "Debug";
			debug.methodName = "inspect";
			debug.isDebugCall = true;
			debug.realtimeSafe = false;
			debug.callback.fillSignature(Callable::Signature().withReturnType(Types::ID::Void)
			                                               .withArgument(Types::ID::Integer)
			                                               .withArgument(Types::ID::Integer)
			                                               .withArgument(Types::ID::Integer));
			int numDebugCalls = 0;
			debug.callback.callback = [&numDebugCalls](const var::NativeFunctionArgs&) -> var
			{
				++numDebugCalls;
				return {};
			};
			SnexCallableObjectBase::RuntimeCallableList callables{debug};
			{
				auto invalid = debug;
				invalid.callback.fillSignature(Callable::Signature().withReturnType(Types::ID::Integer)
				                                             .withArgument(Types::ID::Integer));
				jit::GlobalScope scope;
				bool rejected = false;
				try
				{
					scope.addRuntimeCallables({invalid});
				}
				catch (const String&)
				{
					rejected = true;
				}
				expect(rejected, "non-void debug callable must be rejected");
			}
			auto exportArtifact = [&](bool stripAtCompileTime)
			{
				MemoryBlock artifact;
				jit::GlobalScope scope;
				if (stripAtCompileTime)
					scope.addOptimization(jit::OptimizationIds::NoDebugCalls);
				auto classes = scope.addRuntimeCallables(callables);
				jit::Compiler compiler(scope);
				compiler.setUseInterpreter(false);
				auto object = compiler.compileJitObject(source);
				expect(compiler.getCompileResult().wasOk(), compiler.getCompileResult().getErrorMessage());
				if (compiler.getCompileResult().wasOk())
				{
					auto result = PortableMirExporter::write(compiler, object, source,
					                                         scope.getOptimizationPassList(), {}, 2, artifact, callables);
					expect(result.wasOk(), result.getErrorMessage());
				}
				return artifact;
			};

			auto artifact = exportArtifact(false);
			if (artifact.getSize() != 0)
			{
				PortableMirRuntime enabled, disabled;
				disabled.setEnableDebugCalls(false);
				expect(disabled.load(artifact, 2).failed(), "debug callback list is required");
				auto mismatched = callables;
				mismatched[0].callback = Callable();
				mismatched[0].callback.fillSignature(Callable::Signature().withReturnType(Types::ID::Void)
				                                                      .withArgument(Types::ID::Float));
				expect(disabled.load(artifact, 2, mismatched).failed(), "debug signature must match");
				auto result = enabled.load(artifact, 2, callables);
				expect(result.wasOk(), result.getErrorMessage());
				result = disabled.load(artifact, 2, callables);
				expect(result.wasOk(), result.getErrorMessage());
				if (auto f = reinterpret_cast<int (*)(int)>(enabled.findFunction("test")))
					expectEquals(f(2), 2);
				else expect(false, "enabled function missing");
				if (auto f = reinterpret_cast<int (*)(int)>(disabled.findFunction("test")))
					expectEquals(f(2), 0);
				else expect(false, "disabled function missing");
				expectEquals(numDebugCalls, 2);
			}

			auto strippedArtifact = exportArtifact(true);
			if (strippedArtifact.getSize() != 0)
			{
				PortableMirRuntime runtime;
				auto result = runtime.load(strippedArtifact, 2);
				expect(result.wasOk(), result.getErrorMessage());
				if (auto f = reinterpret_cast<int (*)(int)>(runtime.findFunction("test")))
					expectEquals(f(2), 0);
				else expect(false, "compiler-stripped function missing");
			}
		}

		/** Setup: Separate and combined root overloads using the same complex types.
		 *  Scenario: Compile them in different orders and rename source parameter variables.
		 *  Expected: MIR labels depend on types alone and typed lookup finds every overload.
		 */
		if (shouldRunTest("Root complex overload labels are independent of declaration order"))
		{
			auto compileLabels = [&](const String& source)
			{
				std::map<String, String> labels;
				jit::GlobalScope scope;
				jit::Compiler compiler(scope);
				compiler.setUseInterpreter(false);
			auto libraries = Types::SnexObjectDatabase::parseIncludes(compiler, 2, source, true);
				Types::SnexObjectDatabase::registerObjects(compiler, 2, libraries);
				auto object = compiler.compileJitObject(source);
				expect(compiler.getCompileResult().wasOk(), compiler.getCompileResult().getErrorMessage());
				if (compiler.getCompileResult().failed())
					return labels;

				MemoryBlock artifact;
				auto result = PortableMirExporter::write(compiler, object, source,
				                                         scope.getOptimizationPassList(), {}, 2, artifact);
				expect(result.wasOk(), result.getErrorMessage());
				if (result.failed())
					return labels;

				PortableMirRuntime runtime;
				result = runtime.load(artifact, 2);
				expect(result.wasOk(), result.getErrorMessage());
				if (result.wasOk())
					for (const auto& function : runtime.getMetadata()->functions)
						if (function.id == "process")
						{
							labels.emplace(function.abiSignature, function.mirName);
							expect(runtime.findFunction("process", function.abiSignature) != nullptr);
						}

				return labels;
			};

			const auto mono = compileLabels("void process(ProcessData<1>& pd) {}");
			const auto stereo = compileLabels("void process(ProcessData<2>& data) {}");
			const auto dynamic = compileLabels("void process(ProcessDataDyn& pd) {}");
			const auto combined = compileLabels("void process(ProcessDataDyn& data) {} "
			                                   "void process(ProcessData<2>& pd) {} "
			                                   "void process(ProcessData<1>& mono) {}");
			expectEquals((int)combined.size(), 3);
			for (const auto& single : {mono, stereo, dynamic})
				for (const auto& entry : single)
				{
					auto found = combined.find(entry.first);
					expect(found != combined.end());
					if (found != combined.end())
						expectEquals(found->second, entry.second);
				}
		}

		/** Setup: A real compiler snapshot containing a root object and memory references.
		 *  Scenario: Forge an explicit offset beyond the root allocation, without executing it.
		 *  Expected: The starting-address guard rejects it; no access-width proof is claimed.
		 */
		if (shouldRunTest("Explicit address starts are checked without executing malformed input"))
		{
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
	}
};
} // namespace mir_runtime
} // namespace snex
