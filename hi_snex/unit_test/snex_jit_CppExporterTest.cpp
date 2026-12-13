#include "snex_jit_CppExporterTest.h"
/*  ===========================================================================
*
*   This file is part of HISE.
*   Copyright 2016 Christoph Hart
*
*   HISE is free software: you can redistribute it and/or modify
*   it under the terms of the GNU General Public License as published by
*   the Free Software Foundation, either version 3 of the License, or
*   (at your option any later version.
*
*   HISE is distributed in the hope that it will be useful,
*   but WITHOUT ANY WARRANTY; without even the implied warranty of
*   MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
*   GNU General Public License for more details.
*
*   You should have received a copy of the GNU General Public License
*   along with HISE.  If not, see <http://www.gnu.org/licenses/>.
*
*   Commercial licences for using HISE in an closed source project are
*   available on request. Please visit the project's website to get more
*   information about commercial licencing:
*
*   http://www.hartinstruments.net/hise/
*
*   HISE is based on the JUCE library,
*   which also must be licenced for commercial applications:
*
*   http://www.juce.com
*
*   ===========================================================================
*/

namespace snex {
using namespace hise;
using namespace juce;
using namespace scriptnode;

void CppExporterTest::testURI()
{
	if (!shouldRunTest("JitExpression compiler progress uses URI diagnostics"))
		return;

	UriLocation ul;
	ul.processorId = simpleLogger.getUriProcessorId();
	ul.uri = "test";

	JitExpression expression("input + 1.0", ul, &simpleLogger);
	expect(expression.isValid(), "expression compiles");
}

void CppExporterTest::testSimpleBackend()
{
	if (!shouldRunTest("simple backend tests"))
		return;

	BackendCollection simple_test = compileBackends("simple_test",
		"int main() { return 12; }");

	expectBackendParity(simple_test);
	expectSameResult(simple_test, "main", 12, {});

	BackendCollection simple_test2 = compileBackends("simple_test2",
		"int some(int input) { return input + 5; } int main(int input) { return some(input*2); }");

	expectBackendParity(simple_test2);
	expectSameResult(simple_test2, "main", 13, { var(4) });
}

void CppExporterTest::testRootCallableParity()
{
	/** Setup: Root constexpr functions are visible to JIT, interpreter and SNOB callers.
	*  Scenario: Fold a constant call while calling the same functions through the host API.
	*  Expected: Constant results and runtime arguments agree across all backends.
	*/
	if (!shouldRunTest("constexpr-root-callable-parity"))
		return;

	auto compiled = compileBackends("constexpr_root_callable", R"(
			static constexpr int getSize(int input) { return Math.max(12, input); }
			static constexpr int Size = getSize(19);
			static constexpr bool isPolyphonic() { return true; }
			static constexpr int getFixedSize() { return Size; }
			int main(int input) { return getFixedSize() + getSize(input); }
		)");

	expectNoBackendError(compiled);
	expectBackendParity(compiled);
	expectSameResult(compiled, "getSize", 19, { var(19) });
	expectSameResult(compiled, "getSize", 12, { var(3) });
	expectSameResult(compiled, "getFixedSize", 19, {});
	expectSameResult(compiled, "isPolyphonic", 1, {});
	expectSameResult(compiled, "main", 38, { var(19) });
}

void CppExporterTest::testNonConstantError()
{
	/** Setup: A required constant calls a constexpr function with a runtime-only argument.
	*  Scenario: Compile across all backends with a random value as the argument.
	*  Expected: Compilation reports the constexpr call as nonconstant at the call site.
	*/
	if (shouldRunTest("constexpr-nonconstant-argument-error"))
	{
		auto invalid = compileBackends("constexpr_invalid", R"(
				static constexpr int getSize(int input) { return Math.max(12, input); }
				constexpr int Size = getSize((int)Math.random());
				int main(int input) { return Size; }
			)", {}, false, 0, true);

		for (const auto& error : invalid.getBackendErrors())
		{
			expect(error.second.failed(), error.first.toString() + " rejects nonconstant argument");
			expect(error.second.getErrorMessage().contains("getSize cannot be evaluated at compile time"),
				error.first.toString() + " identifies the failing constexpr call");
		}
	}

	/** Setup: A required constexpr return depends on a runtime random value.
	*  Scenario: Call the function with a constant argument from a constant initializer.
	*  Expected: Compilation names the function whose body cannot be folded.
	*/
	if (shouldRunTest("constexpr-nonconstant-body-error"))
	{
		auto invalid = compileBackends("constexpr_body_invalid", R"(
				static constexpr int getSize(int input) { return input + (int)Math.random(); }
				constexpr int Size = getSize(19);
				int main(int input) { return Size; }
			)", {}, false, 0, true);

		for (const auto& error : invalid.getBackendErrors())
		{
			expect(error.second.failed(), error.first.toString() + " rejects nonconstant body");
			expect(error.second.getErrorMessage().contains("getSize cannot be evaluated at compile time"),
				error.first.toString() + " identifies the failing constexpr body");
		}
	}
}

void CppExporterTest::testMetaFactory()
{
	/** Setup: Shared callback and parameter transformers on all meta-factory backends.
	*  Scenario: Compile one template node for JIT, interpreter and SNOB.
	*  Expected: Every backend exposes the wrapped channel and parameter functions.
	*/
	if (!shouldRunTest("Meta factory shares code transformers across backends"))
		return;

	CodeTransformer::List transforms;
	transforms.add(ScriptnodeCallbacks::createCodeTransformer("WrappedNode", 1, 2));
	transforms.add(ScriptnodeCallbacks::createParameterTransformer("WrappedNode", 1, 3));

	const String code = R"(
			template <int NV> struct WrappedNode
			{
				void reset() {}
				void prepare(PrepareSpecs ps) {}
				void handleHiseEvent(HiseEvent& e) {}
				template <int C> void process(ProcessData<C>& d) {}
				template <int C> void processFrame(span<float, C>& d) {}
				template <int P> void setParameter(double value) {}
			};
		)";
	{
		GlobalScope probeScope;
		for (auto transformer : transforms)
			probeScope.registerCodeTransformer(transformer);
		Compiler probeCompiler(probeScope);
		String transformedCode = code;
		probeScope.transformCode(probeCompiler, transformedCode);
		expect(transformedCode.indexOf("void process(") != transformedCode.lastIndexOf("void process("),
			"overloaded process wrappers generated");
		expect(transformedCode.indexOf("void processFrame(") != transformedCode.lastIndexOf("void processFrame("),
			"overloaded processFrame wrappers generated");
	}
	auto wrapped = compileBackends("WrappedNode", code, {}, true, 3);
	expectNoBackendError(wrapped);
	expectEquals<int>(wrapped.backends.size(), 3);
	for (const auto& backend : wrapped.backends)
	{
		SnexCallableObjectBase::CallWrapper wrapper;
		wrapper.setObject(backend.second);
		expect(wrapper.getScriptnodeParameterCallback(2)->f != nullptr,
			backend.first.toString() + " parameter callback");
		expectEquals(wrapper.getChannelConfigMask(), scriptnode::StaticNodeProperties::ChannelMask::MonoStereoMask,
			backend.first.toString() + " channel callbacks");
	}
}

void CppExporterTest::testChannelConfig()
{
	using CM = scriptnode::StaticNodeProperties::ChannelMask;

	/** Setup: Representative fixed, dynamic and type-template callbacks on all factory backends.
	*  Scenario: Compile each node via JIT, interpreter and SNOB.
	*  Expected: Portable export and load preserve the same channel mask as live compilation.
	*/
	struct BackendChannelCase
	{
		const char* name;
		const char* process;
		const char* frame;
		CM mask;
	};
	const BackendChannelCase backendCases[] = {
		{ "mono", "void process(ProcessData<1>& d) {}", "void processFrame(span<float, 1>& d) {}", CM::MonoMask },
		{ "dynamic", "void process(ProcessDataDyn& d) {}", "void processFrame(dyn<float>& d) {}", CM::DynamicMask },
		{ "type template", "template <typename T> void process(T& d) {}",
		"template <typename T> void processFrame(T& d) {}", CM::AllMask }
	};
	for (const auto& test : backendCases)
	{
		if (shouldRunTest(String("Meta factory channel configuration: ") + test.name))
		{
			String source = "template <int NV> struct ChannelNode { "
				"void reset() {} void prepare(PrepareSpecs ps) {} void handleHiseEvent(HiseEvent& e) {} ";
			source << test.process << " " << test.frame << " };";
			auto wrapped = compileBackends("ChannelNode", source, {}, true);
			expectNoBackendError(wrapped);
			expectEquals<int>((int)wrapped.backends.size(), 3);
			for (const auto& backend : wrapped.backends)
			{
				SnexCallableObjectBase::CallWrapper wrapper;
				wrapper.setObject(backend.second);
				expectEquals(wrapper.getChannelConfigMask(), test.mask,
					backend.first.toString() + " channel callbacks");
			}
		}
	}
}

void CppExporterTest::testCallbacks()
{
	if (shouldRunTest("full callbacks"))
	{
		String code;
		String nl = "\n";

		code << "float sr = 0.0f;" << nl;
		code << "void reset() {};" << nl;
		code << "void prepare(PrepareSpecs ps) { sr = (float)ps.sampleRate; };" << nl;
		code << "void process(ProcessData<1>& pd) {};" << nl;
		code << "void process(ProcessData<2>& pd) {};" << nl;
		code << "void process(ProcessDataDyn& pd) {};" << nl;
		code << "void processFrame(span<float, 1>& sd) { sd[0] = sr; };" << nl;
		code << "void processFrame(span<float, 2>& sd) { sd[0] = sr; };" << nl;
		code << "void processFrame(dyn<float>& sd) { sd[0] = sr; };" << nl;
		code << "void handleHiseEvent(HiseEvent& e) {};" << nl;
		code << "int handleModulation(double& e) { return 1; };" << nl;
		code << "void setExternalData(const ExternalData& ed, int index) {}" << nl;

		BackendCollection fullCallbacks = compileBackends("full_callbacks", code, {}, false, 0, false, true);

		expectBackendParity(fullCallbacks);
		expectNoBackendError(fullCallbacks);

		std::map<Identifier, scriptnode::SnexCallableObjectNode> nodes;

		for (const auto& cb : fullCallbacks.backends)
		{
			nodes[cb.first].setObject(cb.second);
		}

		PrepareSpecs ps;
		ps.sampleRate = 44100.0;

		for (auto& n : nodes)
		{
			span<float, 2> data = { 1.0f };
			n.second.prepare(ps);
			n.second.processFrame(data);
			expectEquals<int>((int)data[0], 44100, n.first + " processFrame");
		}
	}

	if (shouldRunTest("only dyn callbacks"))
	{
		String code;
		String nl = "\n";

		code << "float sr = 0.0f;" << nl;
		code << "void reset() {};" << nl;
		code << "void prepare(PrepareSpecs ps) { sr = (float)ps.sampleRate; };" << nl;
		code << "void process(ProcessDataDyn& pd) {};" << nl;
		code << "void processFrame(dyn<float>& sd) { sd[0] = sr; };" << nl;
		code << "void handleHiseEvent(HiseEvent& e) {};" << nl;
		code << "int handleModulation(double& e) { return 1; };" << nl;
		code << "void setExternalData(const ExternalData& ed, int index) {}" << nl;

		BackendCollection onlyDyn = compileBackends("onlyDyn", code, {}, false, 0, false, true);

		SnexCallableObjectNode n;

		expectEquals<int>((int)onlyDyn.backends.size(), 3, "all backends compiled");

		for (auto b : onlyDyn.backends)
		{
			n.setObject(b.second);
			expectEquals(scriptnode::StaticNodeProperties::ChannelMask::DynamicMask,
				n.getChannelConfigMask(), b.first.toString() + " channel mask not dyn");
		}

		expectBackendParity(onlyDyn);
		expectNoBackendError(onlyDyn);
	}

	if (shouldRunTest("report missing callbacks"))
	{
		String code;
		String nl = "\n";

		code << "float sr = 0.0f;" << nl;
		code << "void reset() {};" << nl;
		code << "void process(ProcessData<1>& pd) {};" << nl;
		code << "void process(ProcessData<2>& pd) {};" << nl;
		code << "void process(ProcessDataDyn& pd) {};" << nl;
		code << "void processFrame(span<float, 1>& sd) { sd[0] = sr; };" << nl;
		code << "void processFrame(span<float, 2>& sd) { sd[0] = sr; };" << nl;
		code << "void processFrame(dyn<float>& sd) { sd[0] = sr; };" << nl;
		code << "void handleHiseEvent(HiseEvent& e) {};" << nl;
		code << "int handleModulation(double& e) { return 1; };" << nl;
		code << "void setExternalData(const ExternalData& ed, int index) {}" << nl;

		BackendCollection missingPrepare = compileBackends("missingPrepare", code, {}, false, 0, true, true);

		expectBackendParity(missingPrepare);

		expectBackendError(missingPrepare, "interpreter", "missing scriptnode callbacks: prepare ");
		expectBackendError(missingPrepare, "jit", "missing scriptnode callbacks: prepare ");
		expectBackendError(missingPrepare, "snob", "missing scriptnode callbacks: prepare ");
	}
}

void CppExporterTest::testProcessDataParity()
{
	if (!shouldRunTest("process data parity"))
		return;

	String code;
	String nl = "\n";

	String pdCheck;
	pdCheck << R"(numSamples = pd.getNumSamples();
						numChannels = pd.getNumChannels();
						block b = pd[0];
						blockLength = b.size();
						auto eventData = pd.toEventData();
						allSamples = 0;

						for(auto ch: pd)
						{
							for(auto& s: pd.toChannelData(ch))
								allSamples++;
						})";

	code << "int numSamples = 0;" << nl;
	code << "int numChannels = 0;" << nl;
	code << "int blockLength = 0;" << nl;
	code << "int allSamples = 0;" << nl;
	code << "void reset() { numSamples = 0; numChannels = 0; blockLength = 0; allSamples = 0; };" << nl;
	code << "void prepare(PrepareSpecs ps) {};" << nl;
	code << "void process(ProcessData<1>& pd) { " << pdCheck << "};" << nl;
	code << "void process(ProcessData<2>& pd) { " << pdCheck << "};" << nl;
	code << "void process(ProcessDataDyn& pd) { " << pdCheck << "};" << nl;
	code << "void processFrame(span<float, 1>& sd) {};" << nl;
	code << "void processFrame(span<float, 2>& sd) {};" << nl;
	code << "void processFrame(dyn<float>& sd) {};" << nl;
	code << "void handleHiseEvent(HiseEvent& e) {};" << nl;
	code << "int handleModulation(double& e) { return 1; };" << nl;
	code << "void setExternalData(const ExternalData& ed, int index) {}" << nl;
	code << "int getNumSamples() { return numSamples; }" << nl;
	code << "int getNumChannels() { return numChannels; }" << nl;
	code << "int getBlockLength() { return blockLength; }" << nl;
	code << "int getTotalSamples() { return allSamples; }" << nl;

	BackendCollection pdparity = compileBackends("ProcessData parity", code, {}, false, 0, false, true);

	expectBackendParity(pdparity);
	expectNoBackendError(pdparity);

	for (auto b : pdparity.backends)
	{
		scriptnode::SnexCallableObjectNode node;
		node.setObject(b.second);

		PrepareSpecs ps;
		ps.sampleRate = 44100.0;
		ps.blockSize = 128;

		float* ptrs[3] = { nullptr, nullptr, nullptr };

		for (int i = 1; i < 4; i++)
		{
			ps.numChannels = i;
			node.prepare(ps);

			int totalNumSamples = ps.numChannels * ps.blockSize;

			heap<float> storage;
			storage.setSize(totalNumSamples);

			for (int c = 0; c < i; c++)
				ptrs[c] = storage.begin() + c * ps.blockSize;

			ProcessDataDyn dyn(ptrs, ps.blockSize, i);
			node.process(dyn);

			auto numSamples = (int)b.second->call("getNumSamples", var::NativeFunctionArgs(var(), nullptr, 0));
			auto numChannels = (int)b.second->call("getNumChannels", var::NativeFunctionArgs(var(), nullptr, 0));
			auto blockLength = (int)b.second->call("getBlockLength", var::NativeFunctionArgs(var(), nullptr, 0));
			auto ts = (int)b.second->call("getTotalSamples", var::NativeFunctionArgs(var(), nullptr, 0));

			expectEquals(numSamples, ps.blockSize, "blocksize mismatch");
			expectEquals(numChannels, ps.numChannels, "numChannels mismatch");
			expectEquals(blockLength, ps.blockSize, "blockLength mismatch");
			expectEquals(totalNumSamples, ts, "total count mismatch");
		}
	}
}

void CppExporterTest::testArgumentSlots()
{
	if (shouldRunTest("Three argument slots across backends"))
	{
		String code = "int main(int a, int b, int c) { return a + b + c; }";
		BackendCollection allArgumentSlots = compileBackends("allArgumentSlots", code);
		expectBackendParity(allArgumentSlots);

		var args[3];
		args[0] = 1;
		args[1] = 2;
		args[2] = 3;

		auto jv = (int)allArgumentSlots.backends["jit"]->call("main", var::NativeFunctionArgs(var(), args, 3));
		expectEquals(jv, 6, "jit not using all 3 function parameters");
		auto sv = (int)allArgumentSlots.backends["snob"]->call("main", var::NativeFunctionArgs(var(), args, 3));
		expectEquals(sv, 6, "snob not using all 3 function parameters");
		auto iv = (int)allArgumentSlots.backends["interpreter"]->call("main", var::NativeFunctionArgs(var(), args, 3));
		expectEquals(iv, 6, "interpreter not using all 3 function parameters");
	}

	if (shouldRunTest("Mixed argument slots across backends"))
	{
		String code = "double main(int a, float b, double c) { return a + b + c; }";
		BackendCollection mixedArgumentSlots = compileBackends("mixedArgumentSlots", code);
		expectBackendParity(mixedArgumentSlots);

		var args[3] = { 1, 2.0, 3.0 };
		for (auto backend : mixedArgumentSlots.backends)
		{
			auto value = (double)backend.second->call("main", var::NativeFunctionArgs(var(), args, 3));
			expectWithinAbsoluteError(value, 6.0, 0.0001, backend.first.toString() + " mixed argument slots");
		}
	}

	if (shouldRunTest("Void argument slots across backends"))
	{
		String code = "int sum = 0; void set(int a, int b, int c) { sum = a + b + c; } "
			"int main() { return sum; }";
		BackendCollection voidArgumentSlots = compileBackends("voidArgumentSlots", code);
		expectBackendParity(voidArgumentSlots);

		var args[3] = { 1, 2, 3 };
		for (auto backend : voidArgumentSlots.backends)
		{
			backend.second->call("set", var::NativeFunctionArgs(var(), args, 3));
			auto value = (int)backend.second->call("main", var::NativeFunctionArgs(var(), nullptr, 0));
			expectEquals(value, 6, backend.first.toString() + " void argument slots");
		}
	}
}

}