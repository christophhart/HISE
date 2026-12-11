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

class PortableLoweringTransportTests : public jit::FilterableUnitTest
{
public:
	PortableLoweringTransportTests() : FilterableUnitTest("portable_lowering_transport", "snex_portable") {}

	void runTest() override
	{
		/** Setup: Compile resolved range-loop, reference and method ASTs with ordinary SNEX.
		 *  Scenario: Round-trip the resolved AST and all descriptor tables through production LINP.
		 *  Expected: The existing lowerer emits identical MIR, without a portable feature conversion.
		 */
		if (shouldRunTest("Resolved AST round-trip preserves shared lowering"))
		{
		const StringArray sources{"span<int, 3> values = {1, 2, 3}; int test(int x) { int sum = 0; "
		                          "for(auto& value: values) sum += value; return sum + x; }",
		                          "int helper(int& value) { value += 2; return value; } "
		                          "int test(int x) { return helper(x); }",
		                          "struct Item { int value = 2; int get() { return value; } }; "
		                          "Item item; int test(int x) { return item.get() + x; }",
		                          "span<span<int, 2>, 3> values = {{1,2},{3,4},{5,6}}; "
		                          "int test(int x) { return values[1][0] + x; }",
		                          "span<int, 10> values = {4}; dyn<int> view; "
		                          "int test(int x) { view.referTo(values, values.size()); "
		                          "index::wrapped<0> index(x); return view[index]; }",
		                          "struct Item { int value = 2; Item() { value = 3; } ~Item() {} }; "
		                          "int test(int x) { Item item; return item.value + x; }"};

		for (const auto& source : sources)
		{
			jit::GlobalScope scope;
			jit::Compiler compiler(scope);

			compiler.setUseInterpreter(false);
			auto libraries = Types::SnexObjectDatabase::parseIncludes(compiler, 2, source, false);

			Types::SnexObjectDatabase::registerObjects(compiler, 2, libraries);
			auto object = compiler.compileJitObject(source);

			expect(compiler.getCompileResult().wasOk(), compiler.getCompileResult().getErrorMessage());
			if (compiler.getCompileResult().failed())
				continue;
			auto input = mir::MirCompiler::createLoweringInput(
			    compiler.getAST(), compiler.getNamespaceHandler().createDataLayouts(), compiler.getFunctionMap());
			mir::MirBuilder original(input);
			auto result = original.parse();

			expect(result.wasOk(), result.getErrorMessage());
			if (result.failed())
				continue;
			MemoryBlock bytes;
			result = PortableAst::encodeLoweringInput(input, bytes);
			expect(result.wasOk(), result.getErrorMessage());
			if (result.failed())
				continue;
			mir::LoweringInput decodedInput;
			result = PortableAst::decodeLoweringInput(bytes, decodedInput);
			expect(result.wasOk(), result.getErrorMessage());
			if (result.failed())
				continue;
			mir::MirBuilder descriptorRoundTrip(decodedInput);
			result = descriptorRoundTrip.parse();
			expect(result.wasOk(), result.getErrorMessage());
			if (result.wasOk())
				expectEquals(descriptorRoundTrip.getMirText(), original.getMirText());
		}
		}

		/** Setup: A bounded shared-tree transport and sentinel output values.
		 *  Scenario: Supply unknown names, process-pointer properties and malformed framing.
		 *  Expected: Transport rejects them without interning unknown names or mutating output on failure.
		 */
		if (shouldRunTest("Closed transport vocabulary and failure preservation"))
		{
		mir::LoweringInput wireInput, decoded;
		ValueTree root("SyntaxTree");
		wireInput.ast = root;
		decoded.ast = ValueTree("Noop");
		MemoryBlock bytes;

		expect(PortableAst::encodeLoweringInput(wireInput, bytes).wasOk());
		auto unknownKind = bytes;

		static_cast<char*>(unknownKind.getData())[8] = 'Z';
		expect(PortableAst::decodeLoweringInput(unknownKind, decoded).failed());
		expect(decoded.ast.hasType("Noop"));

		for (size_t length = 0; length < bytes.getSize(); ++length)
		{
			MemoryBlock truncated(bytes.getData(), length);

			expect(PortableAst::decodeLoweringInput(truncated, decoded).failed());
			expect(decoded.ast.hasType("Noop"));
		}

		auto trailing = bytes;
		const char extra = 0;

		trailing.append(&extra, 1);
		expect(PortableAst::decodeLoweringInput(trailing, decoded).failed());
		ValueTree unknown("NotALoweringInstruction");
		wireInput.ast = unknown;
		expect(PortableAst::encodeLoweringInput(wireInput, bytes).failed());
		wireInput.ast = root;
		root.setProperty("PortablePointerValue", (int64)0x1234, nullptr);
		expect(PortableAst::encodeLoweringInput(wireInput, bytes).failed());
		root.removeProperty("PortablePointerValue", nullptr);
		ValueTree function("Function");

		function.setProperty("FuncPointer", (int64)0x1234, nullptr);
		function.addChild(ValueTree("StatementBlock"), -1, nullptr);
		root.addChild(function, -1, nullptr);
		expect(PortableAst::encodeLoweringInput(wireInput, bytes).wasOk());
		expect(PortableAst::decodeLoweringInput(bytes, decoded).wasOk());
		expect(!decoded.ast.getChild(0).hasProperty("FuncPointer"));
		expect(!mir::MirVocabularyHelpers::isNodeName("Call"));
		expect(mir::MirVocabularyHelpers::isNodeName("Loop"));
		}

		if (shouldRunTest("Descriptor transport failures never replace the caller's input"))
		{
		MemoryBlock bytes;
		mir::LoweringInput empty, preserved;
		empty.ast = ValueTree("SyntaxTree");
		preserved.ast = ValueTree("Noop");
		expect(PortableAst::encodeLoweringInput(empty, bytes).wasOk());

		for (size_t length = 0; length < bytes.getSize(); ++length)
		{
			MemoryBlock truncated(bytes.getData(), length);

			expect(PortableAst::decodeLoweringInput(truncated, preserved).failed());
			expect(preserved.ast.hasType("Noop"));
		}

		expect(PortableAst::decodeLoweringInput(bytes, preserved).wasOk());
		auto goodBytes = bytes;

		empty.externalObjects.emplace("void Host::call()", reinterpret_cast<void*>((uintptr_t)0x1234));
		ValueTree call("FunctionCall");

		call.setProperty("Signature", "void Host::call()", nullptr);
		empty.ast.addChild(call, -1, nullptr);
		expect(PortableAst::encodeLoweringInput(empty, bytes).failed());
		expect(bytes == goodBytes);
		empty.externalObjects.clear();
		empty.ast.removeAllChildren(nullptr);
		mir::LoweringInitialiser pointer;
		pointer.type = Types::ID::Pointer;
		pointer.value = VariableStorage(reinterpret_cast<void*>((uintptr_t)0x1234));
		empty.initialisers["raw"].add(pointer);
		expect(PortableAst::encodeLoweringInput(empty, bytes).failed());
		expect(bytes == goodBytes);
		}
	}
};

} // namespace mir_runtime
} // namespace snex
