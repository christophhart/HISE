namespace snex::mir_runtime
{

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

		PortableMirArtifact::Metadata header;
		juce::MemoryBlock rawMir, wrongImport;
		result = PortableMirArtifact::read(artifact, header, rawMir);
		expect(result.wasOk(), result.getErrorMessage());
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

static PortableMirRuntimeTests portableMirRuntimeTests;

} // namespace snex::mir_runtime
