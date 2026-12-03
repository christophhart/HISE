#include "../snex_core/snex_jit_ComplexTypeLibrary.h"
#include "PortableMirValidation.h"
#include <cstdio>
#include <thread>
#include <atomic>

namespace snex::mir_runtime
{

namespace
{
thread_local juce::MemoryOutputStream* policyTestWriter = nullptr;

int writePolicyTestByte(MIR_context_t, uint8_t byte)
{
	return policyTestWriter != nullptr && policyTestWriter->writeByte((char)byte) ? byte : EOF;
}
}

class PortableMirRuntimeTests : public juce::UnitTest
{
public:
	PortableMirRuntimeTests() : UnitTest("Portable MIR binary execution", "snex") {}

	void runTest() override
	{
		/** Setup: Compile a callback-free SNEX function through the existing MIR backend.
		 *  Scenario: Export to SNOB, deserialize and link into an independent MIR context.
		 *  Expected: Replayed code produces the same result and rejects incompatible capacity.
		 */
		beginTest("MIR binary write, read, and link");
		jit::GlobalScope scope;
		jit::Compiler compiler(scope);
		compiler.setUseInterpreter(false);
		const juce::String source = "int test(int x) { return x * 2 + 1; }";
		auto libraries = Types::SnexObjectDatabase::parseIncludes(compiler, 2, source, false);
		Types::SnexObjectDatabase::registerObjects(compiler, 2, libraries);
		auto compiled = compiler.compileJitObject(source);
		expect(compiler.getCompileResult().wasOk(), compiler.getCompileResult().getErrorMessage());
		if (compiler.getCompileResult().failed()) return;

		juce::MemoryBlock artifact;
		auto result = PortableMirExporter::write(compiled, source, scope.getOptimizationPassList(),
			{}, 2, compiler.getFunctionMap(), artifact);
		expect(result.wasOk(), result.getErrorMessage());
		if (result.failed()) return;

		PortableMirRuntime runtime;
		result = runtime.load(artifact, 2);
		expect(result.wasOk(), result.getErrorMessage());
		if (result.failed()) return;
		auto function = reinterpret_cast<int(*)(int)>(runtime.findFunction("test"));
		expect(function != nullptr);
		if (function != nullptr)
			expectEquals(function(12), 25);

		PortableMirRuntime secondRuntime;
		result = secondRuntime.load(artifact, 2);
		expect(result.wasOk(), result.getErrorMessage());
		auto secondFunction = reinterpret_cast<int(*)(int)>(secondRuntime.findFunction("test"));
		expect(secondFunction != nullptr);
		if (secondFunction != nullptr)
			expectEquals(secondFunction(9), 19);

		/** Setup: Snapshot the full compiler's resolved lowering descriptors, without compiler objects.
		 *  Scenario: Lower and JIT in independent runtime contexts and repeatedly replace one instance.
		 *  Expected: Exact MIR text, identical results, and failed loads preserve the previous code.
		 */
		beginTest("Shared lowering text and independent runtime ownership");
		juce::MemoryBlock loweringSnapshot;
		result = mir::MirCompiler::writeLoweringSnapshot(compiled.getFunctionCollection(), loweringSnapshot);
		expect(result.wasOk(), result.getErrorMessage());
		if (result.failed()) return;
		auto snapshot = juce::ValueTree::readFromData(loweringSnapshot.getData(), loweringSnapshot.getSize());
		auto loweringInput = mir::LoweringInput::fromTestSnapshot(snapshot);
		auto expectedMir = snapshot["ExpectedMir"].toString();
		PortableMirRuntime lowered, independent;
		juce::String actualMir;
		for (int iteration = 0; iteration < 3; ++iteration)
		{
			result = lowered.loadLoweringInputForTesting(loweringInput, *runtime.getMetadata(), 2,
				actualMir, expectedMir);
			expect(result.wasOk(), result.getErrorMessage());
			if (result.failed()) return;
			expectEquals(actualMir, expectedMir);
			auto loweredFunction = reinterpret_cast<int(*)(int)>(lowered.findFunction("test"));
			expect(loweredFunction != nullptr);
			if (loweredFunction == nullptr) return;
			expectEquals(loweredFunction(12), 25);
			result = independent.loadLoweringInputForTesting(loweringInput, *runtime.getMetadata(), 2,
				actualMir, expectedMir);
			expect(result.wasOk(), result.getErrorMessage());
			expect(lowered.loadLoweringInputForTesting(loweringInput, *runtime.getMetadata(), 1,
				actualMir, expectedMir).failed());
			expect(lowered.findFunction("test") == reinterpret_cast<void*>(loweredFunction));
			expectEquals(loweredFunction(9), 19);
			expect(lowered.loadLoweringInputForTesting(loweringInput, *runtime.getMetadata(), 2,
				actualMir, expectedMir + "mismatch").failed());
			expectEquals(loweredFunction(9), 19);
			expectEquals(secondFunction(9), 19);
		}

		/** Setup: Two instance-owned import tables provide different addresses for one label.
		 *  Scenario: Nest resolver scopes, throw from resolution, and resolve on parallel threads.
		 *  Expected: Inner scopes restore the outer table and threads never share active tables.
		 */
		beginTest("Nested and concurrent instance import resolution");
		int firstAddress = 1, secondAddress = 2;
		std::map<juce::String, void*> firstImports { { "test", &firstAddress } };
		std::map<juce::String, void*> secondImports { { "test", &secondAddress } };
		{
			mir::ScopedMirImportResolver outer(firstImports);
			try
			{
				mir::ScopedMirImportResolver inner(secondImports);
				expect(mir::ScopedMirImportResolver::resolve("test") == &secondAddress);
				mir::ScopedMirImportResolver::resolve("missing");
				expect(false, "Missing import must throw");
			}
			catch (const juce::String&) {}
			expect(mir::ScopedMirImportResolver::resolve("test") == &firstAddress);
		}
		std::atomic<int> resolverFailures { 0 };
		auto resolveRepeatedly = [&](const std::map<juce::String, void*>& imports, void* expected)
		{
			mir::ScopedMirImportResolver resolver(imports);
			for (int i = 0; i < 1000; ++i)
				if (mir::ScopedMirImportResolver::resolve("test") != expected) ++resolverFailures;
		};
		std::thread firstThread([&] { resolveRepeatedly(firstImports, &firstAddress); });
		std::thread secondThread([&] { resolveRepeatedly(secondImports, &secondAddress); });
		firstThread.join();
		secondThread.join();
		expectEquals(resolverFailures.load(), 0);

		PortableMirArtifact::Metadata header;
		juce::MemoryBlock rawMir, wrongImport;
		result = PortableMirArtifact::read(artifact, header, rawMir);
		expect(result.wasOk(), result.getErrorMessage());
		if (result.failed()) return;
		juce::MemoryBlock truncatedMir(rawMir);
		truncatedMir.setSize(truncatedMir.getSize() - 1);
		juce::MemoryBlock truncatedArtifact;
		result = PortableMirArtifact::write(header, truncatedMir, truncatedArtifact);
		expect(result.wasOk(), result.getErrorMessage());
		if (result.wasOk())
			expect(secondRuntime.load(truncatedArtifact, 2).failed(),
				"A truncated binary MIR payload must fail without crashing");
		header.nativeImports.add("Missing_native_label_v");
		result = PortableMirArtifact::write(header, rawMir, wrongImport);
		expect(result.wasOk(), result.getErrorMessage());
		if (result.wasOk())
			expect(secondRuntime.load(wrongImport, 2).failed(), "MIR imports must match the header");
		header.pointerSize = 4;
		result = PortableMirArtifact::write(header, rawMir, wrongImport);
		expect(result.wasOk(), result.getErrorMessage());
		if (result.wasOk())
			expect(secondRuntime.load(wrongImport, 2).failed(), "An incompatible pointer ABI must be rejected");
		if (secondFunction != nullptr)
			expectEquals(secondFunction(9), 19);

		result = runtime.load(artifact, 1);
		expect(result.failed(), "A different channel capacity must be rejected");
		expect(runtime.findFunction("test") == (void*)function,
			"A failed load must leave the previous linked code alive");

		/** Setup: Construct binary MIR with a call through its input register.
		 *  Scenario: Wrap it in a valid SNOB envelope and attempt to load it.
		 *  Expected: The DSP policy rejects the function pointer before linking or code generation.
		 */
		beginTest("DSP policy rejects arbitrary function pointer calls");
		auto forgedContext = MIR_init();
		MIR_new_module(forgedContext, "forged");
		auto prototype = MIR_new_proto(forgedContext, "callback", 0, nullptr, 0);
		MIR_type_t returnType = MIR_T_I64;
		auto forgedFunction = MIR_new_func(forgedContext, "test_ii", 1, &returnType, 1, MIR_T_I64, "x");
		auto inputRegister = MIR_new_reg_op(forgedContext,
			MIR_reg(forgedContext, "x", forgedFunction->u.func));
		MIR_op_t callOperands[] = { MIR_new_ref_op(forgedContext, prototype), inputRegister };
		MIR_append_insn(forgedContext, forgedFunction,
			MIR_new_insn_arr(forgedContext, MIR_CALL, 2, callOperands));
		MIR_append_insn(forgedContext, forgedFunction,
			MIR_new_ret_insn(forgedContext, 1, inputRegister));
		MIR_finish_func(forgedContext);
		MIR_new_export(forgedContext, "test_ii");
		MIR_finish_module(forgedContext);
		auto policyResult = detail::validatePortableDspPolicy(forgedContext);
		expect(policyResult.failed() && policyResult.getErrorMessage().contains("indirect calls"),
			policyResult.getErrorMessage());

		juce::MemoryOutputStream forgedBinary;
		policyTestWriter = &forgedBinary;
		MIR_write_with_func(forgedContext, writePolicyTestByte);
		policyTestWriter = nullptr;
		MIR_finish(forgedContext);
		PortableMirArtifact::Metadata forgedMetadata;
		juce::MemoryBlock unusedBinary, forgedArtifact;
		result = PortableMirArtifact::read(artifact, forgedMetadata, unusedBinary);
		expect(result.wasOk(), result.getErrorMessage());
		if (result.failed()) return;
		result = PortableMirArtifact::write(forgedMetadata, forgedBinary.getMemoryBlock(), forgedArtifact);
		expect(result.wasOk(), result.getErrorMessage());
		if (result.failed()) return;
		PortableMirRuntime rejectedRuntime;
		result = rejectedRuntime.load(forgedArtifact, 2);
		expect(result.failed() && result.getErrorMessage().contains("indirect calls"),
			result.getErrorMessage());

		/** Setup: Compile a scalar function with a final branch label.
		 *  Scenario: Replay its binary MIR and call the exported function.
		 *  Expected: Trailing labels are reconstructed before endfunc.
		 */
		beginTest("Trailing MIR labels survive binary replay");
		jit::GlobalScope branchScope;
		jit::Compiler branchCompiler(branchScope);
		branchCompiler.setUseInterpreter(false);
		const juce::String branchSource = "float value = 2.0f; float test(int x) { "
			"if (x == 0) return value; else return value; }";
		auto branchLibraries = Types::SnexObjectDatabase::parseIncludes(branchCompiler, 2, branchSource, false);
		Types::SnexObjectDatabase::registerObjects(branchCompiler, 2, branchLibraries);
		auto branchObject = branchCompiler.compileJitObject(branchSource);
		expect(branchCompiler.getCompileResult().wasOk(), branchCompiler.getCompileResult().getErrorMessage());
		if (branchCompiler.getCompileResult().failed()) return;
		juce::MemoryBlock branchArtifact;
		result = PortableMirExporter::write(branchObject, branchSource, branchScope.getOptimizationPassList(),
			{}, 2, branchCompiler.getFunctionMap(), branchArtifact);
		expect(result.wasOk(), result.getErrorMessage());
		if (result.failed()) return;
		result = runtime.load(branchArtifact, 2);
		expect(result.wasOk(), result.getErrorMessage());
		if (result.failed()) return;
		auto branchFunction = reinterpret_cast<float(*)(int)>(runtime.findFunction("test"));
		expect(branchFunction != nullptr);
		if (branchFunction != nullptr)
			expectEquals(branchFunction(0), 2.0f);

		/** Setup: Compile a float function with a constant added during MIR generation.
		 *  Scenario: Serialize its IR and replay it in a fresh context.
		 *  Expected: Data referenced by a function is defined before binary MIR reads the function.
		 */
		beginTest("Generated MIR constant data survives binary replay");
		jit::GlobalScope mathScope;
		jit::Compiler mathCompiler(mathScope);
		mathCompiler.setUseInterpreter(false);
		const juce::String mathSource = "float test(float input) { float z = input - 1.0f; "
			"return Math.abs(input) + Math.abs(z); }";
		auto mathLibraries = Types::SnexObjectDatabase::parseIncludes(mathCompiler, 2, mathSource, false);
		Types::SnexObjectDatabase::registerObjects(mathCompiler, 2, mathLibraries);
		auto mathObject = mathCompiler.compileJitObject(mathSource);
		expect(mathCompiler.getCompileResult().wasOk(), mathCompiler.getCompileResult().getErrorMessage());
		if (mathCompiler.getCompileResult().failed()) return;
		juce::MemoryBlock mathArtifact;
		result = PortableMirExporter::write(mathObject, mathSource, mathScope.getOptimizationPassList(),
			{}, 2, mathCompiler.getFunctionMap(), mathArtifact);
		expect(result.wasOk(), result.getErrorMessage());
		if (result.failed()) return;
		result = runtime.load(mathArtifact, 2);
		expect(result.wasOk(), result.getErrorMessage());
		if (result.failed()) return;
		auto mathFunction = reinterpret_cast<float(*)(float)>(runtime.findFunction("test"));
		expect(mathFunction != nullptr);
		if (mathFunction != nullptr)
			expectEquals(mathFunction(-2.0f), 5.0f);

		beginTest("Native node import and specialization");
		jit::GlobalScope nodeScope;
		jit::Compiler nodeCompiler(nodeScope);
		nodeCompiler.setUseInterpreter(false);
		const juce::String nodeSource = "#include <core>\ncore::peak peak; "
			"float test(float x) { peak.reset(); return x; }";
		auto nodeLibraries = Types::SnexObjectDatabase::parseIncludes(nodeCompiler, 2, nodeSource, false);
		Types::SnexObjectDatabase::registerObjects(nodeCompiler, 2, nodeLibraries);
		auto nodeObject = nodeCompiler.compileJitObject(nodeSource);
		expect(nodeCompiler.getCompileResult().wasOk(), nodeCompiler.getCompileResult().getErrorMessage());
		if (nodeCompiler.getCompileResult().failed()) return;
		juce::MemoryBlock nodeArtifact;
		result = PortableMirExporter::write(nodeObject, nodeSource, nodeScope.getOptimizationPassList(),
			{ "core" }, 2, nodeCompiler.getFunctionMap(), nodeArtifact);
		expect(result.wasOk(), result.getErrorMessage());
		if (result.failed()) return;
		result = runtime.load(nodeArtifact, 2);
		expect(result.wasOk(), result.getErrorMessage());
		if (result.failed()) return;
		expectEquals((int)runtime.getMetadata()->nodes.size(), 1);
		expectEquals(runtime.getMetadata()->nodes[0].id, juce::String("core::peak"));
		PortableMirArtifact::Metadata wrongLayout;
		juce::MemoryBlock nodeMir, incompatibleNode;
		result = PortableMirArtifact::read(nodeArtifact, wrongLayout, nodeMir);
		expect(result.wasOk(), result.getErrorMessage());
		if (result.wasOk())
		{
			++wrongLayout.nodes[0].size;
			result = PortableMirArtifact::write(wrongLayout, nodeMir, incompatibleNode);
			expect(result.wasOk(), result.getErrorMessage());
			if (result.wasOk())
				expect(runtime.load(incompatibleNode, 2).failed(), "Node layout mismatch must be rejected");
		}
		auto nodeFunction = reinterpret_cast<float(*)(float)>(runtime.findFunction("test"));
		expect(nodeFunction != nullptr);
		if (nodeFunction != nullptr)
			expectEquals(nodeFunction(5.0f), 5.0f);
		if (secondFunction != nullptr)
			expectEquals(secondFunction(9), 19);

		beginTest("NoDebugCalls retains expression results and side effects");
		jit::GlobalScope debugScope;
		debugScope.clearOptimizations();
		debugScope.addOptimization(jit::OptimizationIds::NoDebugCalls);
		jit::Compiler debugCompiler(debugScope);
		debugCompiler.setUseInterpreter(false);
		const juce::String debugSource = "int counter = 0; int test(int input) { "
			"int value = Console.print(input + ++counter); "
			"Console.stop(++counter); return value + counter; }";
		auto debugLibraries = Types::SnexObjectDatabase::parseIncludes(debugCompiler, 2, debugSource, false);
		Types::SnexObjectDatabase::registerObjects(debugCompiler, 2, debugLibraries);
		auto debugObject = debugCompiler.compileJitObject(debugSource);
		expect(debugCompiler.getCompileResult().wasOk(), debugCompiler.getCompileResult().getErrorMessage());
		if (debugCompiler.getCompileResult().failed()) return;
		juce::MemoryBlock debugArtifact;
		result = PortableMirExporter::write(debugObject, debugSource, debugScope.getOptimizationPassList(),
			{}, 2, debugCompiler.getFunctionMap(), debugArtifact);
		expect(result.wasOk(), result.getErrorMessage());
		if (result.failed()) return;
		result = runtime.load(debugArtifact, 2);
		expect(result.wasOk(), result.getErrorMessage());
		if (result.failed()) return;
		auto debugFunction = reinterpret_cast<int(*)(int)>(runtime.findFunction("test"));
		expect(debugFunction != nullptr);
		if (debugFunction != nullptr)
			expectEquals(debugFunction(12), 15);
	}
};

class PortableMirProvenanceTests : public juce::UnitTest
{
public:
	PortableMirProvenanceTests() : UnitTest("Portable MIR pointer provenance", "snex") {}

	void runTest() override
	{
		/** Setup: Emit native immediates through each typed MIR operand entry point.
		 *  Scenario: Use null, a small non-null pointer, and a real process pointer.
		 *  Expected: Only non-null pointers are violations, independent of their numeric size.
		 */
		beginTest("Typed immediate emission records pointer provenance");
		mir::State state;
		state.currentTree = juce::ValueTree("ProvenanceTest");
		mir::TextLine line(&state, "mov");
		line.addImmOperand(VariableStorage(static_cast<void*>(nullptr)));
		line.flush();
		expect(state.portabilityViolations.isEmpty());
		mir::TextLine pointerLine(&state, "mov");
		pointerLine.addImmOperand(VariableStorage(reinterpret_cast<void*>(uintptr_t(0x1234))));
		pointerLine.flush();
		expect(!state.portabilityViolations.isEmpty());

		state.portabilityViolations.clear();
		int hostValue = 9;
		mir::MirCodeGenerator generator(&state);
		generator.mov(juce::String("destination"), static_cast<void*>(&hostValue));
		expect(!state.portabilityViolations.isEmpty(), "Generic instruction operands must not bypass auditing");

		state.portabilityViolations.clear();
		state.currentTree = juce::ValueTree("Immediate");
		state.currentTree.setProperty("Value", "4660", nullptr);
		state.currentTree.setProperty("PortableImmediateAudited", true, nullptr);
		state.currentTree.setProperty("PortablePointerValue", (juce::int64)0x1234, nullptr);
		mir::InstructionParsers::Immediate(&state);
		expect(!state.portabilityViolations.isEmpty(), "AST serialization must preserve pointer identity");
		state.portabilityViolations.clear();
		state.currentTree.removeProperty("PortableImmediateAudited", nullptr);
		state.currentTree.removeProperty("PortablePointerValue", nullptr);
		mir::InstructionParsers::Immediate(&state);
		expect(!state.portabilityViolations.isEmpty(), "Untyped AST immediates must not be certified");

		/** Setup: Audit typed packed data, nested pointer fields, dyn storage, and opaque storage.
		 *  Scenario: Insert small non-null pointers or nonzero bytes with no type information.
		 *  Expected: Numeric data and null pointers pass; addresses and unknown bytes fail.
		 */
		beginTest("Typed initializer audit distinguishes packed values from addresses");
		jit::ComplexType::Ptr span = new jit::SpanType(jit::TypeInfo(Types::ID::Integer), 2);
		const int packed[] = { 1, 3, 0, 0 };
		juce::MemoryBlock bytes(packed, sizeof(packed));
		expect(jit::TypeInfo(span).validatePortableInitialiser(bytes).wasOk());

		auto st = new jit::StructType(NamespacedIdentifier("PointerFields"));
		jit::ComplexType::Ptr owner = st;
		st->addMember("value", jit::TypeInfo(Types::ID::Double));
		st->addMember("address", jit::TypeInfo(Types::ID::Pointer));
		st->finaliseAlignment();
		bytes.setSize(st->getRequiredByteSize(), true);
		bytes.fillWith(0);
		double value = 16.0;
		memcpy(bytes.getData(), &value, sizeof(value));
		expect(jit::TypeInfo(owner).validatePortableInitialiser(bytes).wasOk());
		const auto pointerOffset = st->getMemberOffset(juce::Identifier("address"));
		static_cast<juce::uint8*>(bytes.getData())[pointerOffset] = 1;
		expect(jit::TypeInfo(owner).validatePortableInitialiser(bytes).failed());

		jit::ComplexType::Ptr nested = new jit::SpanType(jit::TypeInfo(owner), 2);
		bytes.setSize(nested->getRequiredByteSize(), true);
		bytes.fillWith(0);
		expect(jit::TypeInfo(nested).validatePortableInitialiser(bytes).wasOk());
		static_cast<juce::uint8*>(bytes.getData())[st->getRequiredByteSize() + pointerOffset] = 1;
		expect(jit::TypeInfo(nested).validatePortableInitialiser(bytes).failed());

		jit::ComplexType::Ptr dyn = new jit::DynType(jit::TypeInfo(Types::ID::Integer));
		bytes.setSize(16, true);
		bytes.fillWith(0);
		expect(jit::TypeInfo(dyn).validatePortableInitialiser(bytes).wasOk());
		static_cast<juce::uint8*>(bytes.getData())[8] = 1;
		expect(jit::TypeInfo(dyn).validatePortableInitialiser(bytes).failed());
		// Bytes beyond a known type are padding / opaque storage, not implicitly numeric data.
		bytes.fillWith(0);
		expect(jit::TypeInfo(Types::ID::Integer).validatePortableInitialiser(bytes).wasOk());
		static_cast<juce::uint8*>(bytes.getData())[8] = 1;
		expect(jit::TypeInfo(Types::ID::Integer).validatePortableInitialiser(bytes).failed());

		mir::State untypedState;
		mir::LoweringTypeUse spanUse;
		spanUse.type = mir::LoweringType(Types::ID::Pointer);
		spanUse.complexId = NamespacedIdentifier::fromString("span<int, 2>");
		spanUse.baseComplexId = NamespacedIdentifier("span");
		untypedState.input.types.emplace("span<int, 2>", spanUse);
		untypedState.currentTree = juce::ValueTree("ComplexTypeDefinition");
		untypedState.currentTree.setProperty("Type", "span<int, 2>", nullptr);
		untypedState.currentTree.setProperty("Ids", "untyped,", nullptr);
		untypedState.currentTree.setProperty("InitValuesB64", bytes.toBase64Encoding(), nullptr);
		mir::InstructionParsers::ComplexTypeDefinition(&untypedState);
		expect(!untypedState.portabilityViolations.isEmpty(), "Untyped initializer blobs must not be certified");

		/** Setup: Initialize global packed integers, a struct double, and a local float span.
		 *  Scenario: Export and replay the compiled program in a separate MIR context.
		 *  Expected: Wide storage chunks survive without numeric-range false positives.
		 */
		beginTest("Packed data and stack literals survive portable replay");
		jit::GlobalScope numericScope;
		jit::Compiler numericCompiler(numericScope);
		numericCompiler.setUseInterpreter(false);
		const juce::String numericSource = "span<int, 2> pair = {1, 3}; "
			"struct S { double d = 16.0; int b = 9; }; S s; "
			"int test(int x) { span<float, 2> local = {2.0f, 3.0f}; "
			"return pair[1] + (int)s.d + s.b + (int)local[0] + x; }";
		auto libraries = Types::SnexObjectDatabase::parseIncludes(numericCompiler, 2, numericSource, false);
		Types::SnexObjectDatabase::registerObjects(numericCompiler, 2, libraries);
		auto numericObject = numericCompiler.compileJitObject(numericSource);
		expect(numericCompiler.getCompileResult().wasOk(), numericCompiler.getCompileResult().getErrorMessage());
		if (numericCompiler.getCompileResult().failed()) return;
		juce::MemoryBlock packedArtifact;
		auto packedResult = PortableMirExporter::write(numericObject, numericSource, {}, {}, 2,
			numericCompiler.getFunctionMap(), packedArtifact);
		expect(packedResult.wasOk(), packedResult.getErrorMessage());
		if (packedResult.failed()) return;
		PortableMirRuntime packedRuntime;
		packedResult = packedRuntime.load(packedArtifact, 2);
		expect(packedResult.wasOk(), packedResult.getErrorMessage());
		if (packedResult.failed()) return;
		auto packedFunction = reinterpret_cast<int(*)(int)>(packedRuntime.findFunction("test"));
		expect(packedFunction != nullptr);
		if (packedFunction != nullptr)
			expectEquals(packedFunction(12), 42);

		/** Setup: Compile raw MIR text and a source program with a bound native Host callback.
		 *  Scenario: Attempt portable export of each, without executing embedded addresses.
		 *  Expected: Both exports fail with provenance violations rather than range heuristics.
		 */
		beginTest("Export rejects raw MIR and bound object immediates");
		jit::GlobalScope scope;
		mir::MirCompiler rawCompiler(scope);
		jit::JitObject raw(rawCompiler.compileMirCode(juce::String(
			"raw: module\ntest_ii: func i64, i64:x\nret x\nendfunc\nexport test_ii\nendmodule\n")));
		expect(rawCompiler.getLastError().wasOk(), rawCompiler.getLastError().getErrorMessage());
		juce::MemoryBlock artifact;
		auto result = PortableMirExporter::write(raw, {}, {}, {}, 2, {}, artifact);
		expect(result.failed() && result.getErrorMessage().contains("without typed provenance"));

		struct Host : jit::JitCallableObject
		{
			Host() : JitCallableObject(NamespacedIdentifier("Host")) {}
			static int call(void* object, int x) { return *static_cast<int*>(object) + x; }
			void registerAllObjectFunctions(jit::GlobalScope*) override
			{
				auto f = createMemberFunction(Types::ID::Integer, "call", { Types::ID::Integer });
				f->object = &value;
				f->function = (void*)call;
				addFunction(f);
			}
			int value = 5;
		};
		auto host = new Host();
		scope.registerObjectFunction(host);
		host->registerToMemoryPool(&scope);
		jit::Compiler compiler(scope);
		compiler.setUseInterpreter(false);
		const juce::String source = "int test(int x) { return Host.call(x); }";
		auto object = compiler.compileJitObject(source);
		expect(compiler.getCompileResult().wasOk(), compiler.getCompileResult().getErrorMessage());
		result = PortableMirExporter::write(object, source, {}, {}, 2, compiler.getFunctionMap(), artifact);
		expect(result.failed() && result.getErrorMessage().contains("Non-null immediate process pointer"),
			result.getErrorMessage());

		/** Setup: Two full compilers register the same bound signature with different host objects.
		 *  Scenario: Compile in alternating order and keep all returned code alive.
		 *  Expected: Each compiler resolves its own object instead of a last-writer global map.
		 */
		beginTest("Full compiler native bindings are per-instance");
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
};

static PortableMirRuntimeTests portableMirRuntimeTests;
static PortableMirProvenanceTests portableMirProvenanceTests;

} // namespace snex::mir_runtime
