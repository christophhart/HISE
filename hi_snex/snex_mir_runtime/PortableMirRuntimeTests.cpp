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

class PortableMirRuntimeTests : public jit::FilterableUnitTest
{
public:
	PortableMirRuntimeTests() : FilterableUnitTest("snob_execution", "snex_portable") {}

	void runTest() override
	{
		/** Setup: Compile a callback-free SNEX function through the existing MIR backend.
		 *  Scenario: Export to SNOB, deserialize and link into an independent MIR context.
		 *  Expected: Replayed code produces the same result and rejects incompatible capacity.
		 */
		auto makeArtifact = [&](MemoryBlock& artifact)
		{
		jit::GlobalScope scope;
		jit::Compiler compiler(scope);

		compiler.setUseInterpreter(false);
		const String source = "int test(int x) { return x * 2 + 1; }";
		auto libraries = Types::SnexObjectDatabase::parseIncludes(compiler, 2, source, false);

		Types::SnexObjectDatabase::registerObjects(compiler, 2, libraries);
		auto compiled = compiler.compileJitObject(source);

		expect(compiler.getCompileResult().wasOk(), compiler.getCompileResult().getErrorMessage());
		if (compiler.getCompileResult().failed())
			return false;

		auto result =
		    PortableMirExporter::write(compiler, compiled, source, scope.getOptimizationPassList(), {}, 2, artifact);
		expect(result.wasOk(), result.getErrorMessage());
		return result.wasOk();
		};

		if (shouldRunTest("Source export, load, and execution"))
		{
		MemoryBlock artifact;
		if (!makeArtifact(artifact))
			return;
		PortableMirRuntime runtime;
		auto result = runtime.load(artifact, 2);
		expect(result.wasOk(), result.getErrorMessage());
		if (result.failed())
			return;
		auto function = reinterpret_cast<int (*)(int)>(runtime.findFunction("test"));

		expect(function != nullptr);
		if (function != nullptr)
			expectEquals(function(12), 25);

		PortableMirRuntime secondRuntime;
		result = secondRuntime.load(artifact, 2);
		expect(result.wasOk(), result.getErrorMessage());
		auto secondFunction = reinterpret_cast<int (*)(int)>(secondRuntime.findFunction("test"));

		expect(secondFunction != nullptr);
		if (secondFunction != nullptr)
			expectEquals(secondFunction(9), 19);
		}

		/** Setup: Export scalar state plus a JIT-owned native peak object.
		 *  Scenario: Load in two runtimes, replace one repeatedly, and attempt a corrupt reload.
		 *  Expected: Globals/native lifetimes are independent and failed reloads preserve live code.
		 */
		if (shouldRunTest("Portable native ownership and reinitialization"))
		{
		jit::GlobalScope ownedScope;
		jit::Compiler ownedCompiler(ownedScope);

		ownedCompiler.setUseInterpreter(false);
		const String ownedSource = "#include <core>\ncore::peak peak; int state = 0; "
		                           "int test(int x) { peak.reset(); state += x; return state; }";
		auto ownedLibraries = Types::SnexObjectDatabase::parseIncludes(ownedCompiler, 2, ownedSource, false);

		Types::SnexObjectDatabase::registerObjects(ownedCompiler, 2, ownedLibraries);
		auto ownedObject = ownedCompiler.compileJitObject(ownedSource);

		expect(ownedCompiler.getCompileResult().wasOk(), ownedCompiler.getCompileResult().getErrorMessage());
		if (ownedCompiler.getCompileResult().failed())
			return;
		MemoryBlock ownedArtifact;
		auto result = PortableMirExporter::write(ownedCompiler, ownedObject, ownedSource, {}, {"core"}, 2, ownedArtifact);
		expect(result.wasOk(), result.getErrorMessage());
		if (result.failed())
			return;
		expect(PortableMirRuntime::validate(ownedArtifact, 2).wasOk());
		expect(PortableMirRuntime::validate(ownedArtifact, 1).failed());
		PortableMirRuntime firstOwnedRuntime, secondOwnedRuntime;
		result = secondOwnedRuntime.load(ownedArtifact, 2);
		expect(result.wasOk(), result.getErrorMessage());
		if (result.failed())
			return;
		auto secondOwnedFunction = reinterpret_cast<int (*)(int)>(secondOwnedRuntime.findFunction("test"));

		expect(secondOwnedFunction != nullptr);
		if (secondOwnedFunction == nullptr)
			return;
		expectEquals(secondOwnedFunction(7), 7);

		for (int iteration = 0; iteration < 3; ++iteration)
		{
			result = firstOwnedRuntime.load(ownedArtifact, 2);
			expect(result.wasOk(), result.getErrorMessage());
			if (result.failed())
				return;
			auto firstOwnedFunction = reinterpret_cast<int (*)(int)>(firstOwnedRuntime.findFunction("test"));

			expect(firstOwnedFunction != nullptr);
			if (firstOwnedFunction == nullptr)
				return;
			expectEquals(firstOwnedFunction(3), 3);
			expectEquals(firstOwnedFunction(2), 5);
			MemoryBlock damagedArtifact(ownedArtifact);

			static_cast<uint8*>(damagedArtifact.getData())[damagedArtifact.getSize() - 1] ^= 1;
			expect(firstOwnedRuntime.load(damagedArtifact, 2).failed());
			expect(firstOwnedRuntime.findFunction("test") == reinterpret_cast<void*>(firstOwnedFunction));
			expectEquals(firstOwnedFunction(1), 6);
			expectEquals(secondOwnedFunction(1), 8 + iteration);
		}
		}

		/** Setup: Two instance-owned import tables provide different addresses for one label.
		 *  Scenario: Nest resolver scopes, throw from resolution, and resolve on parallel threads.
		 *  Expected: Inner scopes restore the outer table and threads never share active tables.
		 */
		if (shouldRunTest("Nested and concurrent instance import resolution"))
		{
		int firstAddress = 1, secondAddress = 2;
		std::map<String, void*> firstImports{{"test", &firstAddress}};
		std::map<String, void*> secondImports{{"test", &secondAddress}};
		{
			mir::ScopedMirImportResolver outer(firstImports);
			try
			{
				mir::ScopedMirImportResolver inner(secondImports);

				expect(mir::ScopedMirImportResolver::resolve("test") == &secondAddress);
				mir::ScopedMirImportResolver::resolve("missing");
				expect(false, "Missing import must throw");
			}
			catch (const String&)
			{
			}
			expect(mir::ScopedMirImportResolver::resolve("test") == &firstAddress);
		}
		std::atomic<int> resolverFailures{0};
		auto resolveRepeatedly = [&](const std::map<String, void*>& imports, void* expected)
		{
			mir::ScopedMirImportResolver resolver(imports);
			for (int i = 0; i < 1000; ++i)
				if (mir::ScopedMirImportResolver::resolve("test") != expected)
					++resolverFailures;
		};
		std::thread firstThread(
		    [&]
		    {
			    resolveRepeatedly(firstImports, &firstAddress);
		    });
		std::thread secondThread(
		    [&]
		    {
			    resolveRepeatedly(secondImports, &secondAddress);
		    });
		firstThread.join();
		secondThread.join();
		expectEquals(resolverFailures.load(), 0);

		MemoryBlock artifact;
		if (!makeArtifact(artifact))
			return;
		PortableMirRuntime runtime, secondRuntime;
		auto result = runtime.load(artifact, 2);
		expect(result.wasOk(), result.getErrorMessage());
		if (result.failed())
			return;
		result = secondRuntime.load(artifact, 2);
		expect(result.wasOk(), result.getErrorMessage());
		if (result.failed())
			return;
		auto function = reinterpret_cast<int (*)(int)>(runtime.findFunction("test"));
		auto secondFunction = reinterpret_cast<int (*)(int)>(secondRuntime.findFunction("test"));
		expect(function != nullptr && secondFunction != nullptr);
		if (function == nullptr || secondFunction == nullptr)
			return;
		PortableMirArtifact::Metadata header;
		MemoryBlock payload, damagedArtifact;
		result = PortableMirArtifact::read(artifact, header, payload);
		expect(result.wasOk(), result.getErrorMessage());
		if (result.failed())
			return;
		/** Setup: Two numeric definitions and a portable program.
		 *  Scenario: Inspect the prefix, then damage the payload and inspect again.
		 *  Expected: Inspection never consumes the payload. Only the full read checks its digest.
		 */
		{
			auto variant = header;
			variant.preprocessors = new DynamicObject();
			variant.preprocessors.getDynamicObject()->setProperty("QUALITY", 2);
			variant.preprocessors.getDynamicObject()->setProperty("GAIN", 0.25);
			MemoryBlock bytes;
			if (auto written = PortableMirArtifact::write(variant, payload, bytes); written.failed())
			{
				expect(false, written.getErrorMessage());
				return;
			}
			MemoryInputStream stream(bytes, false);
			expect(PortableMirArtifact::matchesPreprocessor(stream, "QUALITY", 2));
			MemoryOutputStream definitions;
			variant.preprocessors.writeToStream(definitions);
			expectEquals(stream.getPosition(), (int64)(52 + definitions.getDataSize()));
			expect(!PortableMirArtifact::matchesPreprocessor(bytes, "MISSING", 0));
			expect(!PortableMirArtifact::matchesPreprocessor(bytes, "QUALITY", 1));
			static_cast<uint8_t*>(bytes.getData())[bytes.getSize() - 1] ^= 1;
			expect(PortableMirArtifact::matchesPreprocessor(bytes, "GAIN", 0.25));
			PortableMirArtifact::Metadata decoded;
			MemoryBlock program;
			expect(PortableMirArtifact::read(bytes, decoded, program).failed());
			static_cast<uint8_t*>(bytes.getData())[52] = 0xff;
			expect(PortableMirArtifact::getPreprocessors(bytes).isVoid());
			bytes.setSize(10);
			expect(PortableMirArtifact::getPreprocessors(bytes).isVoid());
		}
		auto truncated = payload;
		truncated.setSize(truncated.getSize() / 2);
		expect(PortableMirArtifact::write(header, truncated, damagedArtifact).wasOk());
		expect(secondRuntime.load(damagedArtifact, 2).failed());
		header.functions.push_back({ "missing", {}, "int()", {} });
		expect(PortableMirArtifact::write(header, payload, damagedArtifact).wasOk());
		expect(secondRuntime.load(damagedArtifact, 2).failed());
		header.functions.pop_back();
		header.abiVersion += 1;
		expect(PortableMirArtifact::write(header, payload, damagedArtifact).wasOk());
		expect(secondRuntime.load(damagedArtifact, 2).failed());
		expectEquals(secondFunction(9), 19);
		expect(runtime.load(artifact, 1).failed());
		expect(runtime.findFunction("test") == reinterpret_cast<void*>(function));
		}

		/** Setup: Compile a scalar function with a final branch label.
		 *  Scenario: Recompile its source and call the exported function.
		 *  Expected: Trailing labels are reconstructed before endfunc.
		 */
		if (shouldRunTest("Branch labels survive portable loading"))
		{
		jit::GlobalScope branchScope;
		jit::Compiler branchCompiler(branchScope);

		branchCompiler.setUseInterpreter(false);
		const String branchSource = "float value = 2.0f; float test(int x) { "
		                            "if (x == 0) return value; else return value; }";
		auto branchLibraries = Types::SnexObjectDatabase::parseIncludes(branchCompiler, 2, branchSource, false);

		Types::SnexObjectDatabase::registerObjects(branchCompiler, 2, branchLibraries);
		auto branchObject = branchCompiler.compileJitObject(branchSource);

		expect(branchCompiler.getCompileResult().wasOk(), branchCompiler.getCompileResult().getErrorMessage());
		if (branchCompiler.getCompileResult().failed())
			return;
		MemoryBlock branchArtifact;
		PortableMirRuntime runtime;
		auto result = PortableMirExporter::write(branchCompiler, branchObject, branchSource,
		                                    branchScope.getOptimizationPassList(), {}, 2, branchArtifact);
		expect(result.wasOk(), result.getErrorMessage());
		if (result.failed())
			return;
		result = runtime.load(branchArtifact, 2);
		expect(result.wasOk(), result.getErrorMessage());
		if (result.failed())
			return;
		auto branchFunction = reinterpret_cast<float (*)(int)>(runtime.findFunction("test"));

		expect(branchFunction != nullptr);
		if (branchFunction != nullptr)
			expectEquals(branchFunction(0), 2.0f);
		}

		/** Setup: Compile a float function with a constant added during MIR generation.
		 *  Scenario: Save its compiled program description and load it in a fresh context.
		 *  Expected: Data referenced by a function is defined when regenerating MIR from the AST.
		 */
		if (shouldRunTest("Generated MIR constant data survives portable loading"))
		{
		jit::GlobalScope mathScope;
		jit::Compiler mathCompiler(mathScope);

		mathCompiler.setUseInterpreter(false);
		const String mathSource = "float test(float input) { float z = input - 1.0f; "
		                          "return Math.abs(input) + Math.abs(z); }";
		auto mathLibraries = Types::SnexObjectDatabase::parseIncludes(mathCompiler, 2, mathSource, false);

		Types::SnexObjectDatabase::registerObjects(mathCompiler, 2, mathLibraries);
		auto mathObject = mathCompiler.compileJitObject(mathSource);

		expect(mathCompiler.getCompileResult().wasOk(), mathCompiler.getCompileResult().getErrorMessage());
		if (mathCompiler.getCompileResult().failed())
			return;
		MemoryBlock mathArtifact;
		PortableMirRuntime runtime;
		auto result = PortableMirExporter::write(mathCompiler, mathObject, mathSource, mathScope.getOptimizationPassList(),
		                                    {}, 2, mathArtifact);
		expect(result.wasOk(), result.getErrorMessage());
		if (result.failed())
			return;
		result = runtime.load(mathArtifact, 2);
		expect(result.wasOk(), result.getErrorMessage());
		if (result.failed())
			return;
		auto mathFunction = reinterpret_cast<float (*)(float)>(runtime.findFunction("test"));

		expect(mathFunction != nullptr);
		if (mathFunction != nullptr)
			expectEquals(mathFunction(-2.0f), 5.0f);
		}

		if (shouldRunTest("Native node import and specialization"))
		{
		jit::GlobalScope nodeScope;
		jit::Compiler nodeCompiler(nodeScope);

		nodeCompiler.setUseInterpreter(false);
		const String nodeSource = "#include <core>\ncore::peak peak; "
		                          "float test(float x) { peak.reset(); return x; }";
		auto nodeLibraries = Types::SnexObjectDatabase::parseIncludes(nodeCompiler, 2, nodeSource, false);

		Types::SnexObjectDatabase::registerObjects(nodeCompiler, 2, nodeLibraries);
		auto nodeObject = nodeCompiler.compileJitObject(nodeSource);

		expect(nodeCompiler.getCompileResult().wasOk(), nodeCompiler.getCompileResult().getErrorMessage());
		if (nodeCompiler.getCompileResult().failed())
			return;
		MemoryBlock nodeArtifact;
		PortableMirRuntime runtime;
		auto result = PortableMirExporter::write(nodeCompiler, nodeObject, nodeSource, nodeScope.getOptimizationPassList(),
		                                    {"core"}, 2, nodeArtifact);
		expect(result.wasOk(), result.getErrorMessage());
		if (result.failed())
			return;
		result = runtime.load(nodeArtifact, 2);
		expect(result.wasOk(), result.getErrorMessage());
		if (result.failed())
			return;
		expect(runtime.getMetadata()->includedLibraries.contains("core"));
		PortableMirArtifact::Metadata wrongLayout;
		MemoryBlock nodeMir, incompatibleNode;
		result = PortableMirArtifact::read(nodeArtifact, wrongLayout, nodeMir);
		expect(result.wasOk(), result.getErrorMessage());

		if (result.wasOk())
		{
			wrongLayout.includedLibraries = { "unknown_library" };
			result = PortableMirArtifact::write(wrongLayout, nodeMir, incompatibleNode);
			expect(result.failed() || runtime.load(incompatibleNode, 2).failed(),
			       "Unknown native libraries must be rejected");
		}

		auto nodeFunction = reinterpret_cast<float (*)(float)>(runtime.findFunction("test"));

		expect(nodeFunction != nullptr);
		if (nodeFunction != nullptr)
			expectEquals(nodeFunction(5.0f), 5.0f);
		MemoryBlock baseline;
		if (makeArtifact(baseline))
		{
			PortableMirRuntime secondRuntime;
			auto loaded = secondRuntime.load(baseline, 2);
			expect(loaded.wasOk(), loaded.getErrorMessage());
			if (loaded.wasOk())
			{
				if (auto secondFunction = reinterpret_cast<int (*)(int)>(secondRuntime.findFunction("test")))
					expectEquals(secondFunction(9), 19);
				else
					expect(false, "Baseline function missing");
			}
		}
		}
	}
};

class PortableMirProvenanceTests : public jit::FilterableUnitTest
{
public:
	PortableMirProvenanceTests() : FilterableUnitTest("portable_mir_provenance", "snex_portable") {}

	struct Host : jit::JitCallableObject
	{
		Host() : JitCallableObject(NamespacedIdentifier("Host")) {}

		static int call(void* object, int x)
		{
			return *static_cast<int*>(object) + x;
		}

		void registerAllObjectFunctions(jit::GlobalScope*) override
		{
			auto f = createMemberFunction(Types::ID::Integer, "call", {Types::ID::Integer});
			f->object = &value;
			f->function = (void*)call;
			addFunction(f);
		}

		int value = 5;

		JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(Host)
	};

	void runTest() override
	{
		/** Setup: Initialize global packed integers, a struct double, and a local float span.
		 *  Scenario: Export and load the compiled program in a separate MIR context.
		 *  Expected: Wide storage chunks survive without numeric-range false positives.
		 */
		if (shouldRunTest("Packed data and stack literals survive portable loading"))
		{
		jit::GlobalScope numericScope;
		jit::Compiler numericCompiler(numericScope);

		numericCompiler.setUseInterpreter(false);
		const String numericSource = "span<int, 2> pair = {1, 3}; "
		                             "struct S { double d = 16.0; int b = 9; }; S s; "
		                             "int test(int x) { span<float, 2> local = {2.0f, 3.0f}; "
		                             "return pair[1] + (int)s.d + s.b + (int)local[0] + x; }";
		auto libraries = Types::SnexObjectDatabase::parseIncludes(numericCompiler, 2, numericSource, false);

		Types::SnexObjectDatabase::registerObjects(numericCompiler, 2, libraries);
		auto numericObject = numericCompiler.compileJitObject(numericSource);

		expect(numericCompiler.getCompileResult().wasOk(), numericCompiler.getCompileResult().getErrorMessage());
		if (numericCompiler.getCompileResult().failed())
			return;
		MemoryBlock packedArtifact;
		auto packedResult =
		    PortableMirExporter::write(numericCompiler, numericObject, numericSource, {}, {}, 2, packedArtifact);
		expect(packedResult.wasOk(), packedResult.getErrorMessage());
		if (packedResult.failed())
			return;
		PortableMirRuntime packedRuntime;
		packedResult = packedRuntime.load(packedArtifact, 2);
		expect(packedResult.wasOk(), packedResult.getErrorMessage());
		if (packedResult.failed())
			return;
		auto packedFunction = reinterpret_cast<int (*)(int)>(packedRuntime.findFunction("test"));

		expect(packedFunction != nullptr);
		if (packedFunction != nullptr)
			expectEquals(packedFunction(12), 42);
		}

		/** Setup: Compile raw MIR text and a source program with a bound native Host callback.
		 *  Scenario: Attempt portable export of each, without executing embedded addresses.
		 *  Expected: Both exports fail with provenance violations rather than range heuristics.
		 */
		if (shouldRunTest("Export rejects raw MIR and bound object immediates"))
		{
		jit::GlobalScope scope;
		mir::MirCompiler rawCompiler(scope);
		jit::JitObject raw(rawCompiler.compileMirCode(
		    String("raw: module\ntest_ii: func i64, i64:x\nret x\nendfunc\nexport test_ii\nendmodule\n")));
		expect(rawCompiler.getLastError().wasOk(), rawCompiler.getLastError().getErrorMessage());
		MemoryBlock artifact;
		jit::Compiler auditCompiler(scope);
		auto result = PortableMirExporter::write(auditCompiler, raw, {}, {}, {}, 2, artifact);

		expect(result.failed() && result.getErrorMessage().contains("compiler provenance"));

		auto host = new Host();

		scope.registerObjectFunction(host);
		host->registerToMemoryPool(&scope);
		jit::Compiler compiler(scope);

		compiler.setUseInterpreter(false);
		const String source = "int test(int x) { return Host.call(x); }";
		auto object = compiler.compileJitObject(source);

		expect(compiler.getCompileResult().wasOk(), compiler.getCompileResult().getErrorMessage());
		result = PortableMirExporter::write(compiler, object, source, {}, {}, 2, artifact);
		expect(result.failed(), result.getErrorMessage());
		}

		/** Setup: Two full compilers register the same bound signature with different host objects.
		 *  Scenario: Compile in alternating order and keep all returned code alive.
		 *  Expected: Each compiler resolves its own object instead of a last-writer global map.
		 */
		if (shouldRunTest("Full compiler native bindings are per-instance"))
		{
		jit::GlobalScope scope;
		auto host = new Host();
		scope.registerObjectFunction(host);
		host->registerToMemoryPool(&scope);
		jit::Compiler compiler(scope);
		compiler.setUseInterpreter(false);
		const String source = "int test(int x) { return Host.call(x); }";
		auto object = compiler.compileJitObject(source);
		expect(compiler.getCompileResult().wasOk(), compiler.getCompileResult().getErrorMessage());
		if (compiler.getCompileResult().failed())
			return;
		jit::GlobalScope otherScope;
		auto otherHost = new Host();
		otherHost->value = 17;
		otherScope.registerObjectFunction(otherHost);
		otherHost->registerToMemoryPool(&otherScope);
		jit::Compiler otherCompiler(otherScope);

		otherCompiler.setUseInterpreter(false);
		auto otherObject = otherCompiler.compileJitObject(source);

		expect(otherCompiler.getCompileResult().wasOk(), otherCompiler.getCompileResult().getErrorMessage());
		auto recompiled = compiler.compileJitObject(source);

		expect(compiler.getCompileResult().wasOk(), compiler.getCompileResult().getErrorMessage());

		if (object && otherObject && recompiled)
		{
			expectEquals(object["test"].call<int>(3), 8);
			expectEquals(otherObject["test"].call<int>(3), 20);
			expectEquals(recompiled["test"].call<int>(3), 8);
		}
		}
	}
};

} // namespace mir_runtime
} // namespace snex
