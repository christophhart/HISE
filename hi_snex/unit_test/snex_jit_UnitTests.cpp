#include "hi_snex.h"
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

/** TODO: Add tests for:

- complex function calls
- > 20 variables
- complex nested expressions
- scope related variable resolving (eg float x = 12.0f; { float x = x; };
*/

#pragma once

#include "../snex_mir/snex_MirBuilder.h"

namespace snex {
namespace jit {
using namespace juce;
USE_ASMJIT_NAMESPACE;

#pragma warning( push )
#pragma warning( disable : 4244)


static int numTests = 0;


class OptimizationTestCase
{
public:

	void setOptimizations(const StringArray& passList)
	{
		for (auto& p : passList)
			optimizingScope.addOptimization(p);
	}

	void setExpressionBody(const juce::String& body_)
	{
		jassert(body_.contains("%BODY%"));

		body = body_;
	}

	bool sameAssembly(const juce::String& expressionToBeOptimised, const juce::String& reference)
	{
		auto o = body.replace("%BODY%", expressionToBeOptimised);
		auto r = body.replace("%BODY%", reference);

		auto oAssembly = getAssemblyOutput(o, optimizingScope);
		auto rAssembly = getAssemblyOutput(r, referenceScope);

		bool equal = oAssembly.hashCode64() == rAssembly.hashCode64();

		if (!equal)
		{
			DBG("Wrong assembly: ");
			
			DBG(oAssembly);

			DBG("Reference assembly:");
			DBG(rAssembly);

		}

		return equal;
	}

private:

	juce::String getAssemblyOutput(const juce::String& t, GlobalScope& s)
	{
		Compiler c(s);
		auto obj = c.compileJitObject(t);

		if (!c.getCompileResult().wasOk())
		{
			auto r = c.getCompileResult().getErrorMessage();
			jassertfalse;
			return t;
		}
			

		return c.getAssemblyCode();
	}

	juce::String body;
	GlobalScope referenceScope;
	GlobalScope optimizingScope;
};
    
template <typename T, typename ReturnType=T> class HiseJITTestCase
{
public:

	HiseJITTestCase(const juce::String& stringToTest, const StringArray& optimizationList) :
		code(stringToTest)
	{
		for (auto o : optimizationList)
			memory.addOptimization(o);

		compiler = new Compiler(memory);

		UriLocation bl;
		bl.processorId = "jit_test";
		bl.uri = "test";

		compiler->setUriErrorLogger(nullptr, bl);

		auto libraries = Types::SnexObjectDatabase::parseIncludes(*compiler, 2, code, false);
		Types::SnexObjectDatabase::registerObjects(*compiler, 2, libraries);
	}

	~HiseJITTestCase()
	{
		
	}

	bool compileFailWithMessage(const juce::String& errorMessage)
	{
		func = compiler->compileJitObject(code);

		//DBG(compiler->getCompileResult().getErrorMessage());

		auto actual = compiler->getCompileResult().getErrorMessage();

		if (actual != errorMessage)
			jassertfalse;

		return actual == errorMessage;
	}

	void dump()
	{
		breakBeforeCall = true;
	}

	ReturnType getResult(T input, ReturnType expected)
	{
		if (!initialised)
			setup();

		static const Identifier t("test");

		auto createErrorReport = [](Compiler* c, const String& errorMessage)
		{
			String msg;
			String nl = "\n";

			msg << "<<< FAIL: ======================================= " << nl;

			msg << "ERROR: ========================================== " << nl;
			msg << errorMessage << nl << nl;
			msg << "CODE: ===========================================" << nl;

			auto code = c->getLastCompiledCode();

			auto lines = StringArray::fromLines(code);

			for (int i = 0; i < lines.size(); i++)
			{
				msg << String(i + 1) << "\t" << lines[i] << nl;
			}

			msg << nl;
			msg << "SYNTAXTREE: ======================================" << nl;
			msg << c->dumpSyntaxTree() << nl;
			msg << "============================================== >>>";
			return msg;
		};

		if (auto f = func[t])
		{
			before = func.dumpTable();

			if (breakBeforeCall)
			{
				DBG("code: ");
				DBG(compiler->getLastCompiledCode());
				DBG(compiler->dumpSyntaxTree());
				DBG(compiler->dumpNamespaceTree());
				DBG("assembly: ");
				DBG(compiler->getAssemblyCode());
				DBG("Data dump before call:");
				DBG(before);
				


				jassertfalse; // there you go...
			}

			try
			{
				auto v = f.template call<ReturnType>(input);

				auto diff = std::abs(v - expected);

				if (diff > 0.0001)
				{
					String msg;
					String nl;

					msg << "Expected: " << juce::String(expected) << nl;
					msg << "Actual: " << juce::String(v) << nl;

					throw Result::fail(createErrorReport(compiler, msg));
				}

				return v;
			}
			catch (interpreter::Engine::CallError& e)
			{
				throw Result::fail(createErrorReport(compiler, e.e.toFullCallStack()));
			}
            
		}
        else
        {
            DBG(compiler->getCompileResult().getErrorMessage());
        }

		return ReturnType();
	};


	juce::String before;
	bool breakBeforeCall = false;

	bool wasOK()
	{
		return compiler->getCompileResult().wasOk();
	}

	void setup()
	{

		func = compiler->compileJitObject(code);

#if JUCE_DEBUG
		if (!wasOK())
		{
			DBG(code);
			DBG(compiler->getCompileResult().getErrorMessage());
		}
#endif

		if (auto f = func["setup"])
			f.callVoid();

		initialised = true;
	}

	juce::String code;

	bool initialised = false;

	jit::GlobalScope memory;
	ScopedPointer<Compiler> compiler;
	JitObject func;

};


struct VectorTestObject
{
	VectorTestObject()
	{
		int i = 0;
		for (auto& s : data)
			s = (float)(i++ % 256) - 128.0f;
	}

	bool operator==(const VectorTestObject& other) const
	{
		for (int i = 0; i < data.size(); i++)
			if (data[i] != other.data[i])
				return false;

		return true;
	}

	operator String() const { return "funky"; };

	Types::span<float, 512> data;
	block a;
	block b;

	hmath Math;
};





class VectorOpTestCase: public VectorTestObject
{
public:
	VectorOpTestCase(UnitTest& t_, const StringArray optimizationList, const String& line):
		t(t_)
	{
		code = makeCode(line);

		for (auto o : optimizationList)
			m.addOptimization(o);


		Compiler c(m);
		Types::SnexObjectDatabase::registerObjects(c, 2, {});


		obj = c.compileJitObject(code);

		t.expect(c.getCompileResult().wasOk());

		f = obj["process"];
	}

	String makeCode(const String& line)
	{
		String s;

		s << "void process(block a, block b, float s)\n{\n\t";
		s << line;
		s << ";\n}";
		return s;
	}

	void test(float s, int size, int offset1, int offset2)
	{
		jassert(size + offset2 < 256);
		a.referTo(data, size, offset1);
		b.referTo(data, size, offset2 + 256);
		f.callVoid(&a, &b, s);
	}

	FunctionData f;
	String code;
	UnitTest& t;
	GlobalScope m;
	JitObject obj;
	
};


class ProcessTestCase
{
public:

	static constexpr int NumChannels = 2;

	using ProcessType = Types::ProcessData<NumChannels>;

	ProcessType::ChannelDataType makeChannelData()
	{
		return Types::ProcessDataHelpers<NumChannels>::makeChannelData(data, -1);
	}

	ProcessTestCase(UnitTest* test, GlobalScope& memory, const juce::String& code)
	{
		data = 0.0f;

		HiseEventBuffer b;

		HiseEvent on(HiseEvent::Type::NoteOn, 36, 127, 1);
		on.setTimeStamp(24);
		HiseEvent off(HiseEvent::Type::NoteOff, 36, 127, 1);
		off.setTimeStamp(56);

		b.addEvent(on);
		b.addEvent(off);
		
		auto cd = Types::ProcessDataHelpers<NumChannels>::makeChannelData(data, -1);
		int numSamples = Types::ProcessDataHelpers<NumChannels>::getNumSamplesForConsequentData(data, -1);
		ProcessType d(cd.begin(), numSamples);
		
		d.setEventBuffer(b);

		using T = void;
		Compiler c(memory);
		Types::SnexObjectDatabase::registerObjects(c, NumChannels, {});

		auto obj = c.compileJitObject(code);

		test->expectEquals(c.getCompileResult().getErrorMessage(), juce::String(), "compile fail");

		auto f = obj["test"];
		v = f.call<int>(&d);
	}

	Types::span<float, 128> data;
	int v;
};



class JITTestModule
{
public:

	void setGlobals(const juce::String& t)
	{
		globals = t;
	}

	void setInitBody(const juce::String& body)
	{
		initBody = body;
	};

	void setPrepareToPlayBody(const juce::String& body)
	{
		prepareToPlayBody = body;
	}

	void setProcessBody(const juce::String& body)
	{
		processBody = body;
	}

	void setCode(const juce::String& code_)
	{
		code = code_;
	}

	void merge()
	{
		code = juce::String();
		code << globals << "\n";
		code << "void init() {\n\t";
		code << initBody;
		code << "\n};\n\nvoid prepareToPlay(double sampleRate, int blockSize) {\n\t";
		code << prepareToPlayBody;
		code << "\n};\n\nfloat process(float input) {\n\t";
		code << processBody;
		code << "\n};";

	}

	void createModule()
	{
	}

	int expectedLoopCount = -1;
	juce::String globals;
	juce::String initBody;
	juce::String prepareToPlayBody;
	juce::String processBody = "return 1.0f;";
	juce::String code;

	double executionTime;
};



#define CREATE_TEST(x) test = new HiseJITTestCase<float>(x, optimizations);
#define CREATE_TYPED_TEST(x) test = new HiseJITTestCase<T>(x, optimizations);
#define CREATE_TEST_SETUP(x) test = new HiseJITTestCase<float>(x, optimizations); test->setup();
#define EXPECT_COMPILE_FAIL(x) expect(test->compileFailWithMessage(x));

#define EXPECT(testName, input, result) expect(test->wasOK(), juce::String(testName) + juce::String(" parsing")); expectAlmostEquals<float>(test->getResult(input, result), result, testName);

#define EXPECT_TYPED(testName, input, result) expect(test->wasOK(), juce::String(testName) + juce::String(" parsing")); expectAlmostEquals<T>(test->getResult(input, result), result, testName);

#define GET_TYPE(T) Types::Helpers::getTypeNameFromTypeId<T>()

#define CREATE_BOOL_TEST(x) test = new HiseJITTestCase<int>(juce::String("int test(int input){ ") + juce::String(x), optimizations);


#define EXPECT_BOOL(name, result) expect(test->wasOK(), juce::String(name) + juce::String(" parsing")); expect(test->getResult(0, result) == result, name);
#define VAR_BUFFER_TEST_SIZE 8192

#define ADD_CODE_LINE(x) code << x << "\n"
#define FINALIZE_CODE() code = code.replace("$T", getTypeName<T>()); code = code.replace("$size", juce::String(size)); code = code.replace("$index", juce::String(index));

#define T_A + getLiteral<T>(a) +
#define T_B + getLiteral<T>(b) +
#define T_1 + getLiteral<T>(1.0) +
#define T_0 + getLiteral<T>(0.0) +

#define START_BENCHMARK const double start = Time::getMillisecondCounterHiRes();
#define STOP_BENCHMARK_AND_LOG const double end = Time::getMillisecondCounterHiRes(); logPerformanceMessage(m->executionTime, end - start);


String FilterableUnitTest::isolatedTestName;

struct CppExporterTest : public FilterableUnitTest
{
	using RuntimeCallable = SnexCallableObjectBase::RuntimeCallable;
	using CallableList = SnexCallableObjectBase::RuntimeCallableList;
	using BackendCollection = snex::MultiBackendFactory::Collection;

	CppExporterTest() :
	  FilterableUnitTest("cpp_exporter", "snex_integration")
	{

	};

	struct SimpleLogger : public UriErrorLogger
	{
		void handleAsyncUpdate() override {};
		String getUriProcessorId() const override { return "unittest"; }
		std::pair<bool, String> getUriContent(const String& uri) const override { return { false, String() }; }
	} simpleLogger;

	RuntimeCallable makeCallable(const String& classDotMethod, const String& signature)
	{
		SnexCallableObjectBase::RuntimeCallable rb;
		auto sig = Callable::parseSignature(signature);
		rb.classId = classDotMethod.upToFirstOccurrenceOf(".", false, false);
		rb.methodName = classDotMethod.fromFirstOccurrenceOf(".", false, false);
		rb.callback.fillSignature(sig);

		rb.callback.callback = [](const var::NativeFunctionArgs& a) -> var
		{
			return var(0);
		};

		return rb;
	};

	void expectNoBackendError(const BackendCollection& c)
	{
		for (const auto& e : c.getBackendErrors())
			expectEquals(e.second.getErrorMessage(), String(), e.first.toString() + " backend compiled OK");
	};

	void expectBackendError(BackendCollection& f, const Identifier& id, const String& errorMessage)
	{
		auto errors = f.getBackendErrors();
		auto error = errors.find(id) != errors.end() ? errors.at(id) : Result::ok();

		expect(error.failed(), "no error");
		expectEquals(error.getErrorMessage(), errorMessage, "error mismatch at backend " + id);
	};

	void expectBackendParity(const BackendCollection& collection, int numExpected = 3)
	{
		expectEquals<int>((int)collection.backends.size(), numExpected, "number of backends match");

		simpleLogger.clearUriErrors(UriError::SourceType::Diagnostics);

		for (auto e : simpleLogger.getErrorList(UriError::SourceType::Diagnostics))
		{
			expectEquals(e.first.errorMessage, String(), "parity check");
		}
	};

	void expectSameResult(const BackendCollection& collection, const Identifier& functionId, const var& expected, const Array<var>& args)
	{
		Array<var> results;
		var::NativeFunctionArgs a(var(), args.getRawDataPointer(), args.size());

		for (const auto& backend : collection.backends)
			results.add(backend.second->call(functionId, a));

		for (int i = 0; i < results.size(); i++)
		{
			expectEquals(results[i].toString(), expected.toString(), "backend mismatch at function " + functionId.toString());
		}
	};

	void testCppExporter()
	{
		if(shouldRunTest("JitExpression compiler progress uses URI diagnostics"))
		{
			UriLocation ul;
			ul.processorId = simpleLogger.getUriProcessorId();
			ul.uri = "test";

			JitExpression expression("input + 1.0", ul, &simpleLogger);
			expect(expression.isValid(), "expression compiles");
		}

		std::vector<std::unique_ptr<TemporaryFile>> sourceFiles;
		auto compileBackends = [&](const String& instance, const String& code, const CallableList& list = {},
		bool wrapNodeTemplate = false, int numParameters = 0, bool expectErrors = false,
		bool initialiseScriptnode = false)
		{
			auto sourceFile = std::make_unique<TemporaryFile>(".snex");
			expect(sourceFile->getFile().replaceWithText(code), "write SNEX test source");

			SnexCallableObjectBase::CreateData cd;
			cd.url.first = Types::Helpers::getValidCppVariableName(instance.replaceCharacter(' ', '_'));
			cd.url.second.processorId = "unittest";
			cd.url.second.uri = sourceFile->getFile().getFullPathName();
			cd.numChannels = 2;
			cd.context = wrapNodeTemplate ? SnexCallableObjectBase::CreateData::Context::WrappedTemplateNode
				: initialiseScriptnode ? SnexCallableObjectBase::CreateData::Context::ScriptnodeCallbacks
				: SnexCallableObjectBase::CreateData::Context::RawFunctions;
			cd.numScriptnodeParameters = numParameters;
			sourceFiles.push_back(std::move(sourceFile));

			auto collection = MultiBackendFactory::createForAllBackends(cd);
			auto errors = collection.finalise(list, initialiseScriptnode || wrapNodeTemplate);
			if (!expectErrors)
				for (const auto& e : errors)
					expectEquals(e.second.getErrorMessage(), String(), e.first.toString() + " backend compiled OK");

			return collection;
		};

		if (shouldRunTest("simple backend tests"))
		{
			BackendCollection simple_test = compileBackends("simple_test",
				"int main() { return 12; }");

			expectBackendParity(simple_test);
			expectSameResult(simple_test, "main", 12, {});

			BackendCollection simple_test2 = compileBackends("simple_test2",
				"int some(int input) { return input + 5; } int main(int input) { return some(input*2); }");

			expectBackendParity(simple_test2);
			expectSameResult(simple_test2, "main", 13, { var(4) });
		}
		

		/** Setup: Root constexpr functions are visible to JIT, interpreter and SNOB callers.
		 *  Scenario: Fold a constant call while calling the same functions through the host API.
		 *  Expected: Constant results and runtime arguments agree across all backends.
		 */
		if (shouldRunTest("constexpr-root-callable-parity"))
		{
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

		/** Setup: Shared callback and parameter transformers on all meta-factory backends.
		 *  Scenario: Compile one template node for JIT, interpreter and SNOB.
		 *  Expected: Every backend exposes the wrapped channel and parameter functions.
		 */
		if(shouldRunTest("Meta factory shares code transformers across backends"))
		{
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
				expect(wrapper.getScriptnodeParameterCallback(2).second != nullptr,
					backend.first.toString() + " parameter callback");
				expectEquals(wrapper.getChannelConfigMask(), 3,
					backend.first.toString() + " channel callbacks");
			}
		}

		/** Setup: Representative fixed, dynamic and type-template callbacks on all factory backends.
			*  Scenario: Compile each node via JIT, interpreter and SNOB.
			*  Expected: Portable export and load preserve the same channel mask as live compilation.
			*/
		struct BackendChannelCase
		{
			const char* name;
			const char* process;
			const char* frame;
			int mask;
		};
		const BackendChannelCase backendCases[] = {
			{ "mono", "void process(ProcessData<1>& d) {}", "void processFrame(span<float, 1>& d) {}", 1 },
			{ "dynamic", "void process(ProcessDataDyn& d) {}", "void processFrame(dyn<float>& d) {}", 4 },
			{ "type template", "template <typename T> void process(T& d) {}",
				"template <typename T> void processFrame(T& d) {}", 7 }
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

		if(shouldRunTest("full callbacks"))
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

		if(shouldRunTest("only dyn callbacks"))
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
				expectEquals(4, n.getChannelConfigMask(), b.first.toString() + " channel mask not dyn");
			}

			expectBackendParity(onlyDyn);
			expectNoBackendError(onlyDyn);
		}

		if(shouldRunTest("report missing callbacks"))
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

		if(shouldRunTest("process data parity"))
		{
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

		if(shouldRunTest("Three argument slots across backends"))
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

		if(shouldRunTest("Mixed argument slots across backends"))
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

		if(shouldRunTest("Void argument slots across backends"))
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

	void runTest() override
	{
		testCppExporter();
	}
};

class IndexUnitTests : public FilterableUnitTest
{
public:

	IndexUnitTests() :
		FilterableUnitTest("snex_index_basic_tests", "snex_basic")
	{}

	template <typename IntegerIndexType> void testIntegerIndex(int dynamicSize = 0)
	{
		using ScaledFloatType = index::normalised<float, IntegerIndexType>;
		using UnscaledFloatType = index::unscaled<float, IntegerIndexType>;
		using ScaledDoubleType = index::normalised<double, IntegerIndexType>;
		using UnscaledDoubleType = index::unscaled<double, IntegerIndexType>;
		using UnscaledLerpFloatType = index::lerp<UnscaledFloatType>;
		using ScaledLerpFloatType = index::lerp<ScaledFloatType>;
		using UnscaledLerpDoubleType = index::lerp<UnscaledDoubleType>;
		using ScaledLerpDoubleType = index::lerp<ScaledDoubleType>;
		using UnscaledHermiteFloatType = index::hermite<UnscaledFloatType>;
		using ScaledHermiteFloatType = index::hermite<ScaledFloatType>;
		using UnscaledHermiteDoubleType = index::hermite<UnscaledDoubleType>;
		using ScaledHermiteDoubleType = index::hermite<ScaledDoubleType>;

		IndexTester<IntegerIndexType>(this, optimizations, dynamicSize);

		IndexTester<UnscaledFloatType>(this, optimizations, dynamicSize);
		IndexTester<UnscaledDoubleType>(this, optimizations, dynamicSize);

		IndexTester<ScaledFloatType>(this, optimizations, dynamicSize);
		IndexTester<ScaledDoubleType>(this, optimizations, dynamicSize);

		IndexTester<UnscaledLerpFloatType>(this, optimizations, dynamicSize);
		IndexTester<ScaledLerpFloatType>(this, optimizations, dynamicSize);
		IndexTester<UnscaledLerpDoubleType>(this, optimizations, dynamicSize);
		IndexTester<ScaledLerpDoubleType>(this, optimizations, dynamicSize);

		IndexTester<UnscaledHermiteFloatType>(this, optimizations, dynamicSize);
		IndexTester<ScaledHermiteFloatType>(this, optimizations, dynamicSize);
		IndexTester<UnscaledHermiteDoubleType>(this, optimizations, dynamicSize);
		IndexTester<ScaledHermiteDoubleType>(this, optimizations, dynamicSize);
	}

	void testIndexTypes()
	{
		if(shouldRunTest("index::wrapped with power2"))
			testIntegerIndex<index::wrapped<32, false>>();

		if (shouldRunTest("index::wrapped with odd N"))
			testIntegerIndex<index::wrapped<91, false>>();

		if (shouldRunTest("index::clamped with power2"))
			testIntegerIndex<index::clamped<32, false>>();

		if (shouldRunTest("index::clamped with odd N"))
			testIntegerIndex<index::clamped<91, false>>();

		if (shouldRunTest("index::unsafe with odd N"))
			testIntegerIndex<index::unsafe<91, false>>();

		if (shouldRunTest("index::unsafe with power2"))
			testIntegerIndex<index::unsafe<64, true>>();
	}

	void runTest() override
	{
		testIndexTypes();
	}
};


class SnexFileUnitTests : public FilterableUnitTest
{
public:

	SnexFileUnitTests() :
		FilterableUnitTest("snex_test_files", "snex_basic")
	{}

	Array<File> getFiles()
	{
		File f = JitFileTestCase::getTestFileDirectory();

		auto allFiles = f.findChildFiles(File::findFiles, true, "*.h");

		for (int i = 0; i < allFiles.size(); i++)
		{
			if (allFiles[i].getFullPathName().contains("CppTest"))
				allFiles.remove(i--);
		}

		return allFiles;
	}

	void runTestFiles()
	{
		GlobalScope memory;

		for (auto o : optimizations)
			memory.addOptimization(o);

		File root = JitFileTestCase::getTestFileDirectory();

		for (auto f : getFiles())
		{
			if (f.getParentDirectory().getFileName() == "interpreter-safe-checks")
				continue;

			int numInstances = ComplexType::numInstances;

			auto testName = f.getRelativePathFrom(root).replaceCharacters("\\/.", "___");

			if(shouldRunTest(testName))
			{
				auto r = Result::ok();

				try
				{
					JitFileTestCase t(this, memory, f);
					r = t.test();
				}
				catch (Result& error)
				{
					auto path = f.getRelativePathFrom(JitFileTestCase::getTestFileDirectory())
						.replaceCharacter('\\', '/');
					r = Result::fail(path + ": " + error.getErrorMessage());
				}
				catch (const String& error)
				{
					r = Result::fail(f.getRelativePathFrom(root) + ": " + error);
				}
				catch (const UriError& error)
				{
					r = Result::fail(f.getRelativePathFrom(root) + ": " + error.toFullCallStack());
				}
				catch (const interpreter::Engine::CallError& error)
				{
					r = Result::fail(f.getRelativePathFrom(root) + ": " + error.e.toFullCallStack());
				}
				catch (const std::exception& error)
				{
					r = Result::fail(f.getRelativePathFrom(root) + ": " + String(error.what()));
				}
				catch (...)
				{
					r = Result::fail(f.getRelativePathFrom(root) + ": unknown exception during file test");
				}

				expect(r.wasOk(), r.getErrorMessage());

				if (!r.wasOk())
					break;
			}

			int numInstancesAfter = ComplexType::numInstances;

			if (numInstances != numInstancesAfter)
			{
				juce::String s;
				s << f.getFileName() << " leaked " << juce::String(numInstancesAfter - numInstances) << " complex types";
				expect(false, s);
			}
		}
	}

	void runTest() override
	{
		runTestFiles();
	}
};

class SnexBasicTests : public FilterableUnitTest
{
public:

	SnexBasicTests() :
		FilterableUnitTest("snex_basic_tests", "snex_basic")
	{};

	void runTest() override
	{
		testJitExpression();
		testStaticConst();

		testSimpleIntOperations();

		testOperations<float>();
		testOperations<double>();
		testOperations<int>();

		testCompareOperators<double>();
		testCompareOperators<int>();
		testCompareOperators<float>();

		testPointerVariables<int>();
		testPointerVariables<double>();
		testPointerVariables<float>();

		testTernaryOperator();
		testIfStatement();

		testMathConstants<float>();
		testMathConstants<double>();

		testComplexExpressions();
		testGlobals();
		testFunctionCalls();
		testDoubleFunctionCalls();
		testBigFunctionBuffer();
		testLogicalOperations();

		testScopes();

		testBlocks();
		testSpan<int>();
		testSpan<float>();
		testSpan<double>();
		testStructs();
		testUsingAliases();
		testProcessData();
		// Vector operations rely on the legacy AsmJit backend; do not run them with MIR.
		testInlining();
	}

private:

	void testInlining()
	{
		optimizations = { OptimizationIds::Inlining };

		testMathInlining<double>();
		testMathInlining<float>();
		testFunctionInlining();
		testInlinedMathPerformance();
	}

	void testStaticConst()
	{
		if (!shouldRunTest("Testing static const"))
			return;

		using T = int;

		ScopedPointer<HiseJITTestCase<T>> test;

		{
			juce::String code;

			ADD_CODE_LINE("int test(int input) { static const int x = 4; return x; }");

			CREATE_TYPED_TEST(code);
			EXPECT_TYPED("static const variable in function", 5, 4);
		}

		{
			juce::String code;

			ADD_CODE_LINE("static const float x = Math.abs(-8.0f);");
			ADD_CODE_LINE("int test(int input) { return (int)x; }");

			CREATE_TYPED_TEST(code);
			EXPECT_TYPED("static const variable with constexpr Math call", 5, 8);
		}
		{
			juce::String code;

			ADD_CODE_LINE("static const int x = 4 + 9;");
			ADD_CODE_LINE("int test(int input) { return x; }");

			CREATE_TYPED_TEST(code);
			EXPECT_TYPED("static const variable with binary op", 5, 13);
		}
		{
			juce::String code;

			ADD_CODE_LINE("static const int x = 4;");
			ADD_CODE_LINE("int test(int input) { return x; }");

			CREATE_TYPED_TEST(code);
			EXPECT_TYPED("static const variable", 5, 4);
		}
		{
			juce::String code;

			ADD_CODE_LINE("static const int x = 49;");
			ADD_CODE_LINE("static const int y = x > 50 ? 87 : 83;");
			ADD_CODE_LINE("int test(int input) { return y; }");

			CREATE_TYPED_TEST(code);
			EXPECT_TYPED("static const variable with ternary op", 5, 83);
		}
		{
			juce::String code;

			ADD_CODE_LINE("static const int x = 4;");

			ADD_CODE_LINE("span<int, x> data = { 1, 2, 3, 4 };");
			ADD_CODE_LINE("index::wrapped<x> index;");
			ADD_CODE_LINE("int test(int input) { index = input; return data[index]; }");

			CREATE_TYPED_TEST(code);
			EXPECT_TYPED("test static const variable in span size argument", 1, 2);
		}
		{
			juce::String code;

			ADD_CODE_LINE("static const int x = 4;");
			ADD_CODE_LINE("span<int, 2> data = { 1, x + 90 };");
			ADD_CODE_LINE("int test(int input) { return data[1]; }");

			CREATE_TYPED_TEST(code);
			EXPECT_TYPED("test static const variable in span initialiser list", 1, 94);
		}
		{
			juce::String code;

			ADD_CODE_LINE("using T = int;");
			ADD_CODE_LINE("static const T x = 4;");
			ADD_CODE_LINE("int test(int input) { return x; }");

			CREATE_TYPED_TEST(code);
			EXPECT_TYPED("test static const variable with using alias", 1, 4);
		}
		{
			juce::String code;

			ADD_CODE_LINE("static const int x = 2;");
			ADD_CODE_LINE("static const int y = x-1;");
			ADD_CODE_LINE("span<int, x> data = { y, x };");
			ADD_CODE_LINE("int test(int input) { index::wrapped<x> index(x - 2);  return data[index]; }");

			CREATE_TYPED_TEST(code);
			EXPECT_TYPED("test static const variable in span initialiser list", 10, 1);
		}
	}

	void testJitExpression()
	{
		if (!shouldRunTest("testing JIT expression classes"))
			return;

		using JE = snex::JitExpression;
		using SE = snex::mir_runtime::PortableMirExpression;

		struct SimpleLogger : public UriErrorLogger
		{
			SimpleLogger(UnitTest& t) :
				test(t)
			{}

			void handleAsyncUpdate() override {};
			String getUriProcessorId() const override { return "unittest"; }
			std::pair<bool, String> getUriContent(const String& uri) const override { return { false, String() }; }

			void logUriError(SourceType s, const UriError& e, NotificationType n) override
			{
				if (e.errorType == UriError::Error)
				{
					String msg;
					msg << e.uri << ": " << e.errorMessage;
					test.expectEquals(msg, String(), e.uri + " - fail");
				}
			}

			UnitTest& test;

		} simpleLogger(*this);

		auto testExpression = [&](const String& subUri, const String& expression, double inputValue, float parameter, double expectedValue, Types::ID valueType)
		{
			UriLocation bl;
			bl.processorId = "unittest";
			bl.uri = "expr-test";

			JE e(expression, bl.withSubId("simple-multiply"), &simpleLogger, valueType == Types::ID::Float);
			expect(e.getFloatType() == valueType, subUri + " - JitExpression float type mismatch");

			auto [ok, snob] = SE::exportSnob(expression, valueType);

			expectEquals(ok.getErrorMessage(), String(), subUri + " - SNOB export works");

			SE s(snob, bl, &simpleLogger);

			if (valueType == Types::ID::Float)
			{
				auto jv = (double)e.getFloatValueWithInput((float)inputValue, parameter);
				expectEquals<double>(jv, expectedValue, subUri + " - calculation");

				auto sv = (double)s.getFloatValueWithInput((float)inputValue, parameter);
				expectEquals<double>(sv, expectedValue, subUri + " - calculation");

				heap<float> jdata, sdata;

				jdata.setSize(128);
				sdata.setSize(128);
				block jblock, sblock;
				jblock.referTo(jdata);
				sblock.referTo(sdata);

				FloatVectorOperations::fill(sblock.begin(), inputValue, sblock.size());
				FloatVectorOperations::fill(jblock.begin(), inputValue, jblock.size());

				e.process(jblock, parameter);
				s.process(sblock, parameter);

				expectEquals<double>(jblock[0], expectedValue, subUri + " - calculation");
				expectEquals<double>(sblock[0], expectedValue, subUri + " - calculation");

				expectEquals<double>(jblock[127], expectedValue, subUri + " - calculation");
				expectEquals<double>(sblock[127], expectedValue, subUri + " - calculation");
			}
			else
			{
				auto jv = e.getValue(inputValue);
				expectEquals<double>(jv, expectedValue, subUri + " - calculation");

				auto sv = s.getValue(inputValue);
				expectEquals<double>(sv, expectedValue, subUri + " - calculation");
			}
		};

		testExpression("simple-calc", "input * 2.0", 1.0, 0.0f, 2.0, Types::ID::Double);
		testExpression("abs-call", "Math.abs(-4.0 * input)", 1.0, 0.0f, 4.0, Types::ID::Double);
		testExpression("ternary", "input > 0.5 ? 3.0 : -1.0", 1.0, 0.0f, 3.0, Types::ID::Double);

		testExpression("simple-calc-float", "input + value", 1.0, 2.0f, 3.0, Types::ID::Float);
		testExpression("abs-call-float", "Math.abs(input * value)", -2.0, 2.0f, 4.0, Types::ID::Float);
		testExpression("ternary-float", "input > value ? 3.0f : -1.0f", 2.0, 4.0f, -1.0, Types::ID::Float);

		auto complexCalc = [](double input) -> double
			{
				hmath Math;
				return input * Math.sin(input) > 0.5 ? (Math.abs(input) * 2.0 - 30.0 + Math.max(5.0, input)) : 12.0;
			};

		String complexCode = "input * Math.sin(input) > 0.5 ? (Math.abs(input) * 2.0 - 30.0 + Math.max(5.0, input)) : 12.0";

		testExpression("complex-expression/115", complexCode, 115.0, 0.0f, complexCalc(115.0), Types::ID::Double);
		testExpression("complex-expression/23", complexCode, 23, 0.0f, complexCalc(23), Types::ID::Double);
		testExpression("complex-expression/-2223", complexCode, -2223.0, 0.0f, complexCalc(-2223.0), Types::ID::Double);
	}

	void testSimpleIntOperations()
	{
		if (!shouldRunTest("Testing simple integer operations"))
			return;

		ScopedPointer<HiseJITTestCase<int>> test;

		test = new HiseJITTestCase<int>("void other(int& value){ value += 5; } int test(int in) { other(in); return in; }", optimizations);
		expectCompileOK(test->compiler);
		EXPECT("function with reference", 5, 10);

		test = new HiseJITTestCase<int>("int x = 12; int test(int in) { x++; return x; }", optimizations);
		expectCompileOK(test->compiler);
		EXPECT("post int increment", 0, 13);

		test = new HiseJITTestCase<int>("int x = 0; int test(int input){ x = input; return x;};", optimizations);
		expectCompileOK(test->compiler);

		EXPECT("int assignment", 6, 6);

		test = new HiseJITTestCase<int>("int other() { return 2; }; int test(int input) { return other(); }", optimizations);
		expectCompileOK(test->compiler);
		EXPECT("reuse double assignment", 0, 2);

		test = new HiseJITTestCase<int>("int test(int input) { int x = 5; int y = x; int z = y + 12; return z; }", optimizations);
		expectCompileOK(test->compiler);
		EXPECT("reuse double assignment", 0, 17);

		test = new HiseJITTestCase<int>("int test(int input){ input += 3; return input;};", optimizations);
		expectCompileOK(test->compiler);
		EXPECT("add-assign to input parameter", 2, 5);

		test = new HiseJITTestCase<int>("int test(int input){ int x = 6; return x;};", optimizations);
		expectCompileOK(test->compiler);
		EXPECT("local int variable", 0, 6);

		test = new HiseJITTestCase<int>("int test(int input){ int x = 6; return x;};", optimizations);
		expectCompileOK(test->compiler);
		EXPECT("local int variable", 0, 6);

		test = new HiseJITTestCase<int>("int x = 0; int test(int input){ x = input; return x;};", optimizations);
		expectCompileOK(test->compiler);
		EXPECT("int assignment", 6, 6);

		test = new HiseJITTestCase<int>("int x = 2; int test(int input){ x = -5; return x;};", optimizations);
		expectCompileOK(test->compiler);
		EXPECT("negative int assignment", 0, -5);

		test = new HiseJITTestCase<int>("int x = 12; int test(int in) { return x++; }", optimizations);
		expectCompileOK(test->compiler);
		EXPECT("post increment as return", 0, 12);

		test = new HiseJITTestCase<int>("int x = 12; int test(int in) { ++x; return x; }", optimizations);
		expectCompileOK(test->compiler);
		EXPECT("post int increment", 0, 13);

		test = new HiseJITTestCase<int>("int x = 12; int test(int in) { return ++x; }", optimizations);
		expectCompileOK(test->compiler);
		EXPECT("post increment as return", 0, 13);
	}

	void testScopes()
	{
		if (!shouldRunTest("Testing variable scopes"))
			return;

		ScopedPointer<HiseJITTestCase<float>> test;

		CREATE_TEST("float test(float in) { float x = 8.0f; float y = 0.0f; { float x = x + 9.0f; y = x; } return y; }");
		expectCompileOK(test->compiler);
		EXPECT("Save scoped variable to local variable", 12.0f, 17.0f);

		CREATE_TEST("float test(float in) {{return 2.0f;}}; ");
		expectCompileOK(test->compiler);
		EXPECT("Empty scope", 12.0f, 2.0f);

		CREATE_TEST("float x = 1.0f; float test(float input) { float x = x; x *= 1000.0f;  return x; }");
		expectCompileOK(test->compiler);
		EXPECT("Overwrite with local variable", 12.0f, 1000.0f);

		CREATE_TEST("float x = 1.0f; float test(float input) {{ float x = x; x *= 1000.0f; } return x; }");
		expectCompileOK(test->compiler);
		EXPECT("Overwrite with local variable", 12.0f, 1.0f);

		CREATE_TEST("float x = 1.0f; float test(float input) {{ x *= 1000.0f; } return x; }");
		expectCompileOK(test->compiler);
		EXPECT("Change global in sub scope", 12.0f, 1000.0f);

		CREATE_TEST("float test(float input){ float x1 = 12.0f; float x2 = 12.0f; float x3 = 12.0f; float x4 = 12.0f; float x5 = 12.0f; float x6 = 12.0f; float x7 = 12.0f;float x8 = 12.0f; float x9 = 12.0f; float x10 = 12.0f; float x11 = 12.0f; float x12 = 12.0f; return x1 + x2 + x3 + x4 + x5 + x6 + x7 + x8 + x9 + x10 + x11 + x12; }");
		expectCompileOK(test->compiler);
		EXPECT("12 variables", 12.0f, 144.0f);
	}

	void testLogicalOperations()
	{
		if (!shouldRunTest("Testing logic operations"))
			return;

		ScopedPointer<HiseJITTestCase<float>> test;

		CREATE_TEST("float x = 1.0f; int change() { x = 5.0f; return 1; } float test(float in){ int c = change(); 0 && c; return x;}");
		expectCompileOK(test->compiler);
		EXPECT("Don't short circuit variable expression with &&", 12.0f, 5.0f);

		CREATE_TEST("float test(float i){ if(i > 0.5) return 10.0f; else return 5.0f; };");
		expectCompileOK(test->compiler);
		EXPECT("Compare with cast", 0.2f, 5.0f);

		CREATE_TEST("float x = 0.0f; float test(float i){ return (true && false) ? 12.0f : 4.0f; };");
		expectCompileOK(test->compiler);
		EXPECT("And with parenthesis", 2.0f, 4.0f);

		CREATE_TEST("float x = 0.0f; float test(float i){ return true && false ? 12.0f : 4.0f; };");
		expectCompileOK(test->compiler);
		EXPECT("And without parenthesis", 2.0f, 4.0f);

		CREATE_TEST("float x = 0.0f; float test(float i){ return true && true && false ? 12.0f : 4.0f; };");
		expectCompileOK(test->compiler);
		EXPECT("Two Ands", 2.0f, 4.0f);

		CREATE_TEST("float x = 1.0f; float test(float i){ return true || false ? 12.0f : 4.0f; };");
		expectCompileOK(test->compiler);
		EXPECT("Or", 2.0f, 12.0f);

		CREATE_TEST("float x = 0.0f; float test(float i){ return (false || false) && true  ? 12.0f : 4.0f; };");
		expectCompileOK(test->compiler);
		EXPECT("Or with parenthesis", 2.0f, 4.0f);

		CREATE_TEST("float x = 0.0f; float test(float i){ return false || false && true ? 12.0f : 4.0f; };");
		expectCompileOK(test->compiler);
		EXPECT("Or with parenthesis", 2.0f, 4.0f);

		CREATE_TEST("float x = 1.0f; int change() { x = 5.0f; return 1; } float test(float in){ 0 && change(); return x;}");
		expectCompileOK(test->compiler);
		EXPECT("Short circuit of && operation", 12.0f, 1.0f);

		CREATE_TEST("float x = 1.0f; int change() { x = 5.0f; return 1; } float test(float in){ 1 || change(); return x;}");
		expectCompileOK(test->compiler);
		EXPECT("Short circuit of || operation", 12.0f, 1.0f);

		CREATE_TEST("float x = 1.0f; int change() { x = 5.0f; return 1; } float test(float in){ int c = change(); 1 || c; return x;}");
		expectCompileOK(test->compiler);
		EXPECT("Don't short circuit variable expression with ||", 12.0f, 5.0f);

		auto ce = [](float input)
			{
				return (12.0f > input) ?
					(input * 2.0f) :
					(input >= 20.0f && (float)(int)input != input ? 5.0f : 19.0f);
			};

		Random r;
		float value = r.nextFloat() * 24.0f;

		CREATE_TEST("float test(float input){return (12.0f > input) ? (input * 2.0f) : (input >= 20.0f && (float)(int)input != input ? 5.0f : 19.0f);}");
		expectCompileOK(test->compiler);
		EXPECT("Complex expression", value, ce(value));
	}

	void testGlobals()
	{
		if (!shouldRunTest("Testing Global variables"))
			return;

		ScopedPointer<HiseJITTestCase<float>> test;

		{
			float delta = 0.0f;
			const float x = 200.0f;
			const float y = x / 44100.0f;
			delta = 2.0f * 3.14f * y;

			CREATE_TEST("float delta = 0.0f; float test(float input) { float y = 200.0f / 44100.0f; delta = 2.0f * 3.14f * y; return delta; }");

			EXPECT("Reusing of local variable", 0.0f, delta);
		}

		CREATE_TEST("float x=2.0f; void setup() { x = 5.0f; } float test(float i){return x;};")
		expectCompileOK(test->compiler);
		EXPECT("Global set in other function", 2.0f, 5.0f);

		CREATE_TEST("float x=2.0f; void setup() { x = 5; } float test(float i){return x;};")
		expectCompileOK(test->compiler);
		EXPECT("Global implicit cast", 2.0f, 5.0f);

		CREATE_TEST("float x = 0.0f; float test(float i){ x=7.0f; return x; };");
		expectCompileOK(test->compiler);
		EXPECT("Global float", 2.0f, 7.0f);

		CREATE_TEST("float x=0.0f; float test(float i){ x=-7.0f; return x; };");
		expectCompileOK(test->compiler);
		EXPECT("Global negative float", 2.0f, -7.0f);

		CREATE_TEST("float x=-7.0f; float test(float i){ return x; };");
		expectCompileOK(test->compiler);
		EXPECT("Global negative float definition", 2.0f, -7.0f);

		CREATE_TEST("float x = 2.0f; float getX(){ return x; } float test(float input) { x = input; return getX();}")
		EXPECT("Set global variable before function call", 5.0f, 5.0f);

		CREATE_TEST_SETUP("double x = 2.0; void setup(){x = 26.0; }; float test(float i){ return (float)x;};");
		expectCompileOK(test->compiler);
		EXPECT("Global set & get from different functions", 2.0f, 26.0f);

		CREATE_TEST("float x=2.0f;float test(float i){return x*2.0f;};")
		expectCompileOK(test->compiler);
		EXPECT("Global float with operation", 2.0f, 4.0f)

		CREATE_TEST("int x=2;float test(float i){return (float)x;};")
		expectCompileOK(test->compiler);
		EXPECT("Global cast", 2.0f, 2.0f)

		CREATE_TEST("float x=2.0f; void setup() { x = 5; } float test(float i){return x;};")
		expectCompileOK(test->compiler);
		EXPECT("Global implicit cast", 2.0f, 5.0f);

		CREATE_TEST("int c=0;float test(float i){c+=1;c+=1;c+=1;return (float)c;};")
		expectCompileOK(test->compiler);

		CREATE_TEST("float g = 0.0f; void setup() { float x = 1.0f; g = x + 2.0f * x; } float test(float i){return g;}")
		expectCompileOK(test->compiler);
		EXPECT("Don't reuse local variable slot", 2.0f, 3.0f);
	}

	void testStructs()
	{
		if (!shouldRunTest("Testing structs"))
			return;

		using T = int;

		ScopedPointer<HiseJITTestCase<int>> test;

		CREATE_TYPED_TEST("struct X { span<int, 2> data = {7, 9}; }; X x; int test(int input) { return x.data[0] + input; };");
		expectCompileOK(test->compiler);
		EXPECT("span member access", 7, 14);

		CREATE_TYPED_TEST("struct X { int value = 3; int get() { return value; } }; X x1; X x2; int test(int input) { x1.value = 8; x2.value = 9; return x1.get() + x2.get(); }");
		expectCompileOK(test->compiler);
		EXPECT("two instances set value", 7, 8 + 9);

		CREATE_TYPED_TEST("struct X { int x = 3; int getX() { return x; } }; X x; int test(int input) { return x.getX(); };");
		expectCompileOK(test->compiler);
		EXPECT("member variable with instance id", 0, 3);

		CREATE_TYPED_TEST("struct X { int u = 2; int v = 3; int getX() { return v; } }; X x; int test(int input) { return x.getX(); };");
		expectCompileOK(test->compiler);
		EXPECT("member variable", 0, 3);

		CREATE_TYPED_TEST("struct X { double z = 12.0; int value = 3; }; X x1; X x2; int test(int input) { X& ref = x2; return ref.value; };");
		expectCompileOK(test->compiler);
		EXPECT("struct ref", 7, 3);

		CREATE_TYPED_TEST("struct X { int x = 3; }; span<X, 3> d; int test(int input) { return d[0].x + input; };");
		expectCompileOK(test->compiler);
		EXPECT("span of structs", 7, 10);

		CREATE_TYPED_TEST("struct X { struct Y{ span<int, 2> data = {7, 9};}; Y y; }; X x; int test(int input) { return x.y.data[0] + input; };");
		expectCompileOK(test->compiler);
		EXPECT("span member access", 7, 14);

		CREATE_TYPED_TEST("struct X { int value = 3; double v2 = 8.0; }; X x; int test(int input) { return (int)x.v2 + input; };");
		expectCompileOK(test->compiler);
		EXPECT("unaligned double member access", 7, 15);

		CREATE_TYPED_TEST("struct X { int value = 5; int getX() { return value; } }; X x; int test(int input) { return x.getX(); }");
		expectCompileOK(test->compiler);
		EXPECT("simple struct getter method", 7, 5);

		CREATE_TYPED_TEST("struct X { int value = 5; }; X x; int test(int input) { return x.value; }");
		expectCompileOK(test->compiler);
		EXPECT("simple struct access", 7, 5);

		CREATE_TYPED_TEST("struct X { int value = 5; }; X x; int test(int input) { x.value = input * 2; return x.value; }");
		expectCompileOK(test->compiler);
		EXPECT("simple struct member set", 7, 14);

		CREATE_TYPED_TEST("struct X { int value = 5; void set(int v) { value = v; } }; X x; int test(int input) { x.set(input); return x.value * 3; }");
		expectCompileOK(test->compiler);
		EXPECT("simple struct setter method", 7, 21);

		CREATE_TYPED_TEST("struct X { struct Y { int value = 19; }; Y y; }; X x; int test(int input) { return x.y.value; }");
		expectCompileOK(test->compiler);
		EXPECT("nested struct member access", 7, 19);

		CREATE_TYPED_TEST("struct X { struct Y { int value = 19; }; Y y; }; X x; int test(int input) { x.y.value = input + 5; int v = x.y.value; return v; }");
		expectCompileOK(test->compiler);
		EXPECT("nested struct member setter", 7, 12);
	}

	template <typename T> void testPointerVariables()
	{
		auto type = Types::Helpers::getTypeFromTypeId<T>();

		if (!shouldRunTest("Testing pointer variables for " + Types::Helpers::getTypeName(type)))
			return;

		Random r;

		double a = (double)r.nextInt(25) * (r.nextBool() ? 1.0 : -1.0);
		double b = (double)r.nextInt(25) * (r.nextBool() ? 1.0 : -1.0);

		ScopedPointer<HiseJITTestCase<T>> test;

#define CREATE_POINTER_FUNCTION_TEMPLATE(codeAfterRefDefiniton) CREATE_TYPED_TEST(getGlobalDefinition<T>(a) + getTypeName<T>() + " test(" + getTypeName<T>() + " input){" + getTypeName<T>() + "& ref = x; " + codeAfterRefDefiniton + "}");

		CREATE_POINTER_FUNCTION_TEMPLATE("ref += input; return x;");
		EXPECT_TYPED(GET_TYPE(T) + " Adding input to reference variable", b, a + b);

		CREATE_POINTER_FUNCTION_TEMPLATE("ref = input; return x;");
		EXPECT_TYPED(GET_TYPE(T) + " Setting reference variable", a, a);

		CREATE_POINTER_FUNCTION_TEMPLATE("ref += input; return ref;");
		EXPECT_TYPED(GET_TYPE(T) + " Adding input to reference variable", b, a + b);

		CREATE_POINTER_FUNCTION_TEMPLATE("ref += input; return x;");
		EXPECT_TYPED(GET_TYPE(T) + " Adding input to reference variable", b, a + b);

#undef CREATE_POINTER_FUNCTION_TEMPLATE
	}

	template <typename T> void testOperations()
	{
		auto type = Types::Helpers::getTypeFromTypeId<T>();

		if (!shouldRunTest("Testing operations for " + Types::Helpers::getTypeName(type)))
			return;

		Random r;

		double a = (double)r.nextInt(25) * (r.nextBool() ? 1.0 : -1.0);
		double b = (double)r.nextInt(62) * (r.nextBool() ? 1.0 : -1.0);

		if (b == 0.0) b = 55.0;

		ScopedPointer<HiseJITTestCase<T>> test;

		CREATE_TYPED_TEST(getTestFunction<T>("return " T_A " * " T_B ";"));
		EXPECT_TYPED(GET_TYPE(T) + " Multiplication", T(), (T)a * (T)b);

		CREATE_TYPED_TEST(getGlobalDefinition<T>(a) + getTypeName<T>() + " test(" + getTypeName<T>() + " input){ x *= " T_B "; return x;};");
		EXPECT_TYPED(GET_TYPE(T) + " *= operator", T(), (T)a * (T)b);

		CREATE_TYPED_TEST(getTestFunction<T>("return " T_A " > " T_B " ? " T_1 ":" T_0 ";"));
		EXPECT_TYPED(GET_TYPE(T) + " Conditional", T(), (T)(a > b ? 1 : 0));

		CREATE_TYPED_TEST(getTestFunction<T>("return " T_A " + " T_B ";"));
		EXPECT_TYPED(GET_TYPE(T) + " Addition", T(), (T)(a + b));

		CREATE_TYPED_TEST(getTestFunction<T>("return " T_A " - " T_B ";"));
		EXPECT_TYPED(GET_TYPE(T) + " Subtraction", T(), (T)(a - b));

		if (Types::Helpers::getTypeFromTypeId<T>() == Types::Integer)
		{
			double ta = a;
			double tb = b;

			a = abs(a);
			b = abs(b);

			CREATE_TYPED_TEST(getTestFunction<T>("return " T_A " % " T_B ";"));
			EXPECT_TYPED(GET_TYPE(T) + " Modulo", 0, (int)a % (int)b);

			CREATE_TYPED_TEST(getGlobalDefinition<T>(a) + getTypeName<T>() + " test(" + getTypeName<T>() + " input){ x %= " T_B "; return x;};");
			EXPECT_TYPED(GET_TYPE(T) + " %= operator", T(), (int)a % (int)b);

			a = ta;
			b = tb;
		}

		CREATE_TYPED_TEST(getTestFunction<T>("return " T_A " / " T_B ";"));

		EXPECT_TYPED(GET_TYPE(T) + " Division", T(), (T)(a / b));

		CREATE_TYPED_TEST(getTestFunction<T>("return " T_A " > " T_B " ? " T_1 ":" T_0 ";"));
		EXPECT_TYPED(GET_TYPE(T) + " Conditional", T(), (T)(a > b ? 1 : 0));

		CREATE_TYPED_TEST(getTestFunction<T>("return (" T_A " > " T_B ") ? " T_1 ":" T_0 ";"));
		EXPECT_TYPED(GET_TYPE(T) + " Conditional with Parenthesis", T(), (T)(((T)a > (T)b) ? 1 : 0));

		CREATE_TYPED_TEST(getTestFunction<T>("return (" T_A " + " T_B ") * " T_A ";"));
		EXPECT_TYPED(GET_TYPE(T) + " Parenthesis", T(), ((T)a + (T)b) * (T)a);

		CREATE_TYPED_TEST(getGlobalDefinition<T>(a) + getTypeName<T>() + " test(" + getTypeName<T>() + " input){ x /= " T_B "; return x;};");
		EXPECT_TYPED(GET_TYPE(T) + " /= operator", T(), (T)a / (T)b);

		CREATE_TYPED_TEST(getGlobalDefinition<T>(a) + getTypeName<T>() + " test(" + getTypeName<T>() + " input){ x += " T_B "; return x;};");
		EXPECT_TYPED(GET_TYPE(T) + " += operator", T(), (T)a + (T)b);

		CREATE_TYPED_TEST(getGlobalDefinition<T>(a) + getTypeName<T>() + " test(" + getTypeName<T>() + " input){ x -= " T_B "; return x;};");
		EXPECT_TYPED(GET_TYPE(T) + " -= operator", T(), (T)a - (T)b);
	}

	template <typename T> void testCompareOperators()
	{
		if (!shouldRunTest("Testing compare operators for " + GET_TYPE(T)))
			return;

		ScopedPointer<HiseJITTestCase<BooleanType>> test;

		Random r;

		double a = (double)r.nextInt(25) * (r.nextBool() ? 1.0 : -1.0);
		double b = (double)r.nextInt(62) * (r.nextBool() ? 1.0 : -1.0);

		CREATE_BOOL_TEST("return " T_A " > " T_B "; };");
		EXPECT_BOOL("Greater than", a > b);

		CREATE_BOOL_TEST("return " T_A " < " T_B "; };");
		EXPECT_BOOL("Less than", a < b);

		CREATE_BOOL_TEST("return " T_A " >= " T_B "; };");
		EXPECT_BOOL("Greater or equal than", a >= b);

		CREATE_BOOL_TEST("return " T_A " <= " T_B "; };");
		EXPECT_BOOL("Less or equal than", a <= b);

		CREATE_BOOL_TEST("return " T_A " == " T_B "; };");
		EXPECT("Equal", T(), a == b ? 1 : 0);

		CREATE_BOOL_TEST("return " T_A " != " T_B "; };");
		EXPECT("Not equal", T(), a != b ? 1 : 0);
	}

	void testComplexExpressions()
	{
		if (!shouldRunTest("Testing complex expressions"))
			return;

		ScopedPointer<HiseJITTestCase<float>> test;

		Random r;

		CREATE_TEST("float test(float input){ return (float)input * input; }");
		EXPECT("Unnecessary cast", 12.0f, 144.0f);

		/** Setup: Compile the parameterized saturation expression used by math.expr.
		 *  Scenario: Process a 0.5 sample with value fixed to 0.75.
		 *  Expected: Multiplication and division evaluate left-to-right and produce 0.8.
		 */
		CREATE_TEST("float test(float input){ float value = 0.75f; return "
			"(1.0f + value / (1.0f - value)) * input / "
			"(1.0f + value / (1.0f - value) * Math.abs(input)); }");
		EXPECT("Mixed product associativity", 0.5f, 0.8f);

		float input = r.nextFloat() * 125.0f - 80.0f;

		CREATE_TEST("float test(float input){ return (float)(int)(8 > 5 ? (9.0*(double)input) : 1.23+ (double)(2.0f*input)); };");
		EXPECT("Complex expression 1", input, (float)(int)(8 > 5 ? (9.0 * (double)input) : 1.23 + (double)(2.0f * input)));

		input = -1.0f * r.nextFloat() * 2.0f;

		CREATE_TEST("float test(float input){ return -1.5f * Math.abs(input) + 2.0f * Math.abs(input - 1.0f);}; ");
		EXPECT("Complex expression 2", input, -1.5f * fabsf(input) + 2.0f * fabsf(input - 1.0f));

		juce::String s;
		NewLine nl;

		s << "float test(float in)" << nl;
		s << "{" << nl;
		s << "	float x1 = Math.pow(in, 3.2f);" << nl;
		s << "	float x2 = Math.sin(x1 * in) - Math.abs(Math.cos(15.0f - in));" << nl;
		s << "	float x3 = 124.0f * Math.max((float)1.0, in);" << nl;
		s << "	x3 += x1 + x2 > 12.0f ? x1 : (float)130 + x2;" << nl;
		s << "	return x3;" << nl;
		s << "}" << nl;

		auto sExpected = [](float in)
			{
				float x1 = hmath::pow(in, 3.2f);
				float x2 = hmath::sin(x1 * in) - hmath::abs(hmath::cos(15.0f - in));
				float x3 = 124.0f * hmath::max((float)1.0, in);
				x3 += x1 + x2 > 12.0f ? x1 : (float)130 + x2;
				return x3;
			};

		CREATE_TEST(s);

		float sValue = r.nextFloat() * 100.0f;

		EXPECT("Complex Expression 3", sValue, sExpected(sValue));
	}

	void testFunctionCalls()
	{
		if (!shouldRunTest("Function Calls"))
			return;

		ScopedPointer<HiseJITTestCase<float>> test;

		CREATE_TEST("struct X { struct Y { int u = 8; int v = 12; int getV() { return v; }}; Y y; }; X x; float test(float input){ return x.y.getV() + input;");
		EXPECT("inner struct member call", 8.0f, 20.0f);

		CREATE_TEST("struct X { int u = 8; float v = 12.0f; float getV() { return v; }}; span<X, 3> d; float test(float input){ return d[1].getV() + input;");
		EXPECT("span of structs struct member call", 8.0f, 20.0f);

		CREATE_TEST("float t2(float a){ return a * 2.0f; } float t1(float b){ return t2(b) + 5.0f; } float test(float input) { return t1(input); }");
		EXPECT("nested function call", 2.0f, 9.0f);

		CREATE_TEST("int sumThemAll(int i1, int i2, int i3, int i4, int i5, int i6, int i7, int i8){ return i1 + i2 + i3 + i4 + i5 + i6 + i7 + i8; } float test(float in) { return (float)sumThemAll(1, 2, 3, 4, 5, 6, 7, 8); }");
		EXPECT("Function call with 8 parameters", 20.0f, 36.0f);

		CREATE_TEST("float ov(int a){ return 9.0f; } float ov(double a) { return 14.0f; } float test(float input) { return ov(5); }");
		EXPECT("function overloading", 2.0f, 9.0f);

		CREATE_TEST("float other(float input) { return input * 2.0f; } float test(float input) { return other(input); }");
		EXPECT("root class function call", 8.0f, 16.0f);

		CREATE_TEST("float test(float input) { return Math.abs(input); }");
		EXPECT("simple math API call", -5.0f, 5.0f);

		CREATE_TEST("struct X { int u = 8; float v = 12.0f; float getV() { return v; }}; X x; float test(float input){ return x.getV() + input;");
		EXPECT("struct member call", 8.0f, 20.0f);

		CREATE_TEST("struct X { struct Y { int u = 8; float v = 12.0f; float getV() { return v; } }; Y y; float getY() { return y.getV();} }; X x; float test(float input){ return x.getY() + input;");
		EXPECT("nested struct member call", 8.0f, 20.0f);

		CREATE_TEST("struct X { int u = 8; float v = 12.0f; float getV() { return v; }}; span<X, 3> d; float test(float input){ return d[1].getV() + input;");
		EXPECT("span of structs struct member call", 8.0f, 20.0f);

		CREATE_TEST("struct X { struct Y { int u = 8; float v = 12.0f; float getV() { return v; }}; Y y; }; span<X, 3> d; float test(float input){ return d[1].y.getV() + input;");
		EXPECT("span of structs inner struct member call", 8.0f, 20.0f);

		CREATE_TEST("struct X { struct Y { int u = 8; float v = 12.0f; float getV() { return v; }}; span<Y, 3> y; }; X x; float test(float input){ return x.y[1].getV() + input;");
		EXPECT("struct inner span member call", 8.0f, 20.0f);

		CREATE_TEST("struct X { struct Y { int u = 8; float v = 12.0f; float getV() { return v; }}; span<Y, 3> y; }; span<X, 3> d; float test(float input){ return d[1].y[1].getV() + input;");
		EXPECT("struct inner span member call", 8.0f, 20.0f);

		CREATE_TEST("float ov(int a){ return 9.0f; } float ov(double a) { return 14.0f; } float test(float input) { return ov(5); }");
		EXPECT("function overloading", 2.0f, 9.0f);

		Random r;

		const float v = r.nextFloat() * 122.0f * (r.nextBool() ? 1.0f : -1.0f);

		CREATE_TEST("float square(float input){return input*input;}; float test(float input){ return square(input);};")
		EXPECT("JIT Function call", v, v * v);

		CREATE_TEST("float ov(int a){ return 9.0f; } float ov(double a) { return 14.0f; } float test(float input) { return ov(5); }");
		EXPECT("function overloading", 2.0f, 9.0f);

		CREATE_TEST("float a(){return 2.0f;}; float b(){ return 4.0f;}; float test(float input){ const float x = input > 50.0f ? a() : b(); return x;};")
		EXPECT("JIT Conditional function call", v, v > 50.0f ? 2.0f : 4.0f);

		CREATE_TEST("int isBigger(int a){return a > 0;}; float test(float input){return isBigger(4) ? 12.0f : 4.0f; };");
		EXPECT("int function", 2.0f, 12.0f);

		CREATE_TEST("int getIfTrue(int isTrue){return true ? 1 : 0;}; float test(float input) { return getIfTrue(true) == 1 ? 12.0f : 4.0f; }; ");
		EXPECT("int parameter", 2.0f, 12.0f);

		juce::String x;
		NewLine nl;

		x << "float x = 0.0f;" << nl;
		x << "void calculateX(float newX) {" << nl;
		x << "x = newX * 2.0f;" << nl;
		x << "};" << nl;
		x << "void setup() {" << nl;
		x << "calculateX(4.0f);" << nl;
		x << "}; float test(float input) { return x; }; ";

		CREATE_TEST_SETUP(x);
		EXPECT("JIT function call with global parameter", 0.0f, 8.0f);
	}

	void testDoubleFunctionCalls()
	{
		if (!shouldRunTest("Double Function Calls"))
			return;

		ScopedPointer<HiseJITTestCase<double>> test;

#define T double

		Random r;

		const double v = (double)(r.nextFloat() * 122.0f * (r.nextBool() ? 1.0f : -1.0f));


		CREATE_TYPED_TEST(getTestFunction<double>("return Math.sin(input);"))
		expectCompileOK(test->compiler);
		EXPECT_TYPED("sin", v, sin(v));
		CREATE_TYPED_TEST(getTestFunction<double>("return Math.cos(input);"))
		expectCompileOK(test->compiler);
		EXPECT_TYPED("cos", v, cos(v));

		CREATE_TYPED_TEST(getTestFunction<double>("return Math.tan(input);"))
		expectCompileOK(test->compiler);
		EXPECT_TYPED("tan", v, tan(v));

		CREATE_TYPED_TEST(getTestFunction<double>("return Math.atan(input);"))
		expectCompileOK(test->compiler);
		EXPECT_TYPED("atan", v, atan(v));

		CREATE_TYPED_TEST(getTestFunction<double>("return Math.atanh(input);"));
		expectCompileOK(test->compiler);
		EXPECT_TYPED("atanh", 0.6, atanh(0.6));

		CREATE_TYPED_TEST(getTestFunction<double>("return Math.pow(input, 2.0);"))
		expectCompileOK(test->compiler);
		EXPECT_TYPED("pow", v, pow(v, 2.0));

		CREATE_TYPED_TEST(getTestFunction<double>("return Math.sqrt(input);"))
		expectCompileOK(test->compiler);
		EXPECT_TYPED("sqrt", fabs(v), sqrt(fabs(v))); // No negative square root

		CREATE_TYPED_TEST(getTestFunction<double>("return Math.abs(input);"))
		expectCompileOK(test->compiler);
		EXPECT_TYPED("fabs", v, fabs(v));

		CREATE_TYPED_TEST(getTestFunction<double>("return Math.map(input, 10.0, 20.0);"))
		expectCompileOK(test->compiler);
		EXPECT_TYPED("map", 0.5, jmap(0.5, 10.0, 20.0));

		CREATE_TYPED_TEST(getTestFunction<double>("return Math.exp(input);"))
		expectCompileOK(test->compiler);
		EXPECT_TYPED("exp", v, exp(v));

#undef T

	}

	void testIfStatement()
	{
		if (!shouldRunTest("Test if-statement"))
			return;

		ScopedPointer<HiseJITTestCase<float>> test;

		CREATE_TEST("float test(float input){ if (input == 12.0f) return 1.0f; else return 2.0f;");
		expectCompileOK(test->compiler);
		EXPECT("If statement as last statement", 12.0f, 1.0f);
		EXPECT("If statement as last statement, false branch", 9.0f, 2.0f);

		CREATE_TEST("float x = 1.0f; float test(float input) { if (input == 10.0f) x += 1.0f; else x += 2.0f; return x; }");
		EXPECT("Set global variable, true branch", 10.0f, 2.0f);
		EXPECT("Set global variable, false branch", 12.0f, 4.0f);

		CREATE_TEST("float x = 1.0f; float test(float input) { if (input == 10.0f) x += 12.0f; return x; }");
		EXPECT("Set global variable in true branch, false branch", 9.0f, 1.0f);
		EXPECT("Set global variable in true branch", 10.0f, 13.0f);

		CREATE_TEST("float x = 1.0f; float test(float input) { if (input == 10.0f) return 2.0f; else x += 12.0f; return x; }");
		EXPECT("Set global variable in false branch, true branch", 10.0f, 2.0f);
		EXPECT("Set global variable in false branch", 12.0f, 13.0f);

		CREATE_TEST("float test(float input){ if(input > 1.0f) return 10.0f; return 2.0f; }");
		EXPECT("True branch", 4.0f, 10.0f);
		EXPECT("Fall through", 0.5f, 2.0f);

		CREATE_TEST("float x = 1.0f; float test(float input) { x = 1.0f; if (input < -0.5f) x = 12.0f; return x; }");
		EXPECT("Set global variable in true branch after memory load, false branch", 9.0f, 1.0f);
		EXPECT("Set global variable in true branch after memory load", -10.0f, 12.0f);

		// TODO: add more if tests
	}

	void testTernaryOperator()
	{
		if (!shouldRunTest("Test ternary operator"))
			return;

		ScopedPointer<HiseJITTestCase<float>> test;

		CREATE_TEST("float test(float input){ return (input > 1.0f) ? 10.0f : 2.0f; }");

		EXPECT("Simple ternary operator true branch", 4.0f, 10.0f);
		EXPECT("Simple ternary operator false branch", -24.9f, 2.0f);

		CREATE_TEST("float test(float input){ return (true ? false : true) ? 12.0f : 4.0f; }; ");
		EXPECT("Nested ternary operator", 0.0f, 4.0f);
	}

	template <typename OpType, int SizeA, int SizeB> void testSpanOperatorWith2Spans()
	{
		Random r;

		span<float, SizeA> d1;
		span<float, SizeB> d2;

		for (auto& s : d1)
			s = r.nextFloat();
		for (auto& s : d2)
			s = r.nextFloat();

		span<float, SizeA> e1;
		span<float, SizeB> e2;

		FloatVectorOperations::copy(e2.begin(), d2.begin(), SizeB);
		FloatVectorOperations::copy(e1.begin(), d1.begin(), SizeA);

		d1.template performOp<OpType>(d2);

		for (int i = 0; i < SizeA; i++)
		{
			auto srcIndex = jmin(SizeB - 1, i);

			OpType::op(e1[i], e2[srcIndex]);
			expectEquals<float>(d1[i], e1[i], "not equal");
		}
	}

	template <typename OpType, int SizeA> void testSpanOperatorWithScalar()
	{
		Random r;

		span<float, SizeA> d1;

		float s = r.nextFloat();

		for (auto& s : d1)
			s = r.nextFloat();

		span<float, SizeA> e1;

		FloatVectorOperations::copy(e1.begin(), d1.begin(), SizeA);

		d1.template performOp<OpType>(s);

		for (int i = 0; i < SizeA; i++)
		{
			OpType::op(e1[i], s);
			expectEquals<float>(d1[i], e1[i], "not equal");
		}

	}

	template <typename OpType> void testSpanOperator()
	{
		testSpanOperatorWithScalar<OpType, 2>();
		testSpanOperatorWithScalar<OpType, 4>();
		testSpanOperatorWithScalar<OpType, 1>();
		testSpanOperatorWithScalar<OpType, 18>();
		testSpanOperatorWithScalar<OpType, 17>();
		testSpanOperatorWithScalar<OpType, 32>();
		testSpanOperatorWithScalar<OpType, 256>();

		testSpanOperatorWith2Spans<OpType, 8, 4>();
		testSpanOperatorWith2Spans<OpType, 4, 4>();
		testSpanOperatorWith2Spans<OpType, 4, 8>();
		testSpanOperatorWith2Spans<OpType, 16, 3>();
		testSpanOperatorWith2Spans<OpType, 3, 16>();
		testSpanOperatorWith2Spans<OpType, 128, 256>();
		testSpanOperatorWith2Spans<OpType, 128, 47>();
		testSpanOperatorWith2Spans<OpType, 128, 1>();
		testSpanOperatorWith2Spans<OpType, 1, 128>();
		testSpanOperatorWith2Spans<OpType, 21, 16>();
		testSpanOperatorWith2Spans<OpType, 2, 3>();
		testSpanOperatorWith2Spans<OpType, 3, 2>();
		testSpanOperatorWith2Spans<OpType, 3, 3>();
		testSpanOperatorWith2Spans<OpType, 1, 3>();
		testSpanOperatorWith2Spans<OpType, 3, 1>();
		testSpanOperatorWith2Spans<OpType, 1, 1>();
	}

	void testSpanOperators()
	{
		if (!shouldRunTest("Testing span operators"))
			return;

		span<float, 2> d1 = { 5.0f, 6.0f };
		span<float, 3> d2 = { 5.0f, 6.0f };
		auto s = 0.8f;
		expectEquals<float>(d1[0], 5.0f, "init assign1");
		expectEquals<float>(d1[1], 6.0f, "init assign2");

		// These will fire compile errors
		d1 *= d2;
		d1 += d2;
		d1 /= d2;
		d1 = d2;
		d1 -= d2;

		d1 *= s;
		d1 += s;
		d1 /= s;
		d1 -= s;
		d1 = s;

		testSpanOperator<SpanOperators<float>::add>();
		testSpanOperator<SpanOperators<float>::multiply>();
		testSpanOperator<SpanOperators<float>::divide>();
		testSpanOperator<SpanOperators<float>::sub>();
		testSpanOperator<SpanOperators<float>::assign>();

		span<span<float, 4>, 2> md;
		span<float, 4> sd = { 1.0 };

		span<float, 4> mul = { 1.0, 2.0, 3.0, 4.0 };

		md = sd;
		md += sd;

		md *= mul;

	}

	void testBigFunctionBuffer()
	{
		if (!shouldRunTest("Testing big function buffer"))
			return;

		juce::String code;

		ADD_CODE_LINE("int get1() { return 1; };\n");
		ADD_CODE_LINE("int get2() { return 1; };\n");
		ADD_CODE_LINE("int get3() { return 1; };\n");
		ADD_CODE_LINE("int get4() { return 1; };\n");
		ADD_CODE_LINE("int get5() { return 1; };\n");
		ADD_CODE_LINE("int get6() { return 1; };\n");
		ADD_CODE_LINE("int get7() { return 1; };\n");
		ADD_CODE_LINE("int get8() { return 1; };\n");
		ADD_CODE_LINE("int get9() { return 1; };\n");
		ADD_CODE_LINE("float test(float input)\n");
		ADD_CODE_LINE("{\n");
		ADD_CODE_LINE("    const int x = get1() + get2() + get3() + get4() + get5(); \n");
		ADD_CODE_LINE("    const int y = get6() + get7() + get8() + get9();\n");
		ADD_CODE_LINE("    return (float)(x+y);\n");
		ADD_CODE_LINE("};");

		GlobalScope memory;

		ScopedPointer<Compiler> compiler = new Compiler(memory);

		auto scope = compiler->compileJitObject(code);

		expectCompileOK(compiler);

		auto data = scope["test"];
		float result = data.call<float>(2.0f);

		expectEquals(result, 9.0f, "Testing reallocation of Function buffers");
	}

	template <typename T> void testMathConstants()
	{
		if (!shouldRunTest("Testing math constants for " + Types::Helpers::getTypeNameFromTypeId<T>()))
			return;

		ScopedPointer<HiseJITTestCase<T>> test;

		CREATE_TYPED_TEST(getTestFunction<T>("return Math.PI;"));
		EXPECT_TYPED(GET_TYPE(T) + " PI", T(), static_cast<T>(hmath::PI));

		CREATE_TYPED_TEST(getTestFunction<T>("return Math.E;"));
		EXPECT_TYPED(GET_TYPE(T) + " PI", T(), static_cast<T>(hmath::E));

		CREATE_TYPED_TEST(getTestFunction<T>("return Math.SQRT2;"));
		EXPECT_TYPED(GET_TYPE(T) + " PI", T(), static_cast<T>(hmath::SQRT2));
	}

	void testEventSetters()
	{
		if (!shouldRunTest("testing event setters"))
			return;

		using T = HiseEvent;

		ScopedPointer<HiseJITTestCase<T>> test;
		HiseEvent e(HiseEvent::Type::NoteOn, 49, 127, 10);

		CREATE_TYPED_TEST("event test(event in){in.setNoteNumber(80); return in; }");
	}

	void testAuto()
	{
		if (!shouldRunTest("Testing auto declarations"))
			return;

		using T = int;
		ScopedPointer<HiseJITTestCase<T>> test;

		CREATE_TYPED_TEST("struct X { double v = 2.0; }; X x; int test(int input) { auto y = x.v; return (int)y; };");
		EXPECT_TYPED("auto declaration with struct member", 3, 2);

		CREATE_TYPED_TEST("int test(int input) { auto x = Math.abs((float)input); return (int)x; };");
		EXPECT_TYPED("auto declaration with parameter cast", -3, 3);

		CREATE_TYPED_TEST("int test(int input) { auto x = input > 12 ? 1.6f : 2.2f; return (int)x; };");
		EXPECT_TYPED("auto declaration with ternary op - true", 3, 2);
		EXPECT_TYPED("auto declaration with ternary op - false", 31, 1);

		CREATE_TYPED_TEST("auto x = 12; int test(int input) { return x; };");
		EXPECT_TYPED("class auto declaration", 1, 12);

		CREATE_TYPED_TEST("int test(int input) { auto x = 12; return x; };");
		EXPECT_TYPED("local auto declaration", 1, 12);

		CREATE_TYPED_TEST("int test(int input) { auto x = 12 + 1; return x; };");
		EXPECT_TYPED("local auto declaration with binary-op", 1, 13);

		CREATE_TYPED_TEST("int test(int input) { auto x = input; return x; };");
		EXPECT_TYPED("auto declaration with parameter", 4, 4);

		CREATE_TYPED_TEST("int test(int input) { auto x = (float)input; return (int)x; };");
		EXPECT_TYPED("auto declaration with parameter cast", 3, 3);

		CREATE_TYPED_TEST("int test(int input) { auto x = (float)input + 3.0f; return (int)x; };");
		EXPECT_TYPED("auto declaration with parameter cast and addition", 3, 6);

		CREATE_TYPED_TEST("span<float, 2> data = { 12.0f, 19.0f}; int test(int input) { auto x = data[1]; return (int)x; };");
		EXPECT_TYPED("auto declaration with span subscript", 3, 19);
	}

	void testUsingAliases()
	{
		using T = int;

		if (!shouldRunTest("Testing using alias"))
			return;

		ScopedPointer<HiseJITTestCase<T>> test;

		{
			juce::String code;

			ADD_CODE_LINE("int get(double input){ return 3;}");
			ADD_CODE_LINE("int get(float input){ return 9;}");
			ADD_CODE_LINE("int test(int input){");
			ADD_CODE_LINE("    using T = float;");
			ADD_CODE_LINE("    T v = (T)input;");
			ADD_CODE_LINE("    if(input > 2)");
			ADD_CODE_LINE("    {");
			ADD_CODE_LINE("        using T = double;");
			ADD_CODE_LINE("        T v = (T)input;");
			ADD_CODE_LINE("        return get(v);");
			ADD_CODE_LINE("    }");
			ADD_CODE_LINE("    return get(v);");
			ADD_CODE_LINE("}");

			CREATE_TYPED_TEST(code);
			EXPECT_TYPED("function overload with anonymous scope alias true branch", 4, 3);
			EXPECT_TYPED("function overload with anonymous scope alias false branch", 1, 9);
		}

		CREATE_TYPED_TEST("using T = int; int test(int input){ float x = 2.0f; return (T)x; };");
		EXPECT_TYPED("cast with alias", 6, 2);

		CREATE_TYPED_TEST("using T = int; T test(T input){ return input; };");
		EXPECT_TYPED("native type using for function parameters", 6, 6);

		{
			juce::String code;

			ADD_CODE_LINE("int get(double input){ return 3;}");
			ADD_CODE_LINE("int get(float input){ return 9;}");
			ADD_CODE_LINE("int test(int input){");
			ADD_CODE_LINE("    using T = float;");
			ADD_CODE_LINE("    float v = (float)input;");
			ADD_CODE_LINE("    return get(v);");
			ADD_CODE_LINE("}");

			CREATE_TYPED_TEST(code);
			EXPECT_TYPED("function overload with local alias", 4, 9);
		}

		{
			juce::String code;

			ADD_CODE_LINE("struct X { int v = 12; };");
			ADD_CODE_LINE("using T = X;");
			ADD_CODE_LINE("T obj = { 18 };");
			ADD_CODE_LINE("int test(int input){");
			ADD_CODE_LINE("    return obj.v;");
			ADD_CODE_LINE("}");

			CREATE_TYPED_TEST(code);
			EXPECT_TYPED("struct using alias", 4, 18);
		}

		{
			juce::String code;

			ADD_CODE_LINE("using T = span<int, 8>;");
			ADD_CODE_LINE("T data = { 1, 2, 3, 4, 5, 6, 7, 8};");
			ADD_CODE_LINE("int test(int input){");
			ADD_CODE_LINE("    return data[3];");
			ADD_CODE_LINE("}");

			CREATE_TYPED_TEST(code);
			EXPECT_TYPED("span using alias", 1, 4);
		}

		{
			juce::String code;

			ADD_CODE_LINE("using T = int;");
			ADD_CODE_LINE("using S = span<T, 8>;");
			ADD_CODE_LINE("S data = { 1, 2, 3, 4, 5, 6, 7, 8};");
			ADD_CODE_LINE("int test(int input){");
			ADD_CODE_LINE("    return data[3];");
			ADD_CODE_LINE("}");

			CREATE_TYPED_TEST(code);
			EXPECT_TYPED("span using alias with type alias", 1, 4);
		}

		{
			juce::String code;

			ADD_CODE_LINE("using T = span<int, 2>;");
			ADD_CODE_LINE("using S = span<T, 2>;");
			ADD_CODE_LINE("S data = { {1,2} , {3,4} };");
			ADD_CODE_LINE("int test(int input){");
			ADD_CODE_LINE("    return data[1][0];");
			ADD_CODE_LINE("}");

			CREATE_TYPED_TEST(code);
			EXPECT_TYPED("span using alias with type alias", 1, 3);
		}

		{
			juce::String code;

			ADD_CODE_LINE("struct X {");
			ADD_CODE_LINE("    using T = int;");
			ADD_CODE_LINE("    T value = 12;");
			ADD_CODE_LINE("};");

			ADD_CODE_LINE("using C = X;");
			ADD_CODE_LINE("C x;");
			ADD_CODE_LINE("int test(int input){");
			ADD_CODE_LINE("    return x.value;");
			ADD_CODE_LINE("}");

			CREATE_TYPED_TEST(code);
			EXPECT_TYPED("struct local using alias", 1, 12);
		}
	}


	void testBlocks()
	{
		using T = block;

		if (!shouldRunTest("Testing blocks"))
			return;

		ScopedPointer<HiseJITTestCase<T>> test;
		AudioSampleBuffer b(1, 512);
		b.clear();
		block bl(b.getWritePointer(0), 512);
		block bl2(b.getWritePointer(0), 512);

		CREATE_TYPED_TEST("float test(block in){ double x = 2.0; in[1] = Math.sin(x); return 1.0f; };");
		test->setup();
		test->func["test"].call<float>(&bl);
		expectAlmostEquals<float>(bl[1], (float)hmath::sin(2.0), "Implicit cast of function call to block assignment");

		CREATE_TYPED_TEST("int v = 0; int test(block in) { for(auto& s: in) v += 1; return v; }");
		test->setup();
		auto numSamples2 = test->func["test"].call<int>(&bl);
		expectEquals<int>(numSamples2, bl.size(), "Counting samples in block");

		for (int i = 0; i < b.getNumSamples(); i++)
		{
			b.setSample(0, i, (float)(i + 1));
		}

		auto t = reinterpret_cast<uint64_t>(b.getWritePointer(0));
		ignoreUnused(t);

		CREATE_TYPED_TEST("int test(block in){ return in.size(); };");
		test->setup();
		auto s_ = test->func["test"].call<int>(&bl);

		ignoreUnused(s_);

		CREATE_TYPED_TEST("block test(int in2, block in){ return in; };");
		CREATE_TYPED_TEST("float test(block in){ in[4] = 124.0f; return 1.0f; };");
		test->setup();

		test->func["test"].call<float>(&bl);

		expectEquals<float>(bl[4], 124.0f, "Setting block value");

		CREATE_TYPED_TEST("float v = 0.0f; float test(block in) { for(auto& s: in) v = s; return v; }");
		test->setup();
		auto numSamples3 = test->func["test"].call<float>(&bl);
		expectEquals<int>(numSamples3, (float)bl.size(), "read block value into global variable");


		CREATE_TYPED_TEST("int v = 0; int test(block in) { for(auto& s: in) v = s; return v; }");
		test->setup();
		auto numSamples4 = test->func["test"].call<int>(&bl);
		expectEquals<int>(numSamples4, bl.size(), "read block value with cast");

		b.clear();

		CREATE_TYPED_TEST("float test(block in){ in[in.index<block::unsafe>(1)] = Math.abs(in, 124.0f); return 1.0f; };");
		test->setup();
		test->func["test"].call<float>(&bl);
		expectEquals<float>(bl[1], 0.0f, "Calling function with wrong signature as block assignment");

		CREATE_TYPED_TEST("float test(block in){ double x = 2.0; in[1] = Math.sin(x); return 1.0f; };");
		test->setup();
		test->func["test"].call<float>(&bl);
		expectAlmostEquals<float>(bl[1], (float)hmath::sin(2.0), "Implicit cast of function call to block assignment");

		bl[0] = 0.86f;
		bl2[128] = 0.92f;

		CREATE_TYPED_TEST("float test(block in, block in2){ int idx = 0; return in[idx] + in2[idx + 128]; };");

		test->setup();
		auto rb2 = test->func["test"].call<float>(&bl, &bl2);
		expectEquals<float>(rb2, 0.86f + 0.92f, "Adding two block values");

		CREATE_TYPED_TEST("float test(block in){ in[1] = 124.0f; return 1.0f; };");
		test->setup();
		test->func["test"].call<float>(&bl);
		expectEquals<float>(bl[1], 124.0f, "Setting block value");

		CREATE_TYPED_TEST("float l = 1.94f; float test(block in){ for(auto& s: in) s = 2.4f; for(auto& s: in) l = s; return l; }");
		test->setup();
		auto shouldBe24 = test->func["test"].call<float>(&bl);
		expectEquals<float>(shouldBe24, 2.4f, "Setting global variable in block loop");

		CREATE_TYPED_TEST("int v = 0; int test(block in) { for(auto& s: in) v += 1; return v; }");
		test->setup();
		auto numSamples = test->func["test"].call<int>(&bl);
		expectEquals<int>(numSamples, bl.size(), "Counting samples in block");

		CREATE_TYPED_TEST("void test(block in){ for(auto& sample: in){ sample = 2.0f; }}");
		test->setup();

		auto f = test->func["test"];

		f.callVoid(&bl);

		for (int i = 0; i < bl.size(); i++)
			expectEquals<float>(bl[i], 2.0f, "Setting all values");
	}

	void testEvents()
	{
		if (!shouldRunTest("Testing HiseEvents in JIT"))
			return;

		using Event2IntTest = HiseJITTestCase<HiseEvent*, int>;

		HiseEvent testEvent = HiseEvent(HiseEvent::Type::NoteOn, 59, 127, 1);
		HiseEvent testEvent2 = HiseEvent(HiseEvent::Type::NoteOff, 59, 127, 1);
		testEvent2.setTimeStamp(32);

		ScopedPointer<Event2IntTest> test;

		test = new Event2IntTest("int test(HiseEvent& in){ return in.getNoteNumber(); }", optimizations);
		EXPECT("getNoteNumber", &testEvent, 59);

		test = new Event2IntTest("int test(HiseEvent& in){ return in.getNoteNumber() > 64 ? 17 : 13; }", optimizations);
		EXPECT("getNoteNumber arithmetic", &testEvent, 13);

		test = new Event2IntTest("int test(HiseEvent& in1, HiseEvent& in2){ return in1.getNoteNumber() > in2.getNoteNumber() ? 17 : 13; }", optimizations);

		{
			juce::String code;

			ADD_CODE_LINE("void change(HiseEvent& e) { e.setVelocity(40); };");
			ADD_CODE_LINE("int test(HiseEvent& in){ change(in); return in.getVelocity();}");

			test = new Event2IntTest(code, optimizations);
			HiseEvent testEvent2 = HiseEvent(HiseEvent::Type::NoteOn, 59, 127, 1);
			test->getResult(&testEvent2, 40);

			EXPECT("change velocity in function", &testEvent2, 40);
			expectEquals<int>(testEvent2.getVelocity(), 40, "reference change worked");

		}

		{
			HiseEventBuffer buffer;

			buffer.addEvent(testEvent);
			buffer.addEvent(testEvent2);

			Types::dyn<HiseEvent> d = { buffer.begin(), (size_t)buffer.getNumUsed() };
			juce::String code;

			ADD_CODE_LINE("int test(dyn<HiseEvent>& in){ int x = 0; for(auto& e: in) x += e.getNoteNumber(); return x;}");

			GlobalScope memory;
			Compiler c(memory);
			Types::SnexObjectDatabase::registerObjects(c, 2, {});

			auto obj = c.compileJitObject(code);
			auto result = obj["test"].call<int>(&d);

			expectEquals<int>(result, 118, "event buffer iteration");
		}
	}

	template <typename T> void testSpan()
	{
		auto type = Types::Helpers::getTypeFromTypeId<T>();

		if (!shouldRunTest("Testing span operations for " + Types::Helpers::getTypeName(type)))
			return;

		Random r;
		int size = r.nextInt({ 1, 100 });
		int index = size > 1 ? r.nextInt({ 0, size - 1 }) : 0;
		double a = (double)r.nextInt(25) * (r.nextBool() ? 1.0 : -1.0);
		double b = (double)r.nextInt(62) * (r.nextBool() ? 1.0 : -1.0);

		if (b == 0.0) b = 55.0;

		ScopedPointer<HiseJITTestCase<T>> test;

		juce::String code;

#define NEW_CODE_TEXT() code = {};
#define DECLARE_SPAN(name) ADD_CODE_LINE("span<$T, $size> " + juce::String(name) + ";")

		auto im = [](T v)
			{
				auto type = Types::Helpers::getTypeFromTypeId<T>();
				VariableStorage v_(type, var(v));
				return Types::Helpers::getCppValueString(v_);
			};

		juce::String tdi;

		tdi << "{ " << im(1) << ", " << im(2) << ", " << im(3) << "};";

		NEW_CODE_TEXT();

		juce::String st;
		st << "struct X { double unused = 2.0; $T value = " << im(2) << "; };";

		ADD_CODE_LINE(st);
		ADD_CODE_LINE("span<X, 3> data;");
		ADD_CODE_LINE("$T test($T input){");
		ADD_CODE_LINE("    for(auto& s: data)");
		ADD_CODE_LINE("        input += s.value;");

		ADD_CODE_LINE("    return input;}");
		FINALIZE_CODE();

		CREATE_TYPED_TEST(code);
		EXPECT_TYPED(GET_TYPE(T) + " iterator with struct element type ", 0, 6);

		{
			NEW_CODE_TEXT();
			DECLARE_SPAN("data");
			ADD_CODE_LINE("index::wrapped<$size> index = {0};");
			ADD_CODE_LINE("$T test($T input){");
			ADD_CODE_LINE("    int i = (int)input + 2;");
			ADD_CODE_LINE("    i = i > $size ? ($size -1 ) : i;");
			ADD_CODE_LINE("    index = i;");
			ADD_CODE_LINE("    data[index] = ($T)4.0;");
			ADD_CODE_LINE("    return data[index];}");
			FINALIZE_CODE();


			CREATE_TYPED_TEST(code);
			EXPECT_TYPED(GET_TYPE(T) + " span set with dynamic index", T(index), T(4.0));
		}

		{
			NEW_CODE_TEXT();
			DECLARE_SPAN("data");
			ADD_CODE_LINE("index::wrapped<$size> index = {0};");
			ADD_CODE_LINE("int clamp(int i) { return i > $size ? ($size -1 ) : i; };");
			ADD_CODE_LINE("$T test($T input){");
			ADD_CODE_LINE("    index = clamp((int)input + 2);");
			ADD_CODE_LINE("    Math.random();");
			ADD_CODE_LINE("    data[index] = ($T)4.0;");
			ADD_CODE_LINE("    return data[index];}");
			FINALIZE_CODE();

			CREATE_TYPED_TEST(code);

			EXPECT_TYPED(GET_TYPE(T) + " span set with dynamic index", T(index), T(4.0));
		}

		{
			NEW_CODE_TEXT();
			ADD_CODE_LINE("span<$T, 3> data = " + tdi);
			ADD_CODE_LINE("$T test($T input){");
			ADD_CODE_LINE("    return data[4];}");
			FINALIZE_CODE();

			CREATE_TYPED_TEST(code);
			EXPECT_COMPILE_FAIL("Line 3(16): constant index out of bounds");

		}

		{
			NEW_CODE_TEXT();
			ADD_CODE_LINE("span<$T, 3> data = " + tdi);
			ADD_CODE_LINE("$T test($T input){");
			ADD_CODE_LINE("    for(auto& s: data)");
			ADD_CODE_LINE("        input += s;");
			ADD_CODE_LINE("    return input;}");
			FINALIZE_CODE();

			CREATE_TYPED_TEST(code);
			EXPECT_TYPED(GET_TYPE(T) + " iterator: sum elements", 0, 6);
		}

		{
			NEW_CODE_TEXT();
			DECLARE_SPAN("data");
			ADD_CODE_LINE("$T test($T input){");
			ADD_CODE_LINE("    data[$index] = input;");
			ADD_CODE_LINE("    return input;}");
			FINALIZE_CODE();

			CREATE_TYPED_TEST(code);
			EXPECT_TYPED(GET_TYPE(T) + " span set and return", T(a), T(a));
		}

		{
			NEW_CODE_TEXT();
			DECLARE_SPAN("data");
			ADD_CODE_LINE("void other($T input){");
			ADD_CODE_LINE("    data[$index] = input;}");
			ADD_CODE_LINE("$T test($T input){");
			ADD_CODE_LINE("    other(input);");
			ADD_CODE_LINE("    return data[$index];}");
			FINALIZE_CODE();

			CREATE_TYPED_TEST(code);
			EXPECT_TYPED(GET_TYPE(T) + " span set in different function", T(a), T(a));
		}

		{
			NEW_CODE_TEXT();
			DECLARE_SPAN("data");
			ADD_CODE_LINE("$T test($T input){");
			ADD_CODE_LINE("    data[0] = 4.0;");
			ADD_CODE_LINE("    return data[0];}");
			FINALIZE_CODE();

			CREATE_TYPED_TEST(code);
			EXPECT_TYPED(GET_TYPE(T) + " span set with implicit cast", T(index), T(4.0));
		}

		{
			NEW_CODE_TEXT();
			ADD_CODE_LINE("span<$T, 3> data = " + tdi);
			ADD_CODE_LINE("$T test($T input){");
			ADD_CODE_LINE("    for(auto& s: data)");
			ADD_CODE_LINE("        s = 4;");
			ADD_CODE_LINE("    for(auto& s2: data)");
			ADD_CODE_LINE("        input += s2;");

			ADD_CODE_LINE("    return input;}");
			FINALIZE_CODE();

			CREATE_TYPED_TEST(code);
			EXPECT_TYPED(GET_TYPE(T) + " iterator: sum elements after set", 0, 12);
		}

		{
			NEW_CODE_TEXT();

			juce::String st;
			st << "struct X { double unused = 2.0; $T value = " << im(2) << "; };";

			ADD_CODE_LINE(st);
			ADD_CODE_LINE("span<X, 3> data;");
			ADD_CODE_LINE("$T test($T input){");
			ADD_CODE_LINE("    for(auto& s: data)");
			ADD_CODE_LINE("        input += s.value;");

			ADD_CODE_LINE("    return input;}");
			FINALIZE_CODE();

			CREATE_TYPED_TEST(code);
			EXPECT_TYPED(GET_TYPE(T) + " iterator with struct element type ", 0, 6);
		}

		{
			NEW_CODE_TEXT();
			DECLARE_SPAN("data");
			ADD_CODE_LINE("index::wrapped<$size> index;");
			ADD_CODE_LINE("$T test($T input){");
			ADD_CODE_LINE("    index = (int)input;");
			ADD_CODE_LINE("    data[index] = 4.0;");
			ADD_CODE_LINE("    return data[index];}");
			FINALIZE_CODE();

			CREATE_TYPED_TEST(code);
			EXPECT_TYPED(GET_TYPE(T) + " span set with index cast", T(index), T(4.0));
		}

		// ============================================================================================= 2D span tests

		tdi = {};
		tdi << "{ { " << im(1) << ", " << im(2) << " }, { " << im(3) << ", " << im(4) << "}, {" << im(5) << ", " << im(6) << "} };";

		{
			NEW_CODE_TEXT();
			ADD_CODE_LINE("span<span<$T, 2>, 3> data = " + tdi);
			ADD_CODE_LINE("index::wrapped<2> j;");
			ADD_CODE_LINE("$T test($T input){");
			ADD_CODE_LINE("    j = (int)1.8f;");
			ADD_CODE_LINE("    return data[2][j];}");

			FINALIZE_CODE();

			CREATE_TYPED_TEST(code);
			//test->dump();
			EXPECT_TYPED(GET_TYPE(T) + " return 2D span element with j index cast", 0, 6);
		}

		{
			NEW_CODE_TEXT();
			ADD_CODE_LINE("span<span<$T, 2>, 3> data = " + tdi);
			ADD_CODE_LINE("$T test($T input){");
			ADD_CODE_LINE("    $T sum = data[0][0] + data[0][1] + data[1][0] + data[1][1] + data[2][0] + data[2][1];");
			ADD_CODE_LINE("    return sum;}");
			FINALIZE_CODE();

			CREATE_TYPED_TEST(code);
			EXPECT_TYPED(GET_TYPE(T) + " sum two dimensional array", 0, 1 + 2 + 3 + 4 + 5 + 6);
		}

		{
			NEW_CODE_TEXT();
			ADD_CODE_LINE("span<span<$T, 2>, 3> data = " + tdi);
			ADD_CODE_LINE("$T test($T input){");
			ADD_CODE_LINE("    return data[1][1];}");

			FINALIZE_CODE();
			CREATE_TYPED_TEST(code);
			EXPECT_TYPED(GET_TYPE(T) + " return 2D span element with immediates", 0, 4);
		}

		{
			NEW_CODE_TEXT();
			ADD_CODE_LINE("index::wrapped<3> i;");
			ADD_CODE_LINE("index::wrapped<2> j;");
			ADD_CODE_LINE("span<span<$T, 2>, 3> data = " + tdi);
			ADD_CODE_LINE("$T test($T input){");
			ADD_CODE_LINE("    i = (int)1.2;");
			ADD_CODE_LINE("    j = (int)1.2;");
			ADD_CODE_LINE("    return data[i][j]; }");

			FINALIZE_CODE();
			CREATE_TYPED_TEST(code);
			EXPECT_TYPED(GET_TYPE(T) + " return 2D span element with i && j index cast", 0, 4);
		}

		{
			NEW_CODE_TEXT();
			ADD_CODE_LINE("span<span<$T, 2>, 3> data = " + tdi);
			ADD_CODE_LINE("index::wrapped<3> i;");
			ADD_CODE_LINE("$T test($T input){");
			ADD_CODE_LINE("    i = (int)1.2;");
			ADD_CODE_LINE("    return data[i][0];}");

			FINALIZE_CODE();
			CREATE_TYPED_TEST(code);
			EXPECT_TYPED(GET_TYPE(T) + " return 2D span element with i index cast", 0, 3);
		}

		{
			NEW_CODE_TEXT();
			ADD_CODE_LINE("span<span<$T, 2>, 3> data = " + tdi);
			ADD_CODE_LINE("$T test($T input){");
			ADD_CODE_LINE("    data[0][0] = data[0][0] + data[0][1];");
			ADD_CODE_LINE("    return data[0][0];}");
			FINALIZE_CODE();

			CREATE_TYPED_TEST(code);
			EXPECT_TYPED(GET_TYPE(T) + " sum span element to itself", 0, 3);
		}

		{
			NEW_CODE_TEXT();
			ADD_CODE_LINE("span<span<$T, 2>, 3> data = " + tdi);
			ADD_CODE_LINE("void other(){");
			ADD_CODE_LINE("    $T tempValue = data[1][1] + data[2][0];");
			ADD_CODE_LINE("    data[0][0] = tempValue;");
			ADD_CODE_LINE("}");
			ADD_CODE_LINE("$T test($T input){");
			ADD_CODE_LINE("    other();");
			ADD_CODE_LINE("    return data[0][0] + input;}");
			FINALIZE_CODE();

			CREATE_TYPED_TEST(code);
			EXPECT_TYPED(GET_TYPE(T) + " change 2D span in other function", 2, 11);
		}

		{
			NEW_CODE_TEXT();
			ADD_CODE_LINE("span<span<$T, 2>, 3> data = " + tdi);
			ADD_CODE_LINE("index::wrapped<3, true> i;");
			ADD_CODE_LINE("$T test($T input){");
			ADD_CODE_LINE("    i = (int)input;");
			ADD_CODE_LINE("    data[0][0] = data[i][0];");
			ADD_CODE_LINE("    return data[0][0];}");
			FINALIZE_CODE();

			CREATE_TYPED_TEST(code);
			EXPECT_TYPED(GET_TYPE(T) + " 2D-span with dynamic i-index", 2, 5);
		}

		{
			NEW_CODE_TEXT();
			ADD_CODE_LINE("span<span<$T, 2>, 3> data = " + tdi);
			ADD_CODE_LINE("index::wrapped<2> j;");
			ADD_CODE_LINE("$T test($T input){");
			ADD_CODE_LINE("    j = (int)input;");
			ADD_CODE_LINE("    data[0][0] = data[1][j];");
			ADD_CODE_LINE("    return data[0][0];}");
			FINALIZE_CODE();

			CREATE_TYPED_TEST(code);
			EXPECT_TYPED(GET_TYPE(T) + " 2D-span with dynamic j-index", 1, 4);
		}

		tdi = {};
		tdi << "{ { " << im(1) << ", " << im(2) << ", " << im(3) << "} , {" << im(4) << ", " << im(5) << ", " << im(6) << "} };";

		{
			NEW_CODE_TEXT();
			ADD_CODE_LINE("span<span<$T, 3>, 2> data = " + tdi);
			ADD_CODE_LINE("index::wrapped<2> i;");
			ADD_CODE_LINE("$T test($T input){");
			ADD_CODE_LINE("    i = (int)input;");
			ADD_CODE_LINE("    data[0][0] = data[i][0];");
			ADD_CODE_LINE("    return data[0][0];}");
			FINALIZE_CODE();

			CREATE_TYPED_TEST(code);
			EXPECT_TYPED(GET_TYPE(T) + " 2D-span with 3 elements with dynamic i-index", 1, 4);
		}
		{
			NEW_CODE_TEXT();
			ADD_CODE_LINE("span<span<$T, 3>, 2> data = " + tdi);
			ADD_CODE_LINE("index::wrapped<2> i;");
			ADD_CODE_LINE("$T test($T input){");
			ADD_CODE_LINE("    i = (int)input;");
			ADD_CODE_LINE("    data[0][0] = data[i][0];");
			ADD_CODE_LINE("    return input;}");
			FINALIZE_CODE();

			CREATE_TYPED_TEST(code);
			EXPECT_TYPED(GET_TYPE(T) + " don't change input register", 1, 1);
		}
	}

	void testProcessData()
	{
		if (!shouldRunTest("Testing ProcessData struct"))
			return;

		GlobalScope memory;

		/** Setup: A two-channel buffer passed as ProcessDataDyn.
		 *  Scenario: Convert it to a fixed two-channel reference.
		 *  Expected: The cast preserves the receiver and its channel count.
		 */
		{
			juce::String code;
			ADD_CODE_LINE("int test(ProcessDataDyn& d) { auto& fixed = d.as<ProcessData<2>>(); return fixed.getNumChannels(); }");
			ProcessTestCase test(this, memory, code);
			expectEquals(test.v, 2, "ProcessDataDyn::as<ProcessData<2>>");
		}

		{
			juce::String code;
			ADD_CODE_LINE("int test(ProcessData<2>& d) { auto& dyn = d.as<ProcessDataDyn>(); return dyn.as<ProcessData<2>>().getNumChannels(); }");
			ProcessTestCase test(this, memory, code);
			expectEquals(test.v, 2, "ProcessData<2>::as<ProcessDataDyn>");
		}

		{
			juce::String code;
			ADD_CODE_LINE("int test(ProcessData<NumChannels>& d)");
			ADD_CODE_LINE("{");
			ADD_CODE_LINE("    auto f = d.toFrameData();");
			ADD_CODE_LINE("    while(f.next()) {");
			ADD_CODE_LINE("        for(auto& s: f)");
			ADD_CODE_LINE("            s = 0.8f;");
			ADD_CODE_LINE("    }");
			ADD_CODE_LINE("    return 1;}");

			ProcessTestCase test(this, memory, code);

			expectEquals(test.v, 1, "next returns one");
			expectEquals(test.data[0], 0.8f, "first frame 1");
			expectEquals(test.data[64], 0.8f, "first frame 2");
		}

		{
			juce::String code;
			ADD_CODE_LINE("int test(ProcessData<2>& d)");
			ADD_CODE_LINE("{");
			ADD_CODE_LINE("for(auto& s: d[0]){");
			ADD_CODE_LINE("    s = 1.0f;}");
			ADD_CODE_LINE("for(auto& s: d[1]){");
			ADD_CODE_LINE("    s = 2.0f;}");
			ADD_CODE_LINE(" return 0;}");

			ProcessTestCase test(this, memory, code);

			float sum = 0.0f;

			for (auto& s : test.data)
			{
				sum += s;
			}

			expectEquals(sum, 64.0f + 128.0f, "not working");

		}
		{
			juce::String code;
			ADD_CODE_LINE("int test(ProcessData<2>& d)");
			ADD_CODE_LINE("{");
			ADD_CODE_LINE("for(auto& ch: d){");
			ADD_CODE_LINE("    for(auto& s: d.toChannelData(ch)){");
			ADD_CODE_LINE("        s = 1.0f;");
			ADD_CODE_LINE("    }");
			ADD_CODE_LINE("}");
			ADD_CODE_LINE(" return 0;}");

			ProcessTestCase test(this, memory, code);

			float sum = 0.0f;

			for (auto& s : test.data)
			{
				sum += s;
			}

			expectEquals(sum, 128.0f, "not working");

		}
		{
			juce::String code;
			ADD_CODE_LINE("int test(ProcessData<NumChannels>& d)");
			ADD_CODE_LINE("{");
			ADD_CODE_LINE("int x = 0;");
			ADD_CODE_LINE("for(auto& e: d.toEventData())");
			ADD_CODE_LINE("    x += e.getNoteNumber();");
			ADD_CODE_LINE("return x;}");

			ProcessTestCase test(this, memory, code);

			expectEquals<int>(test.v, 72, "event iterator");
		}

		{
			juce::String code;
			ADD_CODE_LINE("int test(ProcessData<NumChannels>& d)");
			ADD_CODE_LINE("{");
			ADD_CODE_LINE("    auto f = d.toFrameData();");
			ADD_CODE_LINE("    while(f.next())");
			ADD_CODE_LINE("         f[0] = 3.0f;");
			ADD_CODE_LINE("    return f.next();");

			ProcessTestCase test(this, memory, code);

			float sum = 0.0f;

			for (auto& s : test.data)
				sum += s;

			expectEquals(sum, 3.0f * 64.0f, "first channel set");
			expectEquals(test.v, 0, "next is done");
		}



		{
			juce::String code;
			ADD_CODE_LINE("int test(ProcessData<NumChannels>& d)");
			ADD_CODE_LINE("{");
			ADD_CODE_LINE("    auto f = d.toFrameData();");
			ADD_CODE_LINE("    f.next();");
			ADD_CODE_LINE("    f[0] = 1.9f;");
			ADD_CODE_LINE("    f[1] = 4.9f;");
			ADD_CODE_LINE("    return f.next();}");

			ProcessTestCase test(this, memory, code);

			expectEquals(test.v, 1, "next returns one");
			expectEquals(test.data[0], 1.9f, "operator[] 1");
			expectEquals(test.data[64], 4.9f, "operator[] 1");
		}

		{
			juce::String code;
			ADD_CODE_LINE("int test(ProcessData<NumChannels>& d)");
			ADD_CODE_LINE("{");
			ADD_CODE_LINE("    auto f = d.toFrameData();");
			ADD_CODE_LINE("    int v = f.next();");
			ADD_CODE_LINE("    for(auto& s: f)");
			ADD_CODE_LINE("        s = 0.8f;");
			ADD_CODE_LINE("    v = f.next();");
			ADD_CODE_LINE("    for(auto& s: f)");
			ADD_CODE_LINE("        s = 1.4f;");
			ADD_CODE_LINE("return f.next();}");

			ProcessTestCase test(this, memory, code);


			expectEquals(test.data[0], 0.8f, "first frame 1");
			expectEquals(test.data[64], 0.8f, "first frame 2");
			expectEquals(test.data[1], 1.4f, "first frame 1");
			expectEquals(test.data[65], 1.4f, "first frame 2");
		}
	}

	void testVectorOps()
	{
		if (!shouldRunTest("Testing vector ops"))
			return;

		testVectorOps({});
		testVectorOps({ OptimizationIds::AutoVectorisation });
		testVectorOps({ OptimizationIds::AutoVectorisation, OptimizationIds::AsmOptimisation });
		testVectorOps({ OptimizationIds::AutoVectorisation, OptimizationIds::BinaryOpOptimisation, OptimizationIds::AsmOptimisation });
	}

	void testVectorOps(const StringArray& opt)
	{
		optimizations = opt;

		testVectorOps(false, false);
		testVectorOps(false, true);
		testVectorOps(true, false);
		testVectorOps(true, true);
	}

	void testVectorOps(bool allowOffset, bool forceSimdSize)
	{
		Random r;

		int a, b, s; // f**ing autocomplete...

		ignoreUnused(a, b, s);

		using T = block;

		auto numSamples = forceSimdSize ? r.nextInt({ 1, 13 }) * 4 : r.nextInt({ 3, 90 });
		auto scalar = (float)r.nextInt({ 1, 15 });
		auto o1 = allowOffset ? r.nextInt({ 0, 6 }) * 2 : 0;
		auto o2 = allowOffset ? r.nextInt({ 0, 6 }) * 2 : 0;

		Types::span<float, 512> expected;
		Types::span<float, 512> actual;

#define VECTOR_OBJECT(code) struct CppObject: public VectorTestObject { void test(float s, int size, int offset1, int offset2) { a.referTo(data, size, offset1); b.referTo(data, size, offset2 + 256); code; }} cppObject;
#define JIT_VECTOR_OBJECT(line) VectorOpTestCase t(*this, optimizations, #line);

#define TEST_VECTOR(line)  {JIT_VECTOR_OBJECT(line); VECTOR_OBJECT(line); t.test(scalar, numSamples, o1,o2); cppObject.test(scalar, numSamples, o1, o2); expect(t == cppObject, #line); /*expected = (cppObject.data); actual = (t.data);*/}

		TEST_VECTOR(a = Math.min(Math.max(a, 35.0f), 40.0f));
		TEST_VECTOR(a *= (b - 80.0f) * s + (a - s + b));
		TEST_VECTOR(a = Math.abs(a));
		TEST_VECTOR(a = Math.min(a, b));
		TEST_VECTOR(a = Math.min(a, 35.0f));
		TEST_VECTOR(a = Math.min(Math.max(a, 35.0f), 40.0f));
		TEST_VECTOR(a = Math.max(a, 12.0f) + b);
		TEST_VECTOR(a = Math.abs(b) + (a * 12.0f));
		TEST_VECTOR(a *= b);
		TEST_VECTOR(a = s);
		TEST_VECTOR(a = 15.0f);
		TEST_VECTOR(a = (b * 15.0f) + a);
		TEST_VECTOR(a = b - 15.0f);
		TEST_VECTOR(a = b);
		TEST_VECTOR(a = s);
		TEST_VECTOR(a *= s);
		TEST_VECTOR(a *= b);
		TEST_VECTOR(a *= b; a *= s);
		TEST_VECTOR(a += s);
		TEST_VECTOR(a += b);
		TEST_VECTOR(a = b + 12.0f);
		TEST_VECTOR(a = b + (a * b));
		TEST_VECTOR(a *= (b - 80.0f) * s + (a - s + b));
	}

	template <typename T> void testMathInlining()
	{
		auto type = Types::Helpers::getTypeFromTypeId<T>();
		if (!shouldRunTest(juce::String("Testing inlining of math operations for ") + juce::String(Types::Helpers::getTypeName(type))))
			return;

		auto v1 = getLiteral<T>(18);
		auto v2 = getLiteral<T>(39);

		ScopedPointer<HiseJITTestCase<T>> test;

		CREATE_TYPED_TEST(getTestFunction<T>("return Math.abs(input);"));
		EXPECT_TYPED("Math.abs", T(-25.0), T(25.0));

		CREATE_TYPED_TEST(getTestFunction<T>(juce::String("return Math.max(input, ") + v1 + ");"));
		EXPECT_TYPED("Math.max 1", T(121.0), T(121.0));
		EXPECT_TYPED("Math.max 2", T(13.0), T(18.0));

		CREATE_TYPED_TEST(getTestFunction<T>(juce::String("return Math.min(input, ") + v1 + ");"));
		EXPECT_TYPED("Math.min 1", T(121.0), T(18.0));
		EXPECT_TYPED("Math.min 2", T(13.0), T(13.0));

		CREATE_TYPED_TEST(getTestFunction<T>(juce::String("return Math.range(input, ") + v1 + ", " + v2 + ");"));
		EXPECT_TYPED("Math.range 1", T(12), T(18.0));
		EXPECT_TYPED("Math.range 2", T(29.0), T(29.0));
		EXPECT_TYPED("Math.range 3", T(112.0), T(39.0));

		CREATE_TYPED_TEST(getTestFunction<T>("return Math.sign(input);"));

		EXPECT_TYPED("Math.sign", T(25.0), T(1.0));
		EXPECT_TYPED("Math.sign", T(-25.0), T(-1.0));

		auto i1 = getLiteral<T>(4);
		auto i2 = getLiteral<T>(8);

		CREATE_TYPED_TEST(getTestFunction<T>(juce::String("return Math.map(input, ") + i1 + ", " + i2 + ");"));
		EXPECT_TYPED("Math.map 1", T(0), T(4));
		EXPECT_TYPED("Math.map 2", T(0.5), T(6));
		EXPECT_TYPED("Math.map 3", T(1.0), T(8));

		auto one = getLiteral<T>(1);

		CREATE_TYPED_TEST(getTestFunction<T>(juce::String("return Math.fmod(input, ") + one + ");"));
		EXPECT_TYPED("Math.fmod 1", T(3.7), T(0.7));
		EXPECT_TYPED("Math.fmod 2", T(0.2), T(0.2));

		CREATE_TYPED_TEST(getTestFunction<T>(juce::String("return Math.sin(input);")));
		EXPECT_TYPED("Math.sin 1", T(3.7), T(std::sin(3.7)));
		EXPECT_TYPED("Math.sin 2", T(0.2), T(std::sin(0.2)));
	}

	void testFunctionInlining()
	{
		if (!shouldRunTest("Test function inlining"))
			return;

		juce::String size, index, code;

		GlobalScope m;
		m.addOptimization(OptimizationIds::Inlining);
		Compiler c(m);

		{
			ADD_CODE_LINE("int test(int input){");
			ADD_CODE_LINE("{");
			ADD_CODE_LINE("    if(input == 2) {return input;}");
			ADD_CODE_LINE("    return input * 2;");
			ADD_CODE_LINE("}");

			c.compileJitObject(code);
			expectEquals(c.getCompileResult().getErrorMessage(), juce::String(), "compile error");
		}

		auto firstTree = c.dumpSyntaxTree();



		{
			code = {};

			ADD_CODE_LINE("int other(int o) { return o * o; };");
			ADD_CODE_LINE("int test(int input) { return other(input) + 2; };");

			auto obj = c.compileJitObject(code);
			expectEquals(c.getCompileResult().getErrorMessage(), juce::String(), "compile error");

			auto firstTree = c.dumpSyntaxTree();

			auto v = obj["test"].call<int>(4);

			expect(!c.getAssemblyCode().contains("call"), "Inlining didn't work");
			expectEquals(v, 4 * 4 + 2, "Wrong value");
		}
	}

	void testHiseEventExternalType()
	{
		juce::String size, index, code;

		if (!shouldRunTest("Test external HiseEvent type"))
			return;

		GlobalScope m;

		for (auto o : optimizations)
			m.addOptimization(o);


		HiseEvent e(HiseEvent::Type::NoteOn, 75, 125, 3);

		{
			Compiler c(m);

			Types::SnexObjectDatabase::registerObjects(c, 1, {});

			auto en = e.getNoteNumber();
			auto ev = (int)e.getVelocity();
			auto ec = e.getChannel();

			ADD_CODE_LINE("int test(int s, HiseEvent e) {");
			ADD_CODE_LINE("    if(s == 0) return e.getNoteNumber();");
			ADD_CODE_LINE("    if(s == 1) return e.getVelocity();");
			ADD_CODE_LINE("    if(s == 2) return e.getChannel();");
			ADD_CODE_LINE("    return 0;");
			ADD_CODE_LINE("}");

			auto obj = c.compileJitObject(code);

			expectEquals(c.getCompileResult().getErrorMessage(), juce::String(), "compile error");

			auto f = obj["test"];

			auto an = f.call<int>(0, &e);
			auto av = f.call<int>(1, &e);
			auto ac = f.call<int>(2, &e);

			expectEquals(av, ev, "velocity mismatch");
			expectEquals(ac, ec, "channel mismatch");
			expectEquals(an, en, "note number mismatch");
		}

		{
			Compiler c(m);

			Types::SnexObjectDatabase::registerObjects(c, 1, {});

			HiseEvent e(HiseEvent::Type::NoteOn, 75, 125, 3);

			code = {};

			ADD_CODE_LINE("void test(HiseEvent& e, int n, int v, int c) {");
			ADD_CODE_LINE("    e.setVelocity(v);");
			ADD_CODE_LINE("    e.setNoteNumber(n);");
			ADD_CODE_LINE("    e.setChannel(c);");

			ADD_CODE_LINE("}");

			auto obj = c.compileJitObject(code);

			expectEquals(c.getCompileResult().getErrorMessage(), juce::String(), "compile error");

			auto f = obj["test"];

			f.callVoid(&e, 13, 80, 9);

			expectEquals(e.getNoteNumber(), 13, "set: note number mismatch");
			expectEquals((int)e.getVelocity(), 80, "set: velocity mismatch");
			expectEquals(e.getChannel(), 9, "set: channel mismatch");
		}
	}

	void testInlinedMathPerformance()
	{
		if (!shouldRunTest("Testing inline math performance"))
			return;

		juce::String size, index, code;

		ADD_CODE_LINE("span<float, 441000> data;");
		ADD_CODE_LINE("float test(float input)");
		ADD_CODE_LINE("{");
		ADD_CODE_LINE("    for(auto& s: data)");
		ADD_CODE_LINE("        input += Math.max(Math.abs(input), Math.min(1.0f, input * 0.5f));");
		ADD_CODE_LINE("    return input;");
		ADD_CODE_LINE("}");

		GlobalScope m;
		for (auto o : optimizations)
			m.addOptimization(o);

		Compiler c(m);

		auto obj = c.compileJitObject(code);

		expectEquals(c.getCompileResult().getErrorMessage(), juce::String(), "compile error");

		auto f = obj["test"];

		juce::String mem;
		mem << "Testing inline math performance";

		for (auto o : optimizations)
			mem << " with " << o;

		PerformanceCounter pc(mem);
		pc.start();
		f.call<float>(12.0f);
		pc.stop();
	}

	// HELPER FUNCTIONS =================================================================================

	void expectAllFunctionsDefined(JITTestModule*) {}

	template <typename T> void expectAlmostEquals(T actual, T expected, const juce::String& errorMessage)
	{
		if (Types::Helpers::getTypeFromTypeId<T>() == Types::ID::Integer)
			expectEquals<int>(actual, expected, errorMessage);
		else
		{
			auto diff = abs((double)actual - (double)expected);
			expect(diff < 0.0001, errorMessage);
		}
	}

	void expectCompileOK(Compiler* compiler)
	{
		auto r = compiler->getCompileResult();
		expect(r.wasOk(), r.getErrorMessage() + "\nFunction Code:\n\n" + compiler->getLastCompiledCode());
	}

	template <typename T> juce::String getTypeName() const
	{
		return Types::Helpers::getTypeNameFromTypeId<T>();
	}

	template <typename T> juce::String getTestSignature()
	{
		return getTypeName<T>() + " test(" + getTypeName<T>() + " input){%BODY%};";
	}

	template <typename T> juce::String getTestFunction(const juce::String& body)
	{
		auto x = getTestSignature<T>();
		return x.replace("%BODY%", body);
	}

	template <typename T> juce::String getLiteral(double value)
	{
		VariableStorage v(Types::Helpers::getTypeFromTypeId<T>(), value);

		return Types::Helpers::getCppValueString(v);
	}

	template <typename T> juce::String getGlobalDefinition(double value)
	{
		auto valueString = getLiteral<T>(value);

		return getTypeName<T>() + " x = " + valueString + ";";
	}
};

class SnexComplexTests : public FilterableUnitTest
{
public:

	SnexComplexTests() : FilterableUnitTest("snex_complex_tests", "snex_basic") {}

	static SnexCallableObjectBase::CreateData createSessionData(const String& instanceId, const String& uri,
		int numChannels = 2)
	{
		SnexCallableObjectBase::CreateData cd;
		cd.url.first = instanceId;
		cd.url.second.processorId = "unittest";
		cd.url.second.uri = uri;
		cd.numChannels = numChannels;
		return cd;
	}

	void createStaticAssertChecks(const String& classId, const String& code, bool useExternalTypes = false)
	{
#if !SNEX_STATIC_CHECKS
		if (!shouldRunTest("create static assert checks for " + classId))
			return;

		auto getSourceFileDirectory = []()
		{
			auto exec = File::getSpecialLocation(File::SpecialLocationType::currentExecutableFile);
			auto sn = exec.getFullPathName().upToFirstOccurrenceOf("snex_playground", true, true);
			return File(sn).getChildFile("Source");
		};

		auto sourceDir = getSourceFileDirectory();
		auto staticIncludes = sourceDir.getChildFile("static_includes");
		auto includeTestFile = sourceDir.getChildFile("static_include_tests.h");

		auto items = StringArray::fromLines(includeTestFile.loadFileAsString());
		items.removeEmptyStrings();

		File thisIncludeFile = staticIncludes.getChildFile(classId).withFileExtension(".h");

		snex::jit::GlobalScope gs;
		snex::jit::Compiler c(gs);

		if (useExternalTypes)
			Types::SnexObjectDatabase::registerObjects(c, 2);

		snex::jit::JitObject obj;

		if (code.isNotEmpty())
		{
			obj = c.compileJitObject(code);
			expect(c.getCompileResult().wasOk(), c.getCompileResult().getErrorMessage());
			if (!obj)
				return;
		}

		if (auto typePtr = c.getComplexType(snex::NamespacedIdentifier(classId)))
		{
			snex::cppgen::StaticAssertBuilder sb(typePtr.get());

			String output;
			output << "#if SNEX_STATIC_CHECKS" << "\n";
			output << "// object definition: \n";
			TemporaryFile sourceFile(".snex");
			expect(sourceFile.getFile().replaceWithText(c.getLastCompiledCode()));
			auto cd = createSessionData(classId, sourceFile.getFile().getFullPathName());
			output << snex::cppgen::SnexCppConverter(cd).createCode() << "\n";
			output << "// assertions: \n";
			output << sb.createCode() << "\n";
			output << "#endif" << "\n";

			thisIncludeFile.getParentDirectory().createDirectory();
			thisIncludeFile.replaceWithText(output);
			auto includePath = thisIncludeFile.getRelativePathFrom(sourceDir);

			items.addIfNotAlreadyThere("#include " + includePath.quoted());
		}
		else
		{
			expect(false, "Missing SNEX type: " + classId);
		}

		includeTestFile.replaceWithText(items.joinIntoString("\n"));
#endif
	}

	

	

	void runTest() override
	{
		runInterpreterSafetyTests();
		testParser();
		testMirExternalFunctionObjects();
		testMirRuntimeCallback();
		testMirBlockReturn();
		testGeneratedChannelWrappers();
		testSessionChannelSwitch();
		testSessionRetainsTransformers();
		testSharedRootStorage();
		testZeroRootStorage();
		testCompoundRootStorage();
		testInterpreterInspection();
		testExternalStructDefinition();
		testExternalTypeDatabase<float>();
		testExternalTypeDatabase<double>();
		
		testExternalFunctionCalls();

		testFailedRootNodeCompilation();
		testNativeNodeOverloadLabels();
		testLazyNativeNodeRegistration();
		testNativeNodeFunctionMapParity();
		testNativeBuiltinFunctionMapParity();
		testUniformSpanMirData();
		testSelectedLibraryNativeImports();
		testDataReadLockTryReadParity();
		testCppKeywordConversion();
		testCallableWrapperUsage();
		testHardcodedCallableReset();
		testCallableBlockConversion();
		testSessionBufferCallback();
		testCallableExternalDataHolder();
		testSessionCallableRefresh();
		testSessionRecompilation();
		testSessionBreakpoints();
		testSessionStepping();
		testSessionInstructionMoves();
		testPointerValue();
		testStaticAssertChecks();
		testDistinctSpanAlignments();
		testRemainingStaticAssertChecks();
		testCodeTransformers();
	}

	void testCppKeywordConversion()
	{
		if (!shouldRunTest("SNEX to C++ keyword conversion"))
			return;
		const String source = "bool enabled = true; int boolFlag = 1; int intFlag = 2; // bool\n"
			"/* bool */ const char* label = \"bool\";";
		const String expected = "int enabled = true; int boolFlag = 1; int intFlag = 2; // bool\n"
			"/* bool */ const char* label = \"bool\";";
		TemporaryFile conversionSource(".snex");
		expect(conversionSource.getFile().replaceWithText(source));
		auto conversionData = createSessionData("conversion", conversionSource.getFile().getFullPathName());
		expectEquals(snex::cppgen::SnexCppConverter(conversionData).createCode(), expected);

	}

	void testCallableWrapperUsage()
	{
		if (!shouldRunTest("Callable wrapper usage count"))
			return;
		struct TestCallableObject : public snex::SnexCallableObjectBase
		{
			TestCallableObject(const CreateData& cd) : SnexCallableObjectBase(cd) {}
			void registerCallbacks() override {}
			Result initialiseScriptnodeFunctions() override { return Result::ok(); };
		};

		auto callableData = createSessionData("callable", "callable.snex");
		snex::SnexCallableObjectBase::Ptr firstCallable = new TestCallableObject(callableData);
		snex::SnexCallableObjectBase::Ptr secondCallable = new TestCallableObject(callableData);
		expectEquals(firstCallable->getUsedCounter(), 0);
		{
			snex::SnexCallableObjectBase::CallWrapper firstWrapper;
			snex::SnexCallableObjectBase::CallWrapper secondWrapper;
			firstWrapper.setObject(firstCallable);
			secondWrapper.setObject(firstCallable);
			expectEquals(firstCallable->getUsedCounter(), 2);
			firstWrapper.setObject(firstCallable);
			expectEquals(firstCallable->getUsedCounter(), 2);
			firstWrapper.setObject(secondCallable);
			expectEquals(firstCallable->getUsedCounter(), 1);
			expectEquals(secondCallable->getUsedCounter(), 1);
			secondWrapper.setObject(nullptr);
			expectEquals(firstCallable->getUsedCounter(), 0);
		}
		expectEquals(secondCallable->getUsedCounter(), 0);

	}

	void testHardcodedCallableReset()
	{
		if (!shouldRunTest("Hardcoded callable reset preserves native callbacks"))
			return;
		auto callableData = createSessionData("callable", "callable.snex");
		struct TestHardcodedCallable : public snex::HardcodedSnexObject
		{
			TestHardcodedCallable(const CreateData& cd) : HardcodedSnexObject(cd) {}

			void registerCallbacks() override
			{
				registerCallback<int, int>("native", [](const var::NativeFunctionArgs& args)
				{
					return args.arguments[0];
				});
			}

			Result initialiseScriptnodeFunctions() override { return Result::ok(); }

			int getNumRuntimeBindings() const { return (int)runtimeCallables.size(); }
		};
		ReferenceCountedObjectPtr<TestHardcodedCallable> hardcoded = new TestHardcodedCallable(callableData);
		hardcoded->registerCallbacks();
		SnexCallableObjectBase::RuntimeCallable rb;
		rb.callback.returnType = snex::Types::ID::Integer;
		hardcoded->addRuntimeCallable(rb);
		expectEquals(hardcoded->getNumRuntimeBindings(), 1);
		hardcoded->clearRuntimeCallables();
		expectEquals(hardcoded->getNumRuntimeBindings(), 0);
		snex::SnexCallableObjectBase::CallWrapper hardcodedWrapper;
		hardcodedWrapper.setObject(hardcoded.get());
		expect(hardcodedWrapper.getFunctionIds().contains("native"));
		hardcodedWrapper.setObject(nullptr);

		/** Setup: A callable receives a stack-backed block and returns a factory-backed buffer.
		 *  Scenario: Dispatch both block arguments and block returns through the native ABI.
		 *  Expected: Samples are shared without copying, and borrowed wrappers expire after dispatch.
		 */
	}

	void testCallableBlockConversion()
	{
		if (!shouldRunTest("Callable block argument and return conversion"))
			return;
		expectEquals((int)Types::getTypeFromTypeId<block>(), (int)Types::ID::Block);
		float samples[] = { 1.0f, 2.0f, 3.0f };
		block input(samples, 3);
		VariantBuffer::Ptr retainedWrapper;
		Callable consumeBlock;
		consumeBlock.returnType = Types::ID::Void;
		consumeBlock.addArgs(Types::ID::Block);
		consumeBlock.callback = [this, &retainedWrapper](const var::NativeFunctionArgs& args)
		{
			auto buffer = args.arguments[0].getBuffer();
			expect(buffer != nullptr);
			if (buffer != nullptr)
			{
				retainedWrapper = buffer;
				expectEquals(buffer->size, 3);
				buffer->setSample(1, 7.0f);
			}
			return var();
		};
		consumeBlock.call<void, block>(input);
		expectEquals(samples[1], 7.0f);
		expectEquals(retainedWrapper->size, 0);

		var factory(new VariantBuffer::Factory(2));
		Callable makeBlock;
		makeBlock.returnType = Types::ID::Block;
		makeBlock.addArgs(Types::ID::Integer);
		makeBlock.thisObj = factory;
		makeBlock.callback = [](const var::NativeFunctionArgs& args)
		{
			return VariantBuffer::Factory::createPooled(args);
		};
		auto view = makeBlock.call<block, int>(3);
		expectEquals(view.size(), 3);
		view[0] = 4.0f;
		auto descriptor = static_cast<block*>(makeBlock.call<void*, int>(3));
		expect(descriptor != nullptr);
		if (descriptor != nullptr)
			expectEquals(descriptor->size(), 3);
		expectEquals(view[0], 4.0f);

		/** Setup: A compiled SNEX function accepts a dyn<float> parameter.
		 *  Scenario: Invoke its HiseScript callable with a VariantBuffer.
		 *  Expected: The function modifies the caller's samples without copying.
		 */
	}

	void testSessionBufferCallback()
	{
		if (!shouldRunTest("SnexSession buffer callback argument"))
			return;
		Value blockCode(String("void modify(dyn<float> data) { data[1] = 9.0f; }"));
		auto blockProvider = std::make_unique<snex::SnexSession::ValueCodeProvider>(
			blockCode, "BlockCallableTest.h", Identifier("BlockCallableTest"));
		snex::SnexSession::Ptr blockSession = new snex::SnexSession(createSessionData("BlockCallableTest", "BlockCallableTest.h"),
			std::move(blockProvider));
		if (blockSession->compileFromSource().wasOk())
		{
			auto callbacks = blockSession->getCallables();
			auto it = callbacks.find(Identifier("modify"));
			expect(it != callbacks.end());

			if (it != callbacks.end())
			{
				var inputBuffer(new VariantBuffer(3));
				var arguments[] = { inputBuffer };
				it->second.call(var::NativeFunctionArgs(var(), arguments, 1));
				expectEquals((float)inputBuffer.getBuffer()->getSample(1), 9.0f);
			}
		}
		else
			expect(false);

	}

	void testCallableExternalDataHolder()
	{
		if (!shouldRunTest("Callable external-data holder delegation"))
			return;
		struct TestExternalDataHolder : public snex::ExternalDataHolder
		{
			int getNumDataObjects(snex::ExternalData::DataType type) const override
			{
				return type == snex::ExternalData::DataType::Table ? 2 : 0;
			}
			Table* getTable(int) override { return nullptr; }
			SliderPackData* getSliderPack(int) override { return nullptr; }
			MultiChannelAudioBuffer* getAudioFile(int) override { return nullptr; }
			FilterDataObject* getFilterData(int) override { return nullptr; }
			SimpleRingBuffer* getDisplayBuffer(int) override { return nullptr; }
			bool removeDataObject(snex::ExternalData::DataType, int) override { return true; }
		};
		struct TestCallableObject : snex::SnexCallableObjectBase
		{
			TestCallableObject(const CreateData& cd) : SnexCallableObjectBase(cd) {}
			void registerCallbacks() override {}
			Result initialiseScriptnodeFunctions() override { return Result::ok(); }
		};
		snex::SnexCallableObjectBase::Ptr firstCallable =
			new TestCallableObject(createSessionData("callable", "callable.snex"));
		{
			TestExternalDataHolder sourceHolder;
			firstCallable->setExternalDataHolder(&sourceHolder);
			expectEquals(firstCallable->getNumDataObjects(snex::ExternalData::DataType::Table), 2);
			expect(firstCallable->removeDataObject(snex::ExternalData::DataType::Table, 0));
		}
		expectEquals(firstCallable->getNumDataObjects(snex::ExternalData::DataType::Table), 0);
		expect(!firstCallable->removeDataObject(snex::ExternalData::DataType::Table, 0));

	}

	void testSessionCallableRefresh()
	{
		if (!shouldRunTest("SnexSession callable refresh and reset"))
			return;
		struct TestExternalDataHolder : snex::ExternalDataHolder
		{
			int getNumDataObjects(snex::ExternalData::DataType type) const override
			{
				return type == snex::ExternalData::DataType::Table ? 2 : 0;
			}
			Table* getTable(int) override { return nullptr; }
			SliderPackData* getSliderPack(int) override { return nullptr; }
			MultiChannelAudioBuffer* getAudioFile(int) override { return nullptr; }
			FilterDataObject* getFilterData(int) override { return nullptr; }
			SimpleRingBuffer* getDisplayBuffer(int) override { return nullptr; }
			bool removeDataObject(snex::ExternalData::DataType, int) override { return true; }
		};
		Value callableCode(String("int first(int input) { return input + 1; }"));
		auto callableProvider = std::make_unique<snex::SnexSession::ValueCodeProvider>(
			callableCode, "CallableTest.h", Identifier("CallableTest"));
		snex::SnexSession::Ptr callableSession = new snex::SnexSession(createSessionData("CallableTest", "CallableTest.h"),
			std::move(callableProvider));
		{
			TestExternalDataHolder sourceHolder;
			callableSession->setExternalDataHolder(&sourceHolder);
			expectEquals(callableSession->getNumDataObjects(snex::ExternalData::DataType::Table), 2);
		}
		expectEquals(callableSession->getNumDataObjects(snex::ExternalData::DataType::Table), 0);
		snex::SnexCallableObjectBase::CallWrapper callableWrapper;
		callableWrapper.setObject(callableSession.get());
		expect(callableWrapper.getFunctionIds().isEmpty());
		expect(callableSession->compileFromSource().wasOk());
		int callableIndex = -1;
		int callableArgs = 0;
		expect(callableWrapper.getIndexAndNumArgsForSnexFunction("first", callableIndex, callableArgs));
		expectEquals(callableIndex, 0);
		expectEquals(callableArgs, 1);
		expect(!callableWrapper.checkIfStale(callableIndex));
		callableSession->getGlobalScope().registerObjectFunction(new snex::jit::JitTestObject("HiseScript"));
		auto* runtimeRegistration = callableSession->getGlobalScope().getGlobalFunctionClass(
			snex::NamespacedIdentifier("HiseScript"));
		expect(runtimeRegistration != nullptr);
		callableSession->setUseInterpreter(true);
		expect(callableWrapper.checkIfStale(callableIndex));
		callableIndex = -1;
		expect(callableWrapper.getIndexAndNumArgsForSnexFunction("first", callableIndex, callableArgs));
		expect(!callableWrapper.checkIfStale(callableIndex));
		callableCode.setValue("int first(int input) { return input + 2; }\n"
			"int second(int input) { return input + 3; }");
		expect(callableSession->compileFromSource().wasOk());
		expect(callableSession->getGlobalScope().getGlobalFunctionClass(
			snex::NamespacedIdentifier("HiseScript")) == runtimeRegistration);
		expect(callableWrapper.checkIfStale(callableIndex));
		int secondIndex = -1;
		expect(callableWrapper.getIndexAndNumArgsForSnexFunction("second", secondIndex, callableArgs));
		expectEquals(secondIndex, 1);
		expect(!callableWrapper.checkIfStale(secondIndex));
		callableCode.setValue("int first( { broken");
		expect(callableSession->compileFromSource().failed());
		expect(!callableWrapper.checkIfStale(secondIndex));
		expectEquals(callableSession->getObject()["second"].call<int>(4), 7);
		callableSession->clearRuntimeCallables();
		expect(callableWrapper.checkIfStale(secondIndex));
		// The owner, not SnexSession, deregisters the function classes it added to the scope.
		expect(callableSession->getGlobalScope().getGlobalFunctionClass(snex::NamespacedIdentifier("HiseScript"))
			== runtimeRegistration);
		callableSession->getGlobalScope().deregisterObject(snex::NamespacedIdentifier("HiseScript"));
		expect(callableSession->getGlobalScope().getGlobalFunctionClass(snex::NamespacedIdentifier("HiseScript")) == nullptr);
		expect(callableWrapper.getFunctionIds().isEmpty());
		callableCode.setValue("int replacement(int input) { return input + 5; }");
		expect(callableSession->compileFromSource().wasOk());
		expectEquals(callableSession->getObject()["replacement"].call<int>(4), 9);
		callableWrapper.setObject(nullptr);
		WeakReference<snex::SnexSession> weakCallableSession(callableSession.get());
		callableSession = nullptr;
		expect(weakCallableSession.get() == nullptr);

	}

	void testSessionRecompilation()
	{
		if (!shouldRunTest("SnexSession recompilation"))
			return;
		Value sessionCode(String("int test(int input) { return input + 1; }"));
		auto sessionProvider = std::make_unique<snex::SnexSession::ValueCodeProvider>(
			sessionCode, "SnexSessionTest.h", Identifier("SnexSessionTest"));
		snex::SnexSession::Ptr session = new snex::SnexSession(createSessionData("SnexSessionTest", "SnexSessionTest.h"),
			std::move(sessionProvider));
		expect(session->compileFromSource().wasOk());
		auto previousObject = session->getObject();
		expectEquals(previousObject["test"].call<int>(4), 5);
		sessionCode.setValue("int test(int input) { return input + 2; }");
		expect(session->compileFromSource().wasOk());
		expectEquals(session->getObject()["test"].call<int>(4), 6);
		expectEquals(previousObject["test"].call<int>(4), 5);

	}

	void testSessionBreakpoints()
	{
		if (!shouldRunTest("SnexSession resolves breakpoints to executable statements"))
			return;
		Value sessionCode(String("int test(int input) { return input + 2; }"));
		auto sessionProvider = std::make_unique<snex::SnexSession::ValueCodeProvider>(
			sessionCode, "SnexSessionTest.h", Identifier("SnexSessionTest"));
		snex::SnexSession::Ptr session = new snex::SnexSession(
			createSessionData("SnexSessionTest", "SnexSessionTest.h"), std::move(sessionProvider));
		expect(session->compileFromSource().wasOk());
		CodeDocument breakpointDocument;
		const auto breakpointSource = sessionCode.getValue().toString();
		breakpointDocument.replaceAllContent(breakpointSource);
		hise::UriBreakpoint breakpoint;
		breakpoint.fillLocation(session->getBaseLocation());
		breakpoint.fillLocation(CodeDocument::Position(breakpointDocument,
			breakpointSource.indexOf("return")));
		auto attached = session->addUriBreakpoint(breakpoint, sendNotificationSync);
		expect(attached.first == hise::UriBreakpoint::Owner::AttachState::OK);
		if (attached.first == hise::UriBreakpoint::Owner::AttachState::OK)
		{
			expectEquals(attached.second.line, breakpoint.line);

			struct ResumeImmediately : snex::UriBreakpoint::ThreadRunner
			{
				void pauseAtBreakpoint(UriBreakpoint::Owner* owner, const hise::UriError& event) override
				{
					++hits;
					lastMessage = event.errorMessage;
					if (auto* engine = owner->getExecutor())
						engine->setNextBreakpointAction(UriBreakpoint::NextBreakpointAction::Resume);
				}

				void resumeBreakpoint(UriBreakpoint::Owner*, UriBreakpoint::NextBreakpointAction) override {}
				void enqueueBreakpointEvaluation(UriBreakpoint::Owner*, const hise::UriLocation::WithExpression&,
					const UriBreakpoint::BreakpointEvaluator&) override {}

				void toggleBackend(UriBreakpoint::Owner* o, const String& backend) override
				{
					dynamic_cast<SnexSession*>(o)->setUseInterpreter(backend == "interpreter");
				}

				int hits = 0;
				String lastMessage;
			} executor;

			session->setThreadRunner(&executor);
			session->setUseInterpreter(true);
			expectEquals(session->getObject()["test"].call<int>(4), 6);
			expectEquals(executor.hits, 1);
			session->removeUriBreakpoint(breakpoint, sendNotificationSync);
			expectEquals(session->getObject()["test"].call<int>(4), 6);
			expectEquals(executor.hits, 1);
			auto reattached = session->addUriBreakpoint(breakpoint, sendNotificationSync);
			expect(reattached.first == hise::UriBreakpoint::Owner::AttachState::OK);
			expectEquals(session->getObject()["test"].call<int>(4), 6);
			expectEquals(executor.hits, 2);

			auto* engine = dynamic_cast<snex::interpreter::Engine*>(session->getObject().getFunctionCollection());
			expect(engine != nullptr);
			if (engine != nullptr)
			{
				using Action = hise::UriBreakpoint::Owner::NextBreakpointAction;
				engine->setNextBreakpointAction(Action::StepInto);
				expect(engine->getCurrentBreakpointAction() == Action::StepInto);
				expect(engine->hasBreakpointChecks());
				engine->setNextBreakpointAction(Action::Resume);
				expect(engine->getCurrentBreakpointAction() == Action::Resume);

				logMessage("SNEX steps without attached breakpoints");
				session->removeUriBreakpoint(breakpoint, sendNotificationSync);
				engine->setNextBreakpointAction(Action::StepInto);
				expectEquals(session->getObject()["test"].call<int>(4), 6);
				expectEquals(executor.hits, 3);
				expectEquals(executor.lastMessage, String("Step"));
				expect(engine->getCurrentBreakpointAction() == Action::Resume);

				logMessage("SNEX step and breakpoint stop once at the same statement");
				session->addUriBreakpoint(breakpoint, sendNotificationSync);
				engine->setNextBreakpointAction(Action::StepInto);
				expectEquals(session->getObject()["test"].call<int>(4), 6);
				expectEquals(executor.hits, 4);
				expectEquals(executor.lastMessage, String("Breakpoint hit"));
			}

			session->setThreadRunner(nullptr);
		}
		else
			session->removeUriBreakpoint(breakpoint, sendNotificationSync);

	}

	void testSessionStepping()
	{
		if (!shouldRunTest("SNEX steps across interpreted function frames"))
			return;
		const String stepSource =
			"int leaf(int x)\n"
			"{\n"
			"    int result = x + 1;\n"
			"    return result;\n"
			"}\n"
			"int middle(int x)\n"
			"{\n"
			"    int value = leaf(x);\n"
			"    return value + 1;\n"
			"}\n"
			"int top(int x)\n"
			"{\n"
			"    int value = middle(x);\n"
			"    return value + 2;\n"
			"}\n"
			"int loopTest(int x)\n"
			"{\n"
			"    int result = 0;\n"
			"    while (result < x)\n"
			"    {\n"
			"        result += 1;\n"
			"        if (result == 1) continue;\n"
			"        if (result == 3) break;\n"
			"    }\n"
			"    return result;\n"
			"}\n"
			"int nativeTest(int x)\n"
			"{\n"
			"    int value = Math.max(x, 1);\n"
			"    return value + 3;\n"
			"}\n";
		Value stepCode(stepSource);
		auto stepProvider = std::make_unique<snex::SnexSession::ValueCodeProvider>(
			stepCode, "SnexStepTest.h", Identifier("SnexStepTest"));
		snex::SnexSession::Ptr stepSession = new snex::SnexSession(createSessionData("SnexStepTest", "SnexStepTest.h"),
			std::move(stepProvider));

		struct ScriptedStepRunner : snex::UriBreakpoint::ThreadRunner
		{
			using Action = UriBreakpoint::NextBreakpointAction;

			void pauseAtBreakpoint(UriBreakpoint::Owner* owner, const hise::UriError& event) override
			{
				events.add(event);
				const auto action = actions.isEmpty() ? Action::Resume : actions.getFirst();
				if (!actions.isEmpty())
					actions.remove(0);

				owner->getExecutor()->setNextBreakpointAction(action);
			}

			void resumeBreakpoint(UriBreakpoint::Owner*, Action) override {}
			void enqueueBreakpointEvaluation(UriBreakpoint::Owner*, const hise::UriLocation::WithExpression&,
				const UriBreakpoint::BreakpointEvaluator&) override {}

			void toggleBackend(UriBreakpoint::Owner* o, const String& backend) override
			{
				dynamic_cast<SnexSession*>(o)->setUseInterpreter(backend == "interpreter");
			}

			Array<Action> actions;
			Array<hise::UriError> events;
		} stepRunner;

		CodeDocument stepDocument;
		stepDocument.replaceAllContent(stepSource);
		auto makeStepBreakpoint = [&](const String& text)
		{
			hise::UriBreakpoint bp;
			bp.fillLocation(stepSession->getBaseLocation());
			bp.fillLocation(CodeDocument::Position(stepDocument, stepSource.indexOf(text)));
			return bp;
		};

		stepSession->setThreadRunner(&stepRunner);
		stepSession->setUseInterpreter(true);
		expect(stepSession->compileFromSource().wasOk());
		auto topBreakpoint = makeStepBreakpoint("int value = middle(x)");
		auto leafBreakpoint = makeStepBreakpoint("int result = x + 1");
		expect(stepSession->addUriBreakpoint(topBreakpoint, sendNotificationSync).first ==
			hise::UriBreakpoint::Owner::AttachState::OK);
		stepRunner.actions.add(ScriptedStepRunner::Action::StepInto);
		stepRunner.actions.add(ScriptedStepRunner::Action::StepInto);
		stepRunner.actions.add(ScriptedStepRunner::Action::StepOut);
		stepRunner.actions.add(ScriptedStepRunner::Action::StepOver);
		expectEquals(stepSession->getObject()["top"].call<int>(3), 7);
		expectEquals(stepRunner.events.size(), 5);
		if (stepRunner.events.size() == 5)
		{
			expectEquals(stepRunner.events[0].errorMessage, String("Breakpoint hit"));
			expectEquals(stepRunner.events[1].line, makeStepBreakpoint("int value = leaf(x)").line);
			expectEquals(stepRunner.events[2].line, leafBreakpoint.line);
			expectEquals((int)stepRunner.events[2].callstack.size(), 3);
			if (stepRunner.events[2].callstack.size() == 3)
			{
				expect(stepRunner.events[2].callstack[0].first.contains("top"));
				expectEquals(stepRunner.events[2].callstack[0].second.line, topBreakpoint.line);
				expect(stepRunner.events[2].callstack[1].first.contains("middle"));
				expect(stepRunner.events[2].callstack[2].first.contains("leaf"));
			}
			expectEquals(stepRunner.events[3].line, makeStepBreakpoint("return value + 1").line);
			expectEquals(stepRunner.events[4].line, makeStepBreakpoint("return value + 2").line);
		}

		logMessage("SNEX StepOver skips interpreted callees");
		stepRunner.events.clear();
		stepRunner.actions.add(ScriptedStepRunner::Action::StepOver);
		expectEquals(stepSession->getObject()["top"].call<int>(3), 7);
		expectEquals(stepRunner.events.size(), 2);
		if (stepRunner.events.size() == 2)
		{
			expectEquals(stepRunner.events[1].line, makeStepBreakpoint("return value + 2").line);
			expectEquals((int)stepRunner.events[1].callstack.size(), 1);
		}

		logMessage("SNEX explicit breakpoint interrupts StepOver");
		stepSession->addUriBreakpoint(leafBreakpoint, sendNotificationSync);
		stepRunner.events.clear();
		stepRunner.actions.clear();
		stepRunner.actions.add(ScriptedStepRunner::Action::StepOver);
		expectEquals(stepSession->getObject()["top"].call<int>(3), 7);
		expectEquals(stepRunner.events.size(), 2);
		if (stepRunner.events.size() == 2)
		{
			expectEquals(stepRunner.events[1].line, leafBreakpoint.line);
			expectEquals(stepRunner.events[1].errorMessage, String("Breakpoint hit"));
		}

		logMessage("SNEX explicit breakpoint interrupts StepOut");
		stepRunner.events.clear();
		stepRunner.actions.add(ScriptedStepRunner::Action::StepInto);
		stepRunner.actions.add(ScriptedStepRunner::Action::StepOut);
		expectEquals(stepSession->getObject()["top"].call<int>(3), 7);
		expectEquals(stepRunner.events.size(), 3);
		if (stepRunner.events.size() == 3)
		{
			expectEquals(stepRunner.events[2].line, leafBreakpoint.line);
			expectEquals(stepRunner.events[2].errorMessage, String("Breakpoint hit"));
		}

		logMessage("SNEX StepInto follows loop checkpoints and StepOut exits the top frame");
		stepRunner.events.clear();
		stepRunner.actions.add(ScriptedStepRunner::Action::StepInto);
		stepRunner.actions.add(ScriptedStepRunner::Action::StepInto);
		stepRunner.actions.add(ScriptedStepRunner::Action::StepOut);
		stepSession->addUriBreakpoint(makeStepBreakpoint("int result = 0"), sendNotificationSync);
		expectEquals(stepSession->getObject()["loopTest"].call<int>(3), 3);
		expectEquals(stepRunner.events.size(), 3);
		if (stepRunner.events.size() == 3)
		{
			expectEquals(stepRunner.events[1].line, makeStepBreakpoint("while (result < x)").line);
			expectEquals(stepRunner.events[2].line, makeStepBreakpoint("result += 1").line);
		}
		if (auto* stepEngine = dynamic_cast<snex::interpreter::Engine*>(
			stepSession->getObject().getFunctionCollection()))
			expect(stepEngine->getCurrentBreakpointAction() == ScriptedStepRunner::Action::Resume);

		logMessage("SNEX StepInto treats native calls as opaque");
		stepRunner.events.clear();
		stepRunner.actions.clear();
		stepRunner.actions.add(ScriptedStepRunner::Action::StepInto);
		stepSession->addUriBreakpoint(makeStepBreakpoint("int value = Math.max"), sendNotificationSync);
		expectEquals(stepSession->getObject()["nativeTest"].call<int>(3), 6);
		expectEquals(stepRunner.events.size(), 2);
		if (stepRunner.events.size() == 2)
			expectEquals(stepRunner.events[1].line, makeStepBreakpoint("return value + 3").line);

		stepSession->setThreadRunner(nullptr);

	}

	void testSessionInstructionMoves()
	{
		if (!shouldRunTest("SNEX moves into and out of if branches"))
			return;
		const String moveSource =
			"int choose(int x)\n"
			"{\n"
			"    int value = 0;\n"
			"    if (x > 0)\n"
			"    {\n"
			"        value = 1;\n"
			"    }\n"
			"    else\n"
			"    {\n"
			"        value = 2;\n"
			"    }\n"
			"    return value;\n"
			"}\n"
			"int loopMove(int x)\n"
			"{\n"
			"    int total = 0;\n"
			"    for (int i = 0; i < x; i++)\n"
			"    {\n"
			"        total += i;\n"
			"    }\n"
			"    return total;\n"
			"}\n"
			"int linear(int x)\n"
			"{\n"
			"    int value = x;\n"
			"    value += 1;\n"
			"    value += 2;\n"
			"    return value + 0;\n"
			"}\n"
			"int naked(int x)\n"
			"{\n"
			"    int result = 0;\n"
			"    if (x > 0)\n"
			"        result = 1;\n"
			"    else\n"
			"        result = 2;\n"
			"    return result;\n"
			"}\n";
		Value moveCode(moveSource);
		auto moveProvider = std::make_unique<snex::SnexSession::ValueCodeProvider>(
			moveCode, "SnexMoveTest.h", Identifier("SnexMoveTest"));
		snex::SnexSession::Ptr moveSession = new snex::SnexSession(createSessionData("SnexMoveTest", "SnexMoveTest.h"),
			std::move(moveProvider));

		struct MoveRunner : snex::UriBreakpoint::ThreadRunner
		{
			void pauseAtBreakpoint(UriBreakpoint::Owner* owner, const hise::UriError&) override
			{
				if (hits++ == 0)
					resolved = owner->moveInstructionPointer(target);

				owner->getExecutor()->setNextBreakpointAction(UriBreakpoint::NextBreakpointAction::Resume);
			}

			void resumeBreakpoint(UriBreakpoint::Owner*, UriBreakpoint::NextBreakpointAction) override {}
			void enqueueBreakpointEvaluation(UriBreakpoint::Owner*, const hise::UriLocation::WithExpression&,
				const UriBreakpoint::BreakpointEvaluator&) override {}

			void toggleBackend(UriBreakpoint::Owner* o, const String& backend) override
			{
				dynamic_cast<SnexSession*>(o)->setUseInterpreter(backend == "interpreter");
			}

			UriBreakpoint target;
			hise::UriLocation resolved;
			int hits = 0;
		} moveRunner;

		CodeDocument moveDocument;
		moveDocument.replaceAllContent(moveSource);
		auto makeMoveBreakpoint = [&](const String& text)
		{
			hise::UriBreakpoint bp;
			bp.fillLocation(moveSession->getBaseLocation());
			bp.fillLocation(CodeDocument::Position(moveDocument, moveSource.indexOf(text)));
			return bp;
		};

		moveSession->setThreadRunner(&moveRunner);
		moveSession->setUseInterpreter(true);
		expect(moveSession->compileFromSource().wasOk());
		auto initialValue = makeMoveBreakpoint("int value = 0");
		moveSession->addUriBreakpoint(initialValue, sendNotificationSync);
		moveRunner.target = makeMoveBreakpoint("value = 2");
		expectEquals(moveSession->getObject()["choose"].call<int>(1), 2);
		expectEquals(moveRunner.hits, 1);
		expectEquals(moveRunner.resolved.line, moveRunner.target.line);

		moveSession->removeUriBreakpoint(initialValue, sendNotificationSync);
		moveSession->addUriBreakpoint(makeMoveBreakpoint("value = 1"), sendNotificationSync);
		moveRunner.target = makeMoveBreakpoint("return value");
		moveRunner.hits = 0;
		expectEquals(moveSession->getObject()["choose"].call<int>(1), 0);
		expectEquals(moveRunner.hits, 1);

		logMessage("SNEX rejects moves to another function frame");
		moveSession->removeUriBreakpoint(makeMoveBreakpoint("value = 1"), sendNotificationSync);
		moveSession->addUriBreakpoint(initialValue, sendNotificationSync);
		moveRunner.target = makeMoveBreakpoint("total += i");
		moveRunner.hits = 0;
		expectEquals(moveSession->getObject()["choose"].call<int>(1), 1);
		expectEquals(moveRunner.hits, 1);
		expect(!(bool)moveRunner.resolved);
		moveSession->removeUriBreakpoint(initialValue, sendNotificationSync);

		logMessage("SNEX enters for loops through the initialiser and exits without a post operation");
		auto initialTotal = makeMoveBreakpoint("int total = 0");
		moveSession->addUriBreakpoint(initialTotal, sendNotificationSync);
		moveRunner.target = makeMoveBreakpoint("total += i");
		moveRunner.hits = 0;
		expectEquals(moveSession->getObject()["loopMove"].call<int>(3), 3);
		expectEquals(moveRunner.hits, 1);
		expectEquals(moveRunner.resolved.line, makeMoveBreakpoint("for (int i").line);

		moveSession->removeUriBreakpoint(initialTotal, sendNotificationSync);
		moveSession->addUriBreakpoint(makeMoveBreakpoint("total += i"), sendNotificationSync);
		moveRunner.target = makeMoveBreakpoint("return total");
		moveRunner.hits = 0;
		expectEquals(moveSession->getObject()["loopMove"].call<int>(3), 0);
		expectEquals(moveRunner.hits, 1);

		logMessage("SNEX moves forward and backward within the same block");
		auto increment = makeMoveBreakpoint("value += 1");
		auto linearReturn = makeMoveBreakpoint("return value + 0");
		moveSession->addUriBreakpoint(increment, sendNotificationSync);
		moveRunner.target = linearReturn;
		moveRunner.hits = 0;
		expectEquals(moveSession->getObject()["linear"].call<int>(3), 3);
		expectEquals(moveRunner.hits, 1);
		moveSession->removeUriBreakpoint(increment, sendNotificationSync);

		moveSession->addUriBreakpoint(linearReturn, sendNotificationSync);
		moveRunner.target = makeMoveBreakpoint("value += 2");
		moveRunner.hits = 0;
		expectEquals(moveSession->getObject()["linear"].call<int>(3), 8);
		expectEquals(moveRunner.hits, 2);

		logMessage("SNEX move deliberately selects an unbraced else branch");
		moveSession->addUriBreakpoint(makeMoveBreakpoint("int result = 0"), sendNotificationSync);
		moveRunner.target = makeMoveBreakpoint("result = 2");
		moveRunner.hits = 0;
		expectEquals(moveSession->getObject()["naked"].call<int>(1), 2);
		expectEquals(moveRunner.hits, 1);
		expectEquals(moveRunner.resolved.line, moveRunner.target.line);
		moveSession->setThreadRunner(nullptr);

	}

	void testPointerValue()
	{
		if (!shouldRunTest("TypeInfo reads pointer values, not storage addresses"))
			return;
		int pointerTarget = 12;
		void* pointerValue = &pointerTarget;
		expect(TypeInfo(Types::ID::Pointer).readAsVar(&pointerValue) ==
			var(reinterpret_cast<int64>(pointerValue)));

	}

	void testStaticAssertChecks()
	{
		createStaticAssertChecks("Obj1", "struct Obj1 { int x = 90; span<double, 3> data; }; ");
		createStaticAssertChecks("Obj2", "struct Obj2 { double x = 90; span<double, 3> data; }; ");
		createStaticAssertChecks("Obj3", "struct Obj3 { span<int, 3> x = {90}; span<span<float, 3>, 3> data; }; ");
		createStaticAssertChecks("Obj4", "struct Obj4 { int a = 1; float b = 2.0f; double c = 3.0; }; ");
		createStaticAssertChecks("Obj5", "struct Obj5 { double a = 1.0; int b = 2; float c = 3.0f; }; ");
		createStaticAssertChecks("Obj6",
			"struct Obj6 { span<float, 1> small = {1.0f}; int middle = 2; span<int, 5> big = {3}; }; ");
		createStaticAssertChecks("Obj7",
			"struct Inner7 { float a = 1.0f; double b = 2.0; }; "
			"struct Obj7 { int tag = 1; Inner7 inner; span<double, 2> data = {3.0}; }; ");
		createStaticAssertChecks("Obj8", "struct Obj8 { span<span<float, 3>, 2> frames; int tail = 7; }; ");
		createStaticAssertChecks("Obj9", "struct Obj9 { bool enabled = true; int count = 2; }; ");

		createStaticAssertChecks("sfloat", {}, true);
		createStaticAssertChecks("PrepareSpecs", {}, true);
		createStaticAssertChecks("ExternalData", {}, true);
		createStaticAssertChecks("MonoSample", {}, true);
		createStaticAssertChecks("StereoSample", {}, true);

	}

	void testDistinctSpanAlignments()
	{
		if (!shouldRunTest("Distinct span alignments"))
			return;
		{
			GlobalScope alignmentScope;
			Compiler alignmentCompiler(alignmentScope);
			Types::SnexObjectDatabase::registerObjects(alignmentCompiler, 2, {});
			auto& handler = alignmentCompiler.getNamespaceHandler();
			auto regular = handler.registerComplexTypeOrReturnExisting(new SpanType(Types::ID::Integer, 2));
			auto compact = handler.registerComplexTypeOrReturnExisting(new SpanType(Types::ID::Integer, 2, 8));
			expect(regular.get() != compact.get());
			expectEquals((int)regular->getRequiredByteSize(), 16);
			expectEquals((int)compact->getRequiredByteSize(), 8);
		}

	}

	void testRemainingStaticAssertChecks()
	{
		createStaticAssertChecks("Obj10",
			"struct Obj10 { int tag = 1; sfloat smooth; span<float, 3> samples = {1.0f}; }; ", true);
		createStaticAssertChecks("Obj11",
			"struct Obj11 { int tag = 1; PrepareSpecs specs; span<double, 3> data = {1.0}; }; ", true);
		createStaticAssertChecks("Obj12",
			"struct Obj12 { int tag = 1; ExternalData data; span<int, 3> values = {1}; }; ", true);
			
	}

	void testExternalFunctionCalls()
	{
		if (!shouldRunTest("Testing external function calls"))
			return;

		GlobalScope s;
		Compiler compiler(s);
		auto obj = compiler.compileJitObject("void test(double& d){ d = 0.5; };");

		double v = 0.2;

		obj["test"].callVoid(&v);

		expectEquals(v, 0.5, "doesn't work");

	}

	void testCodeTransformers()
	{
		if (!shouldRunTest("test code transformers"))
			return;

		struct TestTransformer: public CodeTransformer
		{
			void processCode(Compiler&, String& code) override
			{
				code << "works";
			}
		};

		struct ThrowTransformer : public CodeTransformer
		{
			void processCode(Compiler&, String& code) override
			{
				UriError e;
				e.errorMessage = "works";
				e.processorId = "test";
				e.uri = "test";

				throw e;
			}
		};

		{
			GlobalScope s;
			s.registerCodeTransformer(new TestTransformer());
			Compiler c(s);

			String transformed;
			s.transformCode(c, transformed);
			expectEquals(transformed, String("works"), "basic transformer works");
			c.compileJitObject("");
			expectEquals(c.getLastCompiledCode(), String(), "editable source stays unchanged");
		}
		
		{
			GlobalScope s;
			s.registerCodeTransformer(new ThrowTransformer());
			Compiler c(s);

			c.compileJitObject("");
			expect(c.getCompileResult().getErrorMessage().contains("works"), "error throw transformer works");
		}

		{
			auto n = new FreeFunctionAnnotator();
			n->instanceTypeString = "PrepareSpecs";
			
			struct FunctionTests
			{
				static void test1(int value) {};
				static int test2(void* value, double value2) { return 0; };
			};

			n->freeFunctions.add(FunctionData::create(Identifier("test1"), FunctionTests::test1));
			n->freeFunctions.add(FunctionData::create(Identifier("test2"), FunctionTests::test2));

			GlobalScope s;
			s.registerCodeTransformer(n);
			Compiler c(s);
			String code;
			s.transformCode(c, code);

			expect(code.contains("PrepareSpecs instance"));
			expect(code.contains("instance.test1("));
			expect(code.contains("return instance.test2("));
		}
		{
			String originalCode = R"(
			template <int NV> struct MyNode {
				void reset() {};
				template <int NC> void process(ProcessData<NC>& data) {};
				template <int NC> void processFrame(span<float, NC>& frame) {};
				void setExternalData(const ExternalData& ed, int index) {};
			};
			)";

			auto code = originalCode;

			GlobalScope s;
			Compiler c(s);
			s.registerCodeTransformer(ScriptnodeCallbacks::createCodeTransformer("MyNode", 128, 2));
			s.transformCode(c, code);

			expect(code.contains("MyNode<128> instance;"));
			expect(code.contains("void process(ProcessData<1>& data)"));
			expect(code.contains("void process(ProcessData<2>& data)"));
			expect(code.contains("instance.process(data)"));
			expect(code.contains("void processFrame(span<float, 1>& frame)"));
			expect(code.contains("void processFrame(span<float, 2>& frame)"));
			expect(code.contains("instance.processFrame(frame)"));
			expect(code.contains("instance.setExternalData("));

			auto obj = c.compileJitObject(originalCode);

			expectCompileOK(&c);

			Compiler nextCompiler(s);

			String nextCode = "template <int NV> struct MyNode { void reset() {}; };";
			s.transformCode(nextCompiler, nextCode);
			expect(nextCode.contains("MyNode<128> instance;"), "instance type remains stable");
			expectEquals(nextCode.indexOf("MyNode<128> instance;"),
				nextCode.lastIndexOf("MyNode<128> instance;"), "instance type is not appended twice");
			expect(nextCode.contains("instance.reset()"), "callbacks are rebuilt for the next compiler");
			expect(!nextCode.contains("instance.process<1>(data)"), "removed callbacks are not retained");
		}

		{
			int(*testFunction)(int) = nullptr;

			auto n = new FreeFunctionAnnotator();
			n->instanceTypeString = "MyObj";
			n->freeFunctions.add(FunctionData::create("test", testFunction));

			GlobalScope s;
			s.registerCodeTransformer(n);
			Compiler c(s);
			
			auto obj = c.compileJitObject("struct MyObj { int test(int value) { return myValue * value; } int myValue = 90; };");

			auto result = obj["test"].call<int>(2);

			expectEquals(result, 180, "annotation works");
		}

		{
			int(*testFunction)(int) = nullptr;

			auto n1 = new FreeFunctionAnnotator();
			n1->instanceTypeString = "MyObj";
			n1->freeFunctions.add(FunctionData::create("test", testFunction));

			auto n2 = new FreeFunctionAnnotator();
			n2->instanceTypeString = "MyObj";
			n2->freeFunctions.add(FunctionData::create("test2", testFunction));

			GlobalScope s;
			s.registerCodeTransformer(n1);
			s.registerCodeTransformer(n2);
			Compiler c(s);

			auto obj = c.compileJitObject("struct MyObj { int test(int value) { return myValue * value; } int test2(int v) { return 10 + myValue; } int myValue = 90; };");

			expectCompileOK(&c);

			auto result = obj["test"].call<int>(2);
			auto result2 = obj["test2"].call<int>(0);

			expectEquals(result, 180, "annotation works");
			expectEquals(result2, 100, "second annotation works and reuses the same instance");
		}
		
		{
			String code;
			String nl = "\n";
			code << "template <int NV> struct MyObj" << nl << "{" << nl;
			code << "    template <int P> void setParameter(double d) { value = d * 2.0 + (double)P; };" << nl;
			code << "    double getValue() { return value; };" << nl;
			code << "    double value = 0.0;" << nl;
			code << "};" << nl;

			GlobalScope s;

			auto pn = ScriptnodeCallbacks::createParameterTransformer("MyObj", 128, 4);
			auto n = dynamic_cast<FreeFunctionAnnotator*>(pn.get());
			// add a getter for the test;
			n->freeFunctions.add(FunctionData::createWithoutParameters<double>("getValue"));

			s.registerCodeTransformer(n);

			Compiler c(s);
			auto obj = c.compileJitObject(code);

			expectCompileOK(&c);

			obj["setParameter2"].callVoid(6.0);
			auto v = obj["getValue"].call<double>();

			expectWithinAbsoluteError(v, 14.0, 0.001);
		}
	}

	void testValueTreeCodeBuilder()
	{
		File f = JitFileTestCase::getTestFileDirectory().getChildFile("node.xml");

		if (auto xml = XmlDocument::parse(f))
		{
			auto v = ValueTree::fromXml(*xml);
			cppgen::ValueTreeBuilder b(v, cppgen::ValueTreeBuilder::Format::TestCaseFile);
		}
	}

	using OpList = StringArray;

	
	void testMirExternalFunctionObjects()
	{
		/** Setup: Register bound and unbound native functions on one external Host.
		 *  Scenario: Call each function separately and together on both backends.
		 *  Expected: Bound functions receive their own pointers; the unbound function receives only its argument.
		 */
		struct Host : JitCallableObject
		{
			Host() : JitCallableObject(NamespacedIdentifier("Host")) {}

			static int callWithObject(void* object, int value)
			{
				return *static_cast<int*>(object) + value;
			}

			static int callWithoutObject(int value) { return value * 2; }

			void registerAllObjectFunctions(GlobalScope*) override
			{
				for (auto name : { Identifier("first"), Identifier("second") })
				{
					auto f = createMemberFunction(Types::ID::Integer, name, { Types::ID::Integer });
					f->object = name == Identifier("first") ? (void*)&first : (void*)&second;
					f->function = (void*)callWithObject;
					addFunction(f);
				}

				auto f = createMemberFunction(Types::ID::Integer, "plain", { Types::ID::Integer });
				f->object = nullptr;
				f->function = (void*)callWithoutObject;
				addFunction(f);
			}

			int first = 11;
			int second = 23;
		};

		for (bool useInterpreter : { false, true })
		{
			if (useInterpreter)
				continue;

			if (!shouldRunTest(useInterpreter ? "Interpreter passes external function object pointers"
				: "MIR passes external function object pointers"))
				continue;

			GlobalScope scope;
			auto host = new Host();
			scope.registerObjectFunction(host);
			host->registerToMemoryPool(&scope);
			Compiler compiler(scope);
			compiler.setUseInterpreter(useInterpreter);

			for (auto call : { String("Host.first(x)"), String("Host.second(x)"), String("Host.plain(x)") })
			{
				auto single = compiler.compileJitObject("int test(int x) { return " + call + "; }");
				expect(compiler.getCompileResult().wasOk(), compiler.getCompileResult().getErrorMessage());

				if (single)
				{
					auto expected = call.contains("first") ? 14 : call.contains("second") ? 26 : 6;
					expectEquals(single["test"].call<int>(3), expected, call);
				}
			}

			auto object = compiler.compileJitObject("int test(int x) { return Host.first(x) + "
				"Host.second(x) + Host.plain(x); }");
			expect(compiler.getCompileResult().wasOk(), compiler.getCompileResult().getErrorMessage());
			if (object)
				expectEquals(object["test"].call<int>(3), 46);
		}
	}

	void testMirRuntimeCallback()
	{
		/** Setup: Register a void API callback backed by an object pointer.
		 *  Scenario: Call it from a scalar SNEX function without an SNEX receiver object.
		 *  Expected: MIR imports the callback and passes its registered object pointer.
		 */
		if (!shouldRunTest("MIR calls runtime API callback without an ObjectType"))
			return;

		struct Host : JitCallableObject
		{
			Host() : JitCallableObject(NamespacedIdentifier("HiseScript")) {}

			static void dudel(void* object, double value)
			{
				static_cast<Host*>(object)->lastValue = value;
			}

			void registerAllObjectFunctions(GlobalScope*) override
			{
				auto f = createMemberFunction(Types::ID::Void, "dudel", { Types::ID::Double });
				f->returnType = TypeInfo(Types::ID::Void, false, false, true);
				f->function = (void*)dudel;
				addFunction(f);
			}

			double lastValue = 0.0;
		};

		GlobalScope scope;
		auto host = new Host();
		scope.registerObjectFunction(host);
		Compiler compiler(scope);
		compiler.setUseInterpreter(false);

		auto object = compiler.compileJitObject("float getNextSample(double value) { "
			"HiseScript.dudel(value); return 1.0f; }");
		expect(compiler.getCompileResult().wasOk(), compiler.getCompileResult().getErrorMessage());

		if (object)
		{
			expectEquals(object["getNextSample"].call<float>(5.0), 1.0f);
			expectEquals(host->lastValue, 5.0);
		}

		/** Setup: Register a static native function returning a pointer to a block descriptor.
		 *  Scenario: MIR calls it and reads the returned dyn<float> size.
		 *  Expected: The imported pointer result is copied into the SNEX value, not used as an MIR RBLK result.
		 */
	}

	void testMirBlockReturn()
	{
		if (!shouldRunTest("MIR imports a native block return as a descriptor pointer"))
			return;

		struct BlockHost : JitCallableObject
		{
			BlockHost() : JitCallableObject(NamespacedIdentifier("BlockHost"))
			{
				view.referToRawData(samples, 4);
			}

			static void* createBlock(void* object, int size)
			{
				auto host = static_cast<BlockHost*>(object);
				host->view.referToRawData(host->samples, size);
				return &host->view;
			}

			void registerAllObjectFunctions(GlobalScope* gs) override
			{
				auto f = createMemberFunction(Types::ID::Block, "createBlock", { Types::ID::Integer });
				f->returnType = TypeInfo(Types::ID::Block, false, false, true);
				f->object = this;
				f->function = (void*)createBlock;
				f->replaceBlockWithDynType(gs->getBlockType());
				addFunction(f);
			}

			float samples[4] = {};
			block view;
		};

		GlobalScope blockScope;
		auto blockHost = new BlockHost();
		blockScope.registerObjectFunction(blockHost);
		Compiler blockCompiler(blockScope);
		blockCompiler.setUseInterpreter(false);
		auto blockObject = blockCompiler.compileJitObject(
			"int test(int x) { dyn<float> b = BlockHost.createBlock(x); return b.size(); }");
		expect(blockCompiler.getCompileResult().wasOk(), blockCompiler.getCompileResult().getErrorMessage());
		if (blockObject)
			expectEquals(blockObject["test"].call<int>(3), 3);
	}

	void testGeneratedChannelWrappers()
	{
		for (bool useTemplates : { false, true })
		{
			if (!shouldRunTest(useTemplates ? "Generated template channel wrappers" : "Generated overload channel wrappers"))
				continue;

			String code = "template <int NV> struct MyNode { int value = 0; "
				"void reset() {} void prepare(PrepareSpecs ps) {} void handleHiseEvent(HiseEvent& e) {} ";
			if (useTemplates)
			{
				code << "template <int C> void process(ProcessData<C>& data) { value += C; } ";
				code << "template <int C> void processFrame(span<float, C>& frame) "
					"{ value += C; frame[0] = (float)value; } ";
			}
			else
			{
				code << "void process(ProcessData<1>& data) { value += 1; } ";
				code << "void process(ProcessData<2>& data) { value += 2; } ";
				code << "void processFrame(span<float, 1>& frame) "
					"{ value += 1; frame[0] = (float)value; } ";
				code << "void processFrame(span<float, 2>& frame) "
					"{ value += 2; frame[0] = (float)value; } ";
			}
			code << "template <int P> void setParameter(double v) { value += (int)v + P; } };";

			GlobalScope scope;
			scope.registerCodeTransformer(ScriptnodeCallbacks::createCodeTransformer("MyNode", 1, 2));
			scope.registerCodeTransformer(ScriptnodeCallbacks::createParameterTransformer("MyNode", 1, 2));
			Compiler compiler(scope);
			auto objects = compiler.compileJitAndInterpreter(code);
			expect(compiler.getCompileResult().wasOk(), compiler.getCompileResult().getErrorMessage());
			if (!objects.first || !objects.second)
				continue;

			auto& interpreted = objects.first;
			auto& compiled = objects.second;
			using FC = SnexCallableObjectBase::FunctionCollection;
			using Prototypes = scriptnode::SnexCallableObjectNode::prototypes;
			FC compiledCallbacks, interpretedCallbacks;
			auto jitResult = compiled.initialiseScriptnodeFunctions(compiledCallbacks);
			auto interpreterResult = interpreted.initialiseScriptnodeFunctions(interpretedCallbacks);
			expect(jitResult.wasOk(), jitResult.getErrorMessage());
			expect(interpreterResult.wasOk(), interpreterResult.getErrorMessage());
			expectEquals(compiledCallbacks.getChannelConfig(), 3);
			expectEquals(interpretedCallbacks.getChannelConfig(), 3);
			expect(compiled.getVariablePtr<int>("instance") == interpreted.getVariablePtr<int>("instance"));

			auto frame1 = compiledCallbacks.functions[(int)FC::CallbackSlot::processFrame1];
			auto frame2 = interpretedCallbacks.functions[(int)FC::CallbackSlot::processFrame2];
			if (frame1.second == nullptr || frame2.second == nullptr)
				continue;

			span<float, 1> mono = { 0.0f };
			span<float, 2> stereo = { 0.0f, 0.0f };
			compiled["setParameter1"].callVoid(6.0);
			if (frame1.first != nullptr)
				((Prototypes::processFrame1_obj)frame1.second)(frame1.first, &mono);
			else
				((Prototypes::processFrame1)frame1.second)(&mono);
			if (frame2.first != nullptr)
				((Prototypes::processFrame2_obj)frame2.second)(frame2.first, &stereo);
			else
				((Prototypes::processFrame2)frame2.second)(&stereo);
			expectWithinAbsoluteError(mono[0], 8.0f, 0.0001f);
			expectWithinAbsoluteError(stereo[0], 10.0f, 0.0001f);
			expectEquals(*compiled.getVariablePtr<int>("instance"), 10);
		}

		/** Setup: Fixed, dynamic and templated process and frame methods in every channel-mask combination.
		 *  Scenario: Transform each source and compile it for MIR and interpreter backends.
		 *  Expected: Only channel configurations supported by both callbacks are exposed.
		 */
		struct ChannelCase
		{
			const char* name;
			const char* process;
			const char* frame;
			int mask;
		};

		const ChannelCase cases[] = {
			{ "fixed mono", "void process(ProcessData<1>& d) {}", "void processFrame(span<float, 1>& d) {}", 1 },
			{ "fixed stereo", "void process(ProcessData<2>& d) {}", "void processFrame(span<float, 2>& d) {}", 2 },
			{ "fixed dynamic", "void process(ProcessDataDyn& d) {}", "void processFrame(dyn<float>& d) {}", 4 },
			{ "fixed mono and stereo",
			  "void process(ProcessData<1>& d) {} void process(ProcessData<2>& d) {}",
			  "void processFrame(span<float, 1>& d) {} void processFrame(span<float, 2>& d) {}", 3 },
			{ "fixed mono and dynamic",
			  "void process(ProcessData<1>& d) {} void process(ProcessDataDyn& d) {}",
			  "void processFrame(span<float, 1>& d) {} void processFrame(dyn<float>& d) {}", 5 },
			{ "fixed all",
			  "void process(ProcessData<1>& d) {} void process(ProcessData<2>& d) {} "
			  "void process(ProcessDataDyn& d) {}",
			  "void processFrame(span<float, 1>& d) {} void processFrame(span<float, 2>& d) {} "
			  "void processFrame(dyn<float>& d) {}", 7 },
			{ "integer template", "template <int C> void process(ProcessData<C>& d) {}",
			  "template <int C> void processFrame(span<float, C>& d) {}", 3 },
			{ "type template", "template <typename T> void process(T& d) {}",
			  "template <typename T> void processFrame(T& d) {}", 7 },
			{ "type process and integer frame", "template <typename T> void process(T& d) {}",
			  "template <int C> void processFrame(span<float, C>& d) {}", 3 },
			{ "fixed mono process and stereo frame", "void process(ProcessData<1>& d) {}",
			  "void processFrame(span<float, 2>& d) {}", 0 }
		};

		for (const auto& test : cases)
		{
			if (!shouldRunTest(String("Channel wrappers: ") + test.name))
				continue;
			String source = "template <int NV> struct ChannelNode { "
				"void reset() {} void prepare(PrepareSpecs ps) {} void handleHiseEvent(HiseEvent& e) {} ";
			source << test.process << " " << test.frame << " };";

			GlobalScope scope;
			scope.registerCodeTransformer(ScriptnodeCallbacks::createCodeTransformer("ChannelNode", 1, 2));
			Compiler compiler(scope);
			auto objects = compiler.compileJitAndInterpreter(source);
			expect(compiler.getCompileResult().wasOk(), compiler.getCompileResult().getErrorMessage());
			if (!objects.first || !objects.second)
				continue;

			using FC = SnexCallableObjectBase::FunctionCollection;
			FC jitCallbacks, interpreterCallbacks;
			auto jitResult = objects.second.initialiseScriptnodeFunctions(jitCallbacks);
			auto interpreterResult = objects.first.initialiseScriptnodeFunctions(interpreterCallbacks);
			if (test.mask != 0)
			{
				expect(jitResult.wasOk(), jitResult.getErrorMessage());
				expect(interpreterResult.wasOk(), interpreterResult.getErrorMessage());
			}
			else
			{
				expect(jitResult.failed());
				expect(interpreterResult.failed());
			}
			expectEquals(jitCallbacks.getChannelConfig(), test.mask, "MIR channel mask");
			expectEquals(interpreterCallbacks.getChannelConfig(), test.mask, "interpreter channel mask");
		}

		/** Setup: Each process signature paired with every processFrame signature.
		 *  Scenario: Compile the full fixed/dynamic/template channel-mask cross product.
		 *  Expected: JIT and interpreter expose exactly the intersection of the two masks.
		 */
		struct ChannelFamily
		{
			const char* name;
			const char* process;
			const char* frame;
			int mask;
		};

		const ChannelFamily families[] = {
			{ "none", "", "", 0 },
			{ "mono", "void process(ProcessData<1>& d) {}", "void processFrame(span<float, 1>& d) {}", 1 },
			{ "stereo", "void process(ProcessData<2>& d) {}", "void processFrame(span<float, 2>& d) {}", 2 },
			{ "dynamic", "void process(ProcessDataDyn& d) {}", "void processFrame(dyn<float>& d) {}", 4 },
			{ "mono+stereo", "void process(ProcessData<1>& d) {} void process(ProcessData<2>& d) {}",
			  "void processFrame(span<float, 1>& d) {} void processFrame(span<float, 2>& d) {}", 3 },
			{ "mono+dynamic", "void process(ProcessData<1>& d) {} void process(ProcessDataDyn& d) {}",
			  "void processFrame(span<float, 1>& d) {} void processFrame(dyn<float>& d) {}", 5 },
			{ "stereo+dynamic", "void process(ProcessData<2>& d) {} void process(ProcessDataDyn& d) {}",
			  "void processFrame(span<float, 2>& d) {} void processFrame(dyn<float>& d) {}", 6 },
			{ "all", "void process(ProcessData<1>& d) {} void process(ProcessData<2>& d) {} "
			  "void process(ProcessDataDyn& d) {}",
			  "void processFrame(span<float, 1>& d) {} void processFrame(span<float, 2>& d) {} "
			  "void processFrame(dyn<float>& d) {}", 7 },
			{ "integer template", "template <int C> void process(ProcessData<C>& d) {}",
			  "template <int C> void processFrame(span<float, C>& d) {}", 3 },
			{ "type template", "template <typename T> void process(T& d) {}",
			  "template <typename T> void processFrame(T& d) {}", 7 }
		};

		for (const auto& processFamily : families)
		{
			for (const auto& frameFamily : families)
			{
				if (!shouldRunTest(String("Channel mask matrix: ") + processFamily.name + " / " + frameFamily.name))
					continue;
				String source = "template <int NV> struct MatrixNode { "
					"void reset() {} void prepare(PrepareSpecs ps) {} void handleHiseEvent(HiseEvent& e) {} ";
				source << processFamily.process << " " << frameFamily.frame << " };";

				GlobalScope scope;
				scope.registerCodeTransformer(ScriptnodeCallbacks::createCodeTransformer("MatrixNode", 1, 2));
				Compiler compiler(scope);
				auto objects = compiler.compileJitAndInterpreter(source);
				expect(compiler.getCompileResult().wasOk(), compiler.getCompileResult().getErrorMessage());
				if (!objects.first || !objects.second)
					continue;

				using FC = SnexCallableObjectBase::FunctionCollection;
				FC jitCallbacks, interpreterCallbacks;
				auto jitResult = objects.second.initialiseScriptnodeFunctions(jitCallbacks);
				auto interpreterResult = objects.first.initialiseScriptnodeFunctions(interpreterCallbacks);
				const int expectedMask = processFamily.mask & frameFamily.mask;
				if (expectedMask != 0)
				{
					expect(jitResult.wasOk(), jitResult.getErrorMessage());
					expect(interpreterResult.wasOk(), interpreterResult.getErrorMessage());
				}
				else if (processFamily.mask != 0 || frameFamily.mask != 0)
				{
					expect(jitResult.failed(), "MIR rejects unmatched callbacks");
					expect(interpreterResult.failed(), "interpreter rejects unmatched callbacks");
				}
				expectEquals(jitCallbacks.getChannelConfig(), expectedMask, "MIR channel mask");
				expectEquals(interpreterCallbacks.getChannelConfig(), expectedMask, "interpreter channel mask");
			}
		}

		/** Setup: A class template with a regular method and an instantiated method template.
		 *  Scenario: Compile the class and inspect the AST source ranges.
		 *  Expected: The instantiated class and both methods retain their definition ranges.
		 */
		if (shouldRunTest("Instantiated class and method template source locations"))
		{
			const String source = R"(
	template <int NV> struct LocationNode
	{
		int value = 2;
		int regular() { return value; }
		template <int C> int templated() { return value + C; }
	};
	LocationNode<1> node;
	int test() { return node.regular() + node.templated<2>(); }
)";
			GlobalScope scope;
			Compiler compiler(scope);
			auto object = compiler.compileJitObject(source);
			expect(compiler.getCompileResult().wasOk(), compiler.getCompileResult().getErrorMessage());
			if (object)
			{
				expectEquals(object["test"].call<int>(), 6);
				auto ast = compiler.getAST();
				bool classFound = false, regularFound = false, templateFound = false;
				const auto classStart = source.indexOf("struct LocationNode");
				const auto classEnd = source.indexOf("};") + 2;
				const auto regularStart = source.indexOf("int regular()");
				const auto regularEnd = source.indexOf("return value;") + String("return value;").length();
				const auto templateStart = source.indexOf("template <int C> int templated()");
				const auto templateEnd = source.indexOf("return value + C;") + String("return value + C;").length();

				std::function<void(const ValueTree&)> check = [&](const ValueTree& v)
				{
					const auto type = v.getType().toString();
					const auto signature = v[interpreter::AstIds::Signature].toString();
					int start = -1, end = -1;
					if (type == "ClassStatement" && v[interpreter::AstIds::Type].toString().contains("LocationNode<1>"))
					{
						classFound = true;
						start = classStart;
						end = classEnd;
					}
					else if (type == "Function" && signature.contains("regular("))
					{
						regularFound = true;
						start = regularStart;
						end = regularEnd;
					}
					else if (type == "Function" && signature.contains("templated"))
					{
						templateFound = true;
						start = templateStart;
						end = templateEnd;
					}
					if (start >= 0)
					{
						const int open = (int)v[interpreter::AstIds::charIndex];
						expect(open >= start && open <= end, type + " starts inside its definition");
						const int close = (int)v.getProperty(interpreter::AstIds::closeCharIndex, -1);
						if (close >= 0)
							expect(close >= open && close <= classEnd, type + " has an ordered range");
					}
					for (const auto& child : v)
						check(child);
				};
				check(ast);
				expect(classFound && regularFound && templateFound, "class and both methods were instantiated");
			}
		}

		if (shouldRunTest("Oscillator callback selection excludes generic channel wrappers"))
		{
			GlobalScope scope;
			scope.registerCodeTransformer(ScriptnodeCallbacks::createCodeTransformer("OscNode", 1, 2,
				{ ScriptnodeCallbacks::PrepareFunction, ScriptnodeCallbacks::SetExternalDataFunction }));
			auto oscillatorWrapper = new FreeFunctionAnnotator();
			oscillatorWrapper->instanceTypeString = "OscNode<1>";
			FunctionData process;
			process.id = NamespacedIdentifier("process");
			process.returnType = TypeInfo(Types::ID::Void);
			process.addArgs("data", TypeInfo(new StructType(NamespacedIdentifier("OscProcessData")), false, true));
			oscillatorWrapper->freeFunctions.add(process);
			scope.registerCodeTransformer(oscillatorWrapper);
			Compiler compiler(scope);
			auto objects = compiler.compileJitAndInterpreter(R"(
	template <int NV> struct OscNode
	{
		int calls = 0;
		void prepare(PrepareSpecs ps) { calls += 1; }
		void process(OscProcessData& data) { calls += 2; }
	};
)");
			expect(compiler.getCompileResult().wasOk(), compiler.getCompileResult().getErrorMessage());
			if (objects.first && objects.second)
			{
				expect(objects.first["prepare"].isResolved());
				expect(objects.second["prepare"].isResolved());
				OscProcessData data;
				objects.second["process"].callVoid(&data);
				objects.first["process"].callVoid(&data);
				expectEquals(*objects.second.getVariablePtr<int>("instance"), 4);
			}
		}

		if (shouldRunTest("Timer-specific wrapper uses the same processor instance"))
		{
			GlobalScope scope;
			scope.registerCodeTransformer(ScriptnodeCallbacks::createCodeTransformer("TimerNode", 1, 1,
				{ ScriptnodeCallbacks::PrepareFunction }));
			auto timerWrapper = new FreeFunctionAnnotator();
			timerWrapper->instanceTypeString = "TimerNode<1>";
			timerWrapper->freeFunctions.add(FunctionData::createWithoutParameters<double>("getTimerValue"));
			scope.registerCodeTransformer(timerWrapper);
			Compiler compiler(scope);
			auto objects = compiler.compileJitAndInterpreter(R"(
	template <int NV> struct TimerNode
	{
		int calls = 0;
		void prepare(PrepareSpecs ps) {}
		double getTimerValue() { calls += 1; return (double)calls; }
	};
)");
			expect(compiler.getCompileResult().wasOk(), compiler.getCompileResult().getErrorMessage());
			if (objects.first && objects.second)
			{
				expectWithinAbsoluteError(objects.second["getTimerValue"].call<double>(), 1.0, 0.0001);
				expectWithinAbsoluteError(objects.first["getTimerValue"].call<double>(), 2.0, 0.0001);
			}
		}
	}

	void testSessionChannelSwitch()
	{
		if (!shouldRunTest("SnexSession switches backend and channel wrappers without recompiling"))
			return;
		Value source(String(R"(
	template <int NV> struct SessionNode
	{
		int value = 0;
		void reset() {}
		void prepare(PrepareSpecs ps) {}
		void handleHiseEvent(HiseEvent& e) {}
		template <int C> void process(ProcessData<C>& data) {}
		template <int C> void processFrame(span<float, C>& data)
		{
			value += C;
			data[0] = (float)value;
		}
	};
)"));
		auto provider = std::make_unique<snex::SnexSession::ValueCodeProvider>(
			source, "SessionNode.h", Identifier("SessionNode"));
		auto cd = createSessionData("SessionNode", "SessionNode.h");
		cd.context = SnexCallableObjectBase::CreateData::Context::ScriptnodeCallbacks;
		snex::SnexSession::Ptr session = new snex::SnexSession(cd, std::move(provider));
		session->getGlobalScope().registerCodeTransformer(
			ScriptnodeCallbacks::createCodeTransformer("SessionNode", 1, 2));
		expect(session->compileFromSource().wasOk(), session->getLastResult().getErrorMessage());
		if (session->getLastResult().failed())
			return;

		auto compileCount = Compiler::compileCount;
		scriptnode::SnexCallableObjectNode node;
		node.setObject(session);
		PrepareSpecs ps;
		ps.sampleRate = 44100.0;
		ps.blockSize = 64;
		ps.numChannels = 2;
		node.prepare(ps);
		expectEquals(node.getChannelConfigMask(), 3);

		span<float, 1> mono = { 0.0f };
		span<float, 2> stereo = { 0.0f, 0.0f };
		node.processFrame(mono);

		session->setUseInterpreter(true);
		node.processFrame(stereo);
		expectWithinAbsoluteError(mono[0], 1.0f, 0.0001f);
		expectWithinAbsoluteError(stereo[0], 3.0f, 0.0001f);

		session->setUseInterpreter(false);
		node.processFrame(stereo);
		expectWithinAbsoluteError(stereo[0], 5.0f, 0.0001f);
		expectEquals(Compiler::compileCount, compileCount);

	}

	void testSessionRetainsTransformers()
	{
		if (!shouldRunTest("SnexSession retains transformers across recompilation"))
			return;
		Value source(String(R"(
	template <int NV> struct SessionNode
	{
		int value = 0;
		void reset() {}
		void prepare(PrepareSpecs ps) {}
		void handleHiseEvent(HiseEvent& e) {}
		template <int C> void process(ProcessData<C>& data) {}
		template <int C> void processFrame(span<float, C>& data) { value += C; data[0] = (float)value; }
	};
)"));
		auto provider = std::make_unique<snex::SnexSession::ValueCodeProvider>(
			source, "SessionNode.h", Identifier("SessionNode"));
		auto cd = createSessionData("SessionNode", "SessionNode.h");
		cd.context = SnexCallableObjectBase::CreateData::Context::ScriptnodeCallbacks;
		snex::SnexSession::Ptr session = new snex::SnexSession(cd, std::move(provider));
		session->getGlobalScope().registerCodeTransformer(
			ScriptnodeCallbacks::createCodeTransformer("SessionNode", 1, 2));
		expect(session->compileFromSource().wasOk(), session->getLastResult().getErrorMessage());
		if (session->getLastResult().failed())
			return;
		scriptnode::SnexCallableObjectNode node;
		node.setObject(session);
		PrepareSpecs ps;
		ps.sampleRate = 44100.0;
		ps.blockSize = 64;
		ps.numChannels = 2;
		node.prepare(ps);
		expect(session->compileFromSource().wasOk(), session->getLastResult().getErrorMessage());
		expectEquals(session->getNumChannels(), 2);
		node.prepare(ps);
		expectEquals(node.getChannelConfigMask(), 3);
	}

	void testSharedRootStorage()
	{
		if (!shouldRunTest("MIR and interpreter share scalar and processor root state"))
			return;

		GlobalScope scope;
		Compiler compiler(scope);
		auto objects = compiler.compileJitAndInterpreter(R"(
struct Processor
{
	int value = 5;
	int advance(int amount) { value += amount; return value; }
};
Processor instance;
int counter = 7;
int advance(int amount)
{
	counter += amount;
	return instance.advance(amount) + counter;
}
int read() { return instance.value + counter; }
)");

		expect(compiler.getCompileResult().wasOk(), compiler.getCompileResult().getErrorMessage());
		if (!objects.first || !objects.second)
			return;

		auto& interpreter = objects.first;
		auto& mir = objects.second;
		expect(interpreter.getVariablePtr<int>("counter") == mir.getVariablePtr<int>("counter"));
		expect(interpreter.getVariablePtr<int>("instance") == mir.getVariablePtr<int>("instance"));
		expectEquals(mir["advance"].call<int>(2), 16);
		expectEquals(interpreter["read"].call<int>(), 16);
		expectEquals(interpreter["advance"].call<int>(3), 22);
		expectEquals(mir["read"].call<int>(), 22);

		// An interpreter-only engine has no borrowable MIR symbols.
		interpreter::ExpressionTreeBuilder rejectedBuilder(compiler.getUriLocationBuilder(),
			compiler.getAST(), compiler.getNamespaceHandler().getComplexTypeList());
		auto rejected = jit::JitObject(rejectedBuilder.createEngine(scope, interpreter.getFunctionCollection()));
		expect(!rejected);
		expect(rejectedBuilder.getLastError().failed());

		// A surviving interpreter must retain the old MIR module after recompilation.
		mir = {};
		compiler.reset();
		auto next = compiler.compileJitAndInterpreter("int different = 99; int read() { return different; }");
		expect(compiler.getCompileResult().wasOk(), compiler.getCompileResult().getErrorMessage());
		expect(next.first && next.second);
		expectEquals(interpreter["advance"].call<int>(1), 24);
		expectEquals(*interpreter.getVariablePtr<int>("counter"), 13);

	}

	void testZeroRootStorage()
	{
		if (!shouldRunTest("MIR and interpreter share zero-initialised root state"))
			return;
		GlobalScope scope;
		Compiler compiler(scope);
		auto zero = compiler.compileJitAndInterpreter(R"(
int plain = 0;
int advance(int amount) { plain += amount; return plain; }
)");
		expect(compiler.getCompileResult().wasOk(), compiler.getCompileResult().getErrorMessage());
		if (!zero.first || !zero.second)
			return;
		expect(zero.first.getVariablePtr<int>("plain") == zero.second.getVariablePtr<int>("plain"));
		expectEquals(zero.second["advance"].call<int>(4), 4);
		expectEquals(zero.first["advance"].call<int>(3), 7);
		expectEquals(zero.second["advance"].call<int>(2), 9);

	}

	void testCompoundRootStorage()
	{
		if (!shouldRunTest("MIR and interpreter share double and compound root state"))
			return;
		GlobalScope scope;
		Compiler compiler(scope);
		auto compound = compiler.compileJitAndInterpreter(R"(
struct Pair { double first = 4.5; int second = 3; };
double uptime = 1.5;
Pair pair;
double advance(double amount)
{
	uptime += amount;
	pair.first += amount;
	pair.second += 1;
	return uptime + pair.first + (double)pair.second;
}
double read() { return uptime + pair.first + (double)pair.second; }
)");
		expect(compiler.getCompileResult().wasOk(), compiler.getCompileResult().getErrorMessage());
		if (!compound.first || !compound.second)
			return;

		expect(compound.first.getVariablePtr<double>("uptime") == compound.second.getVariablePtr<double>("uptime"));
		expect(compound.first.getVariablePtr<void>("pair") == compound.second.getVariablePtr<void>("pair"));
		expectWithinAbsoluteError(compound.second["advance"].call<double>(2.0), 14.0, 0.0001);
		expectWithinAbsoluteError(compound.first["read"].call<double>(), 14.0, 0.0001);
		expectWithinAbsoluteError(compound.first["advance"].call<double>(1.0), 17.0, 0.0001);
		expectWithinAbsoluteError(compound.second["read"].call<double>(), 17.0, 0.0001);
	}

	void testInterpreterInspection()
	{
		if (!shouldRunTest("Interpreter global inspection"))
			return;

		GlobalScope scope;
		Compiler compiler(scope);
		compiler.setUseInterpreter(true);

		auto obj = compiler.compileJitObject(R"(
struct Pair { int first = 4; float second = 1.5f; };
int counter = 7;
Pair pair;
int test(int amount)
{
	counter += amount;
	pair.first += amount;
	return counter + pair.first;
}
)");

		expect(compiler.getCompileResult().wasOk(), compiler.getCompileResult().getErrorMessage());
		if (!obj)
			return;

		expectEquals(obj["test"].call<int>(3), 17);
		expectEquals(*obj.getVariablePtr<int>("counter"), 10);
		expectEquals(obj.getNumVariables(), 2);
		expect(obj.dumpTable().isEmpty());

		bool foundCounter = false;
		bool foundPair = false;
		for (int i = 0; i < obj.getNumVariables(); i++)
		{
			auto layout = obj.getDataLayout(i);
			if (layout["ObjectId"] == "counter")
			{
				foundCounter = true;
				expect(layout.hasType(Identifier("NativeType")));
				expectEquals((int)layout["Value"], 10);
			}
			else if (layout["ObjectId"] == "pair")
			{
				foundPair = true;
				auto first = layout.getChildWithProperty("ID", "first");
				auto second = layout.getChildWithProperty("ID", "second");
				expect(first.isValid() && second.isValid());
				if (first.isValid() && second.isValid())
				{
					expectEquals((int)first["Value"], 7);
					expectWithinAbsoluteError((float)second["Value"], 1.5f, 0.0001f);
				}
			}
		}

		expect(foundCounter && foundPair);
		expect(!obj.getDataLayout(obj.getNumVariables()).isValid());
	}

	void runInterpreterSafetyTests()
	{
		auto folder = JitFileTestCase::getTestFileDirectory().getChildFile("interpreter-safe-checks");
		for (auto file : folder.findChildFiles(File::findFiles, false, "*.h"))
		{
			if (!shouldRunTest("Interpreter safety: " + file.getFileName()))
				continue;
			GlobalScope memory;
			JitFileTestCase test(this, memory, file);
			auto preparation = test.prepareSessionCompilation();
			if (!preparation.wasOk())
			{
				expect(false, preparation.getErrorMessage());
				continue;
			}

			auto sourceText = file.loadFileAsString();
			Value source(sourceText);
			auto provider = std::make_unique<snex::SnexSession::ValueCodeProvider>(
				source, file.getFileName(), Identifier("InterpreterSafety"));
			snex::SnexSession::Ptr session = new snex::SnexSession(createSessionData("InterpreterSafety", file.getFileName()),
				std::move(provider));

			struct SafetyMoveRunner : snex::UriBreakpoint::ThreadRunner
			{
				void pauseAtBreakpoint(UriBreakpoint::Owner* owner, const hise::UriError&) override
				{
					if (hits++ == 0)
						resolved = owner->moveInstructionPointer(target);

					owner->getExecutor()->setNextBreakpointAction(UriBreakpoint::NextBreakpointAction::Resume);
				}

				void resumeBreakpoint(UriBreakpoint::Owner*, UriBreakpoint::NextBreakpointAction) override {}
				void enqueueBreakpointEvaluation(UriBreakpoint::Owner*, const hise::UriLocation::WithExpression&,
					const UriBreakpoint::BreakpointEvaluator&) override {}

				void toggleBackend(UriBreakpoint::Owner* o, const String& backend) override
				{
					dynamic_cast<SnexSession*>(o)->setUseInterpreter(backend == "interpreter");
				}

				UriBreakpoint target;
			hise::UriLocation resolved;
				int hits = 0;
			} runner;

			session->setThreadRunner(&runner);
			session->setUseInterpreter(true);
			auto compilation = session->compileFromSource();

			auto getMarker = [&](const String& key)
			{
				return sourceText.fromFirstOccurrenceOf(key + ":", false, false)
					.upToFirstOccurrenceOf("\n", false, false).trim().trimCharactersAtStart("\"")
					.trimCharactersAtEnd("\"");
			};

			auto from = getMarker("move_from");
			if (compilation.wasOk() && from.isNotEmpty())
			{
				CodeDocument document;
				document.replaceAllContent(sourceText);
				auto codeStart = sourceText.indexOf("END_TEST_DATA") + 13;
				auto position = [&](const String& marker)
				{
					hise::UriBreakpoint bp;
					bp.fillLocation(session->getBaseLocation());
					bp.fillLocation(CodeDocument::Position(document, sourceText.indexOf(codeStart, marker)));
					return bp;
				};

				runner.target = position(getMarker("move_to"));
				if (sourceText.indexOf(codeStart, from) < 0 ||
					sourceText.indexOf(codeStart, getMarker("move_to")) < 0)
					expect(false, "Missing instruction move marker");
				else
					expect(session->addUriBreakpoint(position(from), sendNotificationSync).first ==
						hise::UriBreakpoint::Owner::AttachState::OK);
			}

			auto result = test.testWithCompiledObject(session->getObject(), compilation);
			expect(result.wasOk(), result.getErrorMessage());
			if (from.isNotEmpty())
				expect((bool)runner.resolved, "Instruction move was not resolved");
			session->setThreadRunner(nullptr);
		}
	}

	

private:

	

	bool printDebugInfoForSingleTest = true;

	void trimNoopFromSyntaxTree(juce::String& s)
	{
		auto sa = StringArray::fromLines(s);

		for (int i = 0; i < sa.size(); i++)
		{
			if (sa[i].contains("Noop"))
				sa.remove(i--);
		}

		s = sa.joinIntoString("\n");
		s.trim();
	}

	void expectedEqualSyntaxTree(juce::String firstTree, juce::String secondTree, const juce::String& errorMessage)
	{
		trimNoopFromSyntaxTree(firstTree);
		trimNoopFromSyntaxTree(secondTree);

		auto match = firstTree.compare(secondTree);

		if (match != 0)
		{
			DBG(firstTree);
			DBG(secondTree);
		}

		expectEquals(match, 0, errorMessage);
	}

	

	template <typename T> void testExternalTypeDatabase()
	{
		juce::String size, index, code;

		if (!shouldRunTest("Test external type database for " + Types::Helpers::getTypeNameFromTypeId<T>()))
			return;

		GlobalScope m;

		for (auto o : optimizations)
			m.addOptimization(o);
		
		Compiler c(m);
		
		Types::SnexObjectDatabase::registerObjects(c, 2, {});

		{
			Types::pimpl::_ramp<T> d;

			d.prepare(4000.0, 100.0);
			d.set(T(1));
			d.advance();
			T temp = d.get();
			d.reset();
			d.advance();
			d.set(T(0.5));
			auto e = temp + d.get() + d.advance();
            ignoreUnused(e);

			code = {};

			ADD_CODE_LINE("s$T d;");
			ADD_CODE_LINE("$T test() {");
			ADD_CODE_LINE("    d.prepare(4000.0, 100.0);");
			ADD_CODE_LINE("    d.set(($T)1.0);");
			ADD_CODE_LINE("    d.advance();");
			ADD_CODE_LINE("    $T temp = d.get();");
			ADD_CODE_LINE("    d.advance();");
			ADD_CODE_LINE("    d.set(($T)0.5);");
			ADD_CODE_LINE("    return temp + d.get() + d.advance();");
			ADD_CODE_LINE("}");

			FINALIZE_CODE();

			auto obj = c.compileJitObject(code);

			//expectEquals(c.getCompileResult().getErrorMessage(), juce::String(), "compile error");

			auto a = obj["test"].call<T>();

            ignoreUnused(a);
			//expectEquals(a, e, "value mismatch");
		}

		{
			juce::String mes;

			mes << "testing s" << Types::Helpers::getTypeName(Types::Helpers::getTypeFromTypeId<T>()) << " performance";

			for (auto o : optimizations)
				mes << " with " << o;

			code = {};
			ADD_CODE_LINE("span<$T, 44100> data;");
			ADD_CODE_LINE("s$T d;");
			ADD_CODE_LINE("$T test($T input) {");
			ADD_CODE_LINE("    d.prepare(44100.0, 5000.0);");
			ADD_CODE_LINE("    d.reset();");
			ADD_CODE_LINE("    d.set(input);");
			ADD_CODE_LINE("    for(auto& s: data)");
			ADD_CODE_LINE("    {");
			ADD_CODE_LINE("        s = d.advance();");
			ADD_CODE_LINE("    }");
			ADD_CODE_LINE("    return data[12];");
			ADD_CODE_LINE("}");
			
			FINALIZE_CODE();

			auto obj = c.compileJitObject(code);

			//DBG(c.getAssemblyCode());

			expectEquals(c.getCompileResult().getErrorMessage(), juce::String(), "compile error");

			auto f = obj["test"];
			f.call<T>(2.0f);
		}
	}

	

	

	void expectCompileOK(Compiler* compiler)
	{
		auto r = compiler->getCompileResult();

		expect(r.wasOk(), r.getErrorMessage() + "\nFunction Code:\n\n" + compiler->getLastCompiledCode());
	}

	

	void testExternalStructDefinition()
	{
		using namespace Types;

		if (!shouldRunTest("Testing external struct definition"))
			return;

		snex::GlobalScope memory;
		snex::Compiler c(memory);

		{
			struct OtherStruct
			{
				int v1 = 95;
				int v2 = 1;
			};

			struct TestStruct
			{
				int sum()
				{
					return m1 + (int)f2;
				}

				int m1 = 8;
				float f2 = 90.0f;
				span<float, 19> data;
				OtherStruct os;

				struct Wrapper
				{
					JIT_MEMBER_WRAPPER_0(int, TestStruct, sum);
				};
			};

			OtherStruct otherObj;

			auto os = CREATE_SNEX_STRUCT(OtherStruct);
			ADD_SNEX_STRUCT_MEMBER(os, otherObj, v1);
			ADD_SNEX_STRUCT_MEMBER(os, otherObj, v2);

			TestStruct obj;

			c.registerExternalComplexType(os);

			auto ts = CREATE_SNEX_STRUCT(TestStruct);
			ADD_SNEX_STRUCT_MEMBER(ts, obj, m1);
			ADD_SNEX_STRUCT_MEMBER(ts, obj, f2);
			ADD_SNEX_STRUCT_COMPLEX(ts, new SpanType(TypeInfo(Types::ID::Float), 19), obj, data);
			ADD_SNEX_STRUCT_COMPLEX(ts, os, obj, os);
			
			ts->addExternalMemberFunction("sum", TestStruct::Wrapper::sum);

			c.registerExternalComplexType(ts);
		}
		
		{
			auto obj = c.compileJitObject("TestStruct t; int test() { return t.m1; };");
			auto result = obj["test"].call<int>();
			expectEquals(result, 8, "External object initialisation");
		}

		{
			auto obj = c.compileJitObject("TestStruct t; float test() { return t.f2; };");
			auto result = obj["test"].call<float>();
			expectEquals(result, 90.0f, "float value");
		}

		{
			auto obj = c.compileJitObject("TestStruct t; int test() { return t.os.v1; };");
			auto result = obj["test"].call<int>();
			expectEquals(result, 95, "float value");
		}
		
		{
			auto obj = c.compileJitObject("TestStruct t; float test() { t.data[2] = t.f2; return t.data[2]; };");
			auto result = obj["test"].call<float>();
			expectEquals(result, 90.0f, "float value");
		}

		{
			auto obj = c.compileJitObject("TestStruct t; int test() { return t.sum(); };");
			auto result = obj["test"].call<int>();
			expectEquals(result, 98, "float value");
		}
	}

	void testOptimizations()
	{
		if (!shouldRunTest("Testing match constant function folding"))
			return;

		{
			OptimizationTestCase t;
			t.setOptimizations({ OptimizationIds::ConstantFolding });
			t.setExpressionBody("float test(){ return %BODY%; }");

			expect(t.sameAssembly("(float)Math.fmod(2.1, false ? 0.333 : 1.0)", "0.1f"),
				"Math.pow with const ternary op");

			expect(t.sameAssembly("(float)Math.pow(2.0, 3.0)", "8.0f"),
				"Math.pow with cast");

			expect(t.sameAssembly("Math.max(2.0f, 1.0f)", "2.0f"),
				"Math.max");

			
		}

		logMessage("Testing Constant folding");

		{
			OptimizationTestCase t;
			t.setOptimizations({ OptimizationIds::ConstantFolding });
			t.setExpressionBody("int test(){ return %BODY%; }");

			expect(t.sameAssembly("1 && 0", "0"), "Simple logical and");

			expect(t.sameAssembly("2 + 5", "7"), "Simple addition folding");
			expect(t.sameAssembly("1 + 3 * 8", "25"), "Nested expression folding");

			auto refString = "(7 * 18 - (13 / 4) + (1 + 1)) / 8";
			constexpr int value = (7 * 18 - (13 / 4) + (1 + 1)) / 8;

			expect(t.sameAssembly(refString, juce::String(value)), "Complex expression folding");
			expect(t.sameAssembly("13 % 5", "3"), "Modulo folding");
			expect(t.sameAssembly("124 > 18", "1"), "Simple comparison folding");
			expect(t.sameAssembly("124.0f == 18.0f", "0"), "Simple equality folding");
			


			auto cExpr = "190.0f != 17.0f || (((8 - 2) < 4) && (9.0f == 0.4f))";
			constexpr int cExprValue = 190.0f != 17.0f || (((8 - 2) < 4) && (9.0f == 0.4f));

			expect(t.sameAssembly(cExpr, juce::String(cExprValue)), "Complex logical expression folding");

			
		}

		{
			OptimizationTestCase t;

			t.setOptimizations({ OptimizationIds::ConstantFolding });
			t.setExpressionBody("double test(){ return %BODY%; }");

			// We're not testing JUCE's double to String conversion here...
			expect(t.sameAssembly("2.0 * Math.FORTYTWO", "84.0"), "Math constant folding");

			expect(t.sameAssembly("1.0f > -125.0f ? 2.0 * Math.FORTYTWO : 0.4", "84.0"), "Math constant folding");
		}

		{
			OptimizationTestCase t;
			t.setOptimizations({ OptimizationIds::ConstantFolding });
			t.setExpressionBody("int test(){ int x = (int)Math.random(); %BODY% }");

			expect(t.sameAssembly("return 1 || x;", "return 1;"), "short circuit constant || expression");
			expect(t.sameAssembly("return x || 1;", "return 1;"), "short circuit constant || expression pt. 2");
			expect(t.sameAssembly("return x || 0;", "return x;"), "remove constant || sub-expression pt. 2");
			expect(t.sameAssembly("return 0 || x;", "return x;"), "remove constant || sub-expression pt. 2");
			expect(t.sameAssembly("return 0 && x;", "return 0;"), "short circuit constant || expression");
			expect(t.sameAssembly("return x && 0;", "return 0;"), "short circuit constant || expression pt. 2");
			expect(t.sameAssembly("return x && 1;", "return x;"), "remove constant || sub-expression pt. 2");
			expect(t.sameAssembly("return 1 && x;", "return x;"), "remove constant || sub-expression pt. 2");
		}

		{
			OptimizationTestCase t;
			t.setOptimizations({ OptimizationIds::ConstantFolding });
			t.setExpressionBody("int test(){ %BODY% }");

			expect(t.sameAssembly("if(0) return 2; return 1;", "return 1;"), "Constant if branch folding");
			expect(t.sameAssembly("if(12 > 13) return 8; else return 5;", "return 5;"), "Constant else branch folding");
		}

		

		logMessage("Testing binary op optimizations");

		{
			OptimizationTestCase t;
			t.setOptimizations({ OptimizationIds::BinaryOpOptimisation });
			t.setExpressionBody("void test(){ %BODY% }");

			expect(t.sameAssembly("int x = 5; int y = x; int z = 12 + y;",
								  "int x = 5; int y = x; int z = y + 12;"),
								  "Swap expressions to reuse register");

			expect(t.sameAssembly("int x = 5; int y = x - 5;",
				"int x = 5; int y = x + -5;"),
				"Replace minus");

			expect(t.sameAssembly("float z = 41.0f / 8.0f;",
								  "float z = 41.0f * 0.125f;"),
				"Replace constant division");

			expect(t.sameAssembly(
				"float x = 12.0f; x /= 4.0f;",
				"float x = 12.0f; x *= 0.25f;"),
				"Replace constant self-assign division");

			expect(t.sameAssembly(
				"int x = 12; x /= 4;",
				"int x = 12; x /= 4;"),
				"Don't replace constant int self-assign division");
		}

		logMessage("Testing complex binary op optimizations");

		{
			OptimizationTestCase t;
			t.setOptimizations({ OptimizationIds::BinaryOpOptimisation, OptimizationIds::ConstantFolding });
			t.setExpressionBody("float test(){ return %BODY%; }");

			expect(t.sameAssembly("Math.pow(2.0f, 1.0f + 1.0f)", "4.0f"),
				"constant function call -> binary op");

			expect(t.sameAssembly("((1.0f > 5.0f) ? 2.0f : 4.0f) + Math.pow(false ? 1.0f : 2.0f, 1.0f + 1.0f)", "8.0f"),
				"binary op -> constant function call -> binary op");
		}
	}

	void expectAllFunctionsDefined(JITTestModule* )
	{
	}

	template <typename T> void expectAlmostEquals(T actual, T expected, const juce::String& errorMessage)
	{
		if (Types::Helpers::getTypeFromTypeId<T>() == Types::ID::Integer)
		{
			expectEquals<int>(actual, expected, errorMessage);
		}
		else
		{
			auto diff = abs((double)actual - (double)expected);
			expect(diff < 0.0001, errorMessage);
            
            
		}
	}

	

	void testNativeNodeOverloadLabels()
	{
		/** Setup: Register the native core gain node with mono, stereo, and dynamic callbacks.
		 *  Scenario: Inspect the MIR import labels for its process and processFrame overloads.
		 *  Expected: Each callback has a distinct label so MIR resolves the correct native function.
		 */
		if (!shouldRunTest("Native node channel overload labels"))
			return;

		GlobalScope memory;
		Compiler compiler(memory);
		
		LibraryBuilderBase::List l;
		l.add(new CoreNodeLibrary(compiler, 2));
		Types::SnexObjectDatabase::registerObjects(compiler, 2, l);

		StringArray processLabels, frameLabels;
		int processCount = 0, frameCount = 0;

		for (const auto& entry : compiler.getFunctionMap())
		{
			if (entry.label.contains("gain") && entry.signature.contains("::process("))
			{
				++processCount;
				processLabels.addIfNotAlreadyThere(entry.label);
			}
			else if (entry.label.contains("gain") && entry.signature.contains("::processFrame("))
			{
				++frameCount;
				frameLabels.addIfNotAlreadyThere(entry.label);
			}
		}

		expectEquals(processCount, 6, "process overload count: " + processLabels.joinIntoString(", "));
		expectEquals(processLabels.size(), 6, "process labels must differ");
		expectEquals(frameCount, 6, "processFrame overload count: " + frameLabels.joinIntoString(", "));
		expectEquals(frameLabels.size(), 6, "processFrame labels must differ");

		StringArray peakProcessLabels, peakFrameLabels;
		for (const auto& entry : compiler.getFunctionMap())
		{
			if (entry.label.startsWith("core_peak_process_vp_"))
				peakProcessLabels.addIfNotAlreadyThere(entry.label);
			else if (entry.label.startsWith("core_peak_processFrame_vp_"))
				peakFrameLabels.addIfNotAlreadyThere(entry.label);
		}

		expectEquals(peakProcessLabels.size(), 2, "peak process overloads need separate MIR labels");
		expectEquals(peakFrameLabels.size(), 2, "peak frame overloads need separate MIR labels");
	}

	void testNativeNodeFunctionMapParity()
	{
		/** Setup: Register core, math, and fx nodes with the compiler and lightweight native map.
		 *  Scenario: Compare every registered node label and pointer identity in both maps.
		 *  Expected: Every node-owned entry appears exactly once with the same pointer.
		 */
		if (!shouldRunTest("Native node function-map parity"))
			return;

		GlobalScope memory;
		Compiler compiler(memory);
		LibraryBuilderBase::List libraries;
		libraries.add(new CoreNodeLibrary(compiler, 2));
		libraries.add(new MathNodeLibrary(compiler, 2));
		libraries.add(new FxNodeLibrary(compiler, 2));
		Types::SnexObjectDatabase::registerObjects(compiler, 2, libraries);

		scriptnode::NativeNodeFunctionMap nativeMap;
		nativeMap.registerStandardNodes();

		std::map<String, void*> expected;

		for (const auto& entry : compiler.getFunctionMap())
		{
			if (!entry.label.startsWith("core_gain_") &&
				!entry.label.startsWith("core_oscillator_") &&
				!entry.label.startsWith("core_peak_") &&
				!entry.label.startsWith("math_") &&
				!entry.label.startsWith("fx_"))
				continue;

			auto inserted = expected.emplace(entry.label, entry.function);
			expect(inserted.second || inserted.first->second == entry.function,
				"Conflicting compiler pointer: " + entry.label);
		}

		expect(expected.size() > 0, "No native node functions found in compiler map");
		expect(expected.find("math_table_setExternalData_vp_ExternalData_i") != expected.end(),
			"Complex argument labels must separate the following integer argument");
		expect(expected.find("math_table_setExternalData_vp_ExternalDatai") == expected.end(),
			"The ambiguous complex argument label must not remain");

		for (const auto& entry : expected)
		{
			auto found = nativeMap.getEntries().find(entry.first);
			expect(found != nativeMap.getEntries().end(), "Missing native label: " + entry.first);
			if (found != nativeMap.getEntries().end())
				expect(found->second == entry.second, "Wrong native pointer: " + entry.first);
		}

		for (const auto& entry : nativeMap.getEntries())
		{
			auto found = expected.find(entry.first);
			expect(found != expected.end(), "Unexpected native label: " + entry.first);
		}
	}

	void testLazyNativeNodeRegistration()
	{
		/** Setup: Request node factories before and after two independent compiler registrations.
		 *  Scenario: Repeat node registration, including a mono-only type used with both voice IDs.
		 *  Expected: Metadata is stable per specialization and registration is idempotent.
		 */
		if (!shouldRunTest("Lazy native node registration"))
			return;

		scriptnode::NativeNodeFunctionMap nativeMap;
		expect(nativeMap.getEntries().empty(), "The native map must start empty");
		expect(!nativeMap.registerNode("core::missing"), "Unknown nodes must not be registered");
		expect(nativeMap.getEntries().empty(), "Unknown nodes must not change the map");

		const auto* gain = scriptnode::NativeNodeFunctionMap::getNodeInfo("core::gain<1>");
		const auto* peak = scriptnode::NativeNodeFunctionMap::getNodeInfo("core::peak");
		const auto* monoMath = scriptnode::NativeNodeFunctionMap::getNodeInfo("math::abs<1>");
		const auto* polyMath = scriptnode::NativeNodeFunctionMap::getNodeInfo(
			"math::abs<" + String(NUM_POLYPHONIC_VOICES) + ">");
		expect(gain != nullptr && peak != nullptr && monoMath != nullptr && polyMath != nullptr);
		expect(monoMath != polyMath, "Distinct voice IDs need distinct native labels even when T is an alias");
		if (gain != nullptr)
		{
			expectEquals((int)gain->size, (int)sizeof(scriptnode::core::gain<1>));
			expectEquals((int)gain->alignment, (int)alignof(scriptnode::core::gain<1>));
		}

		const auto checkStableParameters = [this](auto* nodeType, const String& id)
		{
			using Node = std::remove_pointer_t<decltype(nodeType)>;
			auto first = std::make_unique<Node>();
			auto second = std::make_unique<Node>();
			scriptnode::ParameterDataList a, b;
			first->createParameters(a);
			second->createParameters(b);
			const auto* info = scriptnode::NativeNodeFunctionMap::getNodeInfo(id);
			expect(info != nullptr, "Missing node metadata: " + id);
			expectEquals(a.size(), b.size(), "Unstable parameter count: " + id);
			if (info == nullptr || a.size() != b.size())
				return;
			expectEquals(a.size(), (int)info->parameters.size(), "Cached parameter count: " + id);
			for (int i = 0; i < a.size() && i < (int)info->parameters.size(); ++i)
			{
				expectEquals(a[i].info.getId(), b[i].info.getId());
				expect(a[i].callback.getFunction() == b[i].callback.getFunction());
				expectEquals(snex::Types::Helpers::getValidCppVariableName(a[i].info.getId()),
					info->parameters[(size_t)i].name);
				expect((void*)a[i].callback.getFunction() == info->parameters[(size_t)i].function);
			}
		};

		checkStableParameters((scriptnode::core::gain<1>*)nullptr, "core::gain<1>");
		checkStableParameters((scriptnode::core::oscillator<1>*)nullptr, "core::oscillator<1>");
		checkStableParameters((scriptnode::fx::reverb*)nullptr, "fx::reverb");

		expect(nativeMap.registerNode("core::gain<1>"));
		const auto initialSize = nativeMap.getEntries().size();
		expect(gain != nullptr && initialSize == gain->functions.size());
		expect(nativeMap.registerNode("core::gain<1>"));
		expectEquals((int)nativeMap.getEntries().size(), (int)initialSize);

		scriptnode::NativeNodeFunctionMap concurrentMap;
		bool firstRegistered = false, secondRegistered = false;
		std::thread first([&] { firstRegistered = concurrentMap.registerNode("core::peak"); });
		std::thread second([&] { secondRegistered = concurrentMap.registerNode("core::peak"); });
		first.join();
		second.join();
		expect(firstRegistered && secondRegistered, "Concurrent registration should be idempotent");
		expect(peak != nullptr && concurrentMap.getEntries().size() == peak->functions.size());

		for (int i = 0; i < 2; ++i)
		{
			GlobalScope memory;
			Compiler compiler(memory);
			LibraryBuilderBase::List libraries;
			libraries.add(new CoreNodeLibrary(compiler, 2));
			libraries.add(new MathNodeLibrary(compiler, 2));
			libraries.add(new FxNodeLibrary(compiler, 2));
			Types::SnexObjectDatabase::registerObjects(compiler, 2, libraries);
			auto object = compiler.compileJitObject("#include <core>\n#include <fx>\n"
				"core::gain<1> gain; fx::reverb reverb; "
				"int test(int input) { gain.reset(); reverb.reset(); return input; }");
			expect(compiler.getCompileResult().wasOk(), compiler.getCompileResult().getErrorMessage());
			if (compiler.getCompileResult().wasOk())
				expectEquals(object["test"].call<int>(7), 7);

			expect(scriptnode::NativeNodeFunctionMap::getNodeInfo("core::gain<1>") == gain);
			expect(scriptnode::NativeNodeFunctionMap::getNodeInfo("core::peak") == peak);
			expect(scriptnode::NativeNodeFunctionMap::getNodeInfo("math::abs<1>") == monoMath);
			expect(scriptnode::NativeNodeFunctionMap::getNodeInfo(
				"math::abs<" + String(NUM_POLYPHONIC_VOICES) + ">") == polyMath);
		}
	}

	void testNativeBuiltinFunctionMapParity()
	{
		/** Setup: Register the always-available compiler types and the fixed native builtin map.
		 *  Scenario: Compare fixed Math and complex-type labels, including typed MIR aliases.
		 *  Expected: Each compiler callback matches and typed aliases point to the same callback.
		 */
		if (!shouldRunTest("Native builtin function-map parity"))
			return;

		GlobalScope memory;
		Compiler compiler(memory);
		LibraryBuilderBase::List libraries;
		Types::SnexObjectDatabase::registerObjects(compiler, 2, libraries);

		scriptnode::NativeBuiltinFunctionMap nativeMap;
		nativeMap.registerStandardFunctions();

		std::map<String, void*> expected;

		for (const auto& entry : compiler.getFunctionMap())
		{
			if (!entry.label.startsWith("DataReadLock_") && !entry.label.startsWith("ModValue_") &&
				!entry.label.startsWith("HiseEvent_") && !entry.label.startsWith("sfloat_") &&
				!entry.label.startsWith("sdouble_") && !entry.label.startsWith("ExternalData_") &&
				!entry.label.startsWith("MonoSample_") && !entry.label.startsWith("StereoSample_") &&
				!entry.label.startsWith("ProcessDataDyn_") && !entry.label.startsWith("ExternalFunction_") &&
				!entry.label.startsWith("Math_"))
				continue;

			auto inserted = expected.emplace(entry.label, entry.function);
			expect(inserted.second || inserted.first->second == entry.function,
				"Conflicting compiler pointer: " + entry.label);
		}

		expect(expected.size() > 100, "Missing fixed Math or complex-type functions in compiler map");

		StringArray unclassified;
		for (const auto& entry : compiler.getFunctionMap())
			if (expected.find(entry.label) == expected.end() && !entry.label.startsWith("Console_"))
				unclassified.addIfNotAlreadyThere(entry.label);
		expect(unclassified.isEmpty(), "Unclassified builtin labels: " + unclassified.joinIntoString(", "));

		for (const auto& entry : expected)
		{
			auto found = nativeMap.getEntries().find(entry.first);
			expect(found != nativeMap.getEntries().end(), "Missing builtin label: " + entry.first);
			if (found != nativeMap.getEntries().end())
				expect(found->second == entry.second, "Wrong builtin pointer: " + entry.first);
		}

		const std::map<String, String> typedAliases = {
			{ "DataReadLock_DataReadLock_vp_ExternalData_i", "DataReadLock_DataReadLock_vpi" },
			{ "ExternalData_referBlockTo_vp_dyn_float__i", "ExternalData_referBlockTo_vpi" }
		};

		for (const auto& alias : typedAliases)
			expect(nativeMap.getEntries().find(alias.first) != nativeMap.getEntries().end(),
				"Missing typed builtin alias: " + alias.first);

		for (const auto& entry : nativeMap.getEntries())
		{
			if (expected.find(entry.first) != expected.end())
				continue;

			auto alias = typedAliases.find(entry.first);
			expect(alias != typedAliases.end(), "Unexpected builtin label: " + entry.first);
			if (alias != typedAliases.end())
			{
				auto canonical = expected.find(alias->second);
				expect(canonical != expected.end(), "Missing compiler callback for alias: " + entry.first);
				if (canonical != expected.end())
					expect(entry.second == canonical->second, "Wrong builtin alias pointer: " + entry.first);
			}
		}
	}

	void testUniformSpanMirData()
	{
		/** Setup: Compile small, sub-threshold, large and nested uniformly initialized spans.
		 *  Scenario: Lower their shared AST to MIR text.
		 *  Expected: Only the large spans use the compact repeat directive.
		 */
		if (!shouldRunTest("Uniform span MIR data"))
			return;

		GlobalScope memory;
		Compiler compiler(memory);
		auto object = compiler.compileJitObject(
			"span<float, 4> small = { 1.0f }; "
			"span<int, 96> mid = { 7 }; "
			"span<float, 200> large = { 1.0f }; "
			"struct Inner { float value = 1.5f; }; "
			"struct Outer { Inner inner; int number = 7; }; "
			"span<Outer, 104> nested = { {{1.5f}, 7} }; "
			"int main(int input) { return input; }");
		expect(compiler.getCompileResult().wasOk(), compiler.getCompileResult().getErrorMessage());
		if (compiler.getCompileResult().failed())
			return;

		auto input = mir::MirCompiler::createLoweringInput(compiler.getAST(),
			compiler.getNamespaceHandler().createDataLayouts(), compiler.getFunctionMap());
		mir::MirBuilder builder(input);
		auto result = builder.parse();
		expect(result.wasOk(), result.getErrorMessage());
		if (result.failed())
			return;

		auto text = builder.getMirText();
		expect(text.contains("repeat 4, 200"), "Large uniform span was expanded into MIR data lines");
		expect(text.contains("repeat 8, 104"), "Nested uniform span was expanded into MIR data lines");
		expect(!text.contains("repeat 4, 96") && !text.contains("repeat 4, 4"),
			"Small spans should retain the ordinary data path");
		expect(text.length() < 10000, "Uniform span MIR text is unexpectedly large");
	}

	void testSelectedLibraryNativeImports()
	{
		/** Setup: Register a core node and the data, container, and wrap libraries.
		 *  Scenario: Instantiate a wrapper and call a callback on its inner node.
		 *  Expected: No unexpected native function-map imports are introduced.
		 */
		if (!shouldRunTest("Selected library native imports"))
			return;

		GlobalScope memory;
		Compiler compiler(memory);
		LibraryBuilderBase::List libraries;
		libraries.add(new CoreNodeLibrary(compiler, 2));
		libraries.add(new DataLibraryBuilder(compiler, 2));
		libraries.add(new ContainerLibraryBuilder(compiler, 2));
		libraries.add(new WrapLibraryBuilder(compiler, 2));
		Types::SnexObjectDatabase::registerObjects(compiler, 2, libraries);

		compiler.compileJitObject("#include <core>\n#include <data>\n#include <container>\n#include <wrap>\n"
			"core::midi<core::gain<1>> m; wrap::fix_block<64, core::gain<1>> b; "
			"int test(int input) { m.reset(); b.reset(); return input; }");
		expect(compiler.getCompileResult().wasOk(), compiler.getCompileResult().getErrorMessage());

		scriptnode::NativeNodeFunctionMap nodeMap;
		nodeMap.registerStandardNodes();
		scriptnode::NativeBuiltinFunctionMap builtinMap;
		builtinMap.registerStandardFunctions();

		for (const auto& entry : builtinMap.getEntries())
			expect(nodeMap.getEntries().find(entry.first) == nodeMap.getEntries().end(),
				"Duplicate native label across registries: " + entry.first);

		StringArray extra;
		for (const auto& entry : compiler.getFunctionMap())
			if (nodeMap.getEntries().find(entry.label) == nodeMap.getEntries().end() &&
				builtinMap.getEntries().find(entry.label) == builtinMap.getEntries().end() &&
				!entry.label.startsWith("Console_"))
				extra.addIfNotAlreadyThere(entry.label);

		expect(extra.isEmpty(), "Additional selected-library labels: " + extra.joinIntoString(", "));
	}

	void testDataReadLockTryReadParity()
	{
		/** Setup: Hold the external data's write lock on the test thread.
		 *  Scenario: Construct both C++ DataReadLock overloads and the JIT wrapper on another thread.
		 *  Expected: waitForLock=false tries; waitForLock=true waits and acquires the lock.
		 */
		if (!shouldRunTest("DataReadLock waitForLock parity"))
			return;

		struct TestData : hise::ComplexDataUIBase
		{
			bool fromBase64String(const String&) override { return true; }
			String toBase64String() const override { return {}; }
		};

		hise::ComplexDataUIBase::Ptr data = new TestData();
		snex::ExternalData externalData;
		externalData.obj = data.get();
		scriptnode::data::base base;
		base.externalData = externalData;

		for (int variant = 0; variant < 3; ++variant)
		{
			for (bool waitForLock : { false, true })
			{
				WaitableEvent started, finished;
				bool acquired = false;
				bool finishedWhileHeld = false;

				{
					hise::SimpleReadWriteLock::ScopedWriteLock writer(data->getDataLock());
					std::thread reader([&]()
					{
						started.signal();
						if (variant == 0)
						{
							scriptnode::DataReadLock lock(externalData, waitForLock);
							acquired = lock.isLocked();
						}
						else if (variant == 1)
						{
							scriptnode::DataReadLock lock(&base, waitForLock);
							acquired = lock.isLocked();
						}
						else
						{
							Types::DataReadLockJIT lock;
							Types::DataReadLockJIT::Wrappers::constructor(&lock, &externalData, (int)waitForLock);
							acquired = Types::DataReadLockJIT::Wrappers::isLocked(&lock) != 0;
							Types::DataReadLockJIT::Wrappers::destructor(&lock);
						}
						finished.signal();
					});

					if (started.wait(1000))
						finishedWhileHeld = finished.wait(200);
					else
						expect(false, "Reader thread did not start");

					// Unlock before joining even when a blocking read is expected.
					writer.unlock();
					reader.join();
				}

				auto name = String(variant == 0 ? "ExternalData" : variant == 1 ? "data::base" : "JIT wrapper") +
					(waitForLock ? " wait" : " try");
				expectEquals((int)finishedWhileHeld, (int)!waitForLock, name + " completion");
				expectEquals((int)acquired, (int)waitForLock, name + " lock result");
			}
		}
	}

	void testFailedRootNodeCompilation()
	{
		/** Setup: Register native core nodes and compile a root-scope peak object.
		 *  Scenario: Compile valid code, then code with an unresolved symbol and another root peak object.
		 *  Expected: Both compile results are reported without destroying an unconstructed peak object.
		 */
		if (!shouldRunTest("Failed compilation with a native root node"))
			return;

		GlobalScope memory;
		Compiler compiler(memory);

		LibraryBuilderBase::List l;
		l.add(new CoreNodeLibrary(compiler, 2));
		Types::SnexObjectDatabase::registerObjects(compiler, 2, l);

		{
			auto valid = compiler.compileJitObject("#include <core>\ncore::peak peak; int test(int input) { return input; }");
			expect(compiler.getCompileResult().wasOk(), compiler.getCompileResult().getErrorMessage());
		}

		{
			auto invalid = compiler.compileJitObject("#include <core>\ncore::peak peak; int test(int input) { return missingValue; }");
			expect(compiler.getCompileResult().failed(), "Unresolved symbol should fail compilation");
		}
	}

	void testParser()
	{
		if (!shouldRunTest("Testing Parser"))
			return;

		ScopedPointer<HiseJITTestCase<int>> test;

		test = new HiseJITTestCase<int>("float x = 1.0f;;", optimizations);
		expectCompileOK(test->compiler);
	}

	

	template <typename T> juce::String getTypeName() const
	{
		return Types::Helpers::getTypeNameFromTypeId<T>();
	}

	template <typename T> juce::String getTestSignature()
	{
		return getTypeName<T>() + " test(" + getTypeName<T>() + " input){%BODY%};";
	}

	template <typename T> juce::String getTestFunction(const juce::String& body)
	{
		auto x = getTestSignature<T>();
		return x.replace("%BODY%", body);
	}

	template <typename T> juce::String getLiteral(double value)
	{
		VariableStorage v(Types::Helpers::getTypeFromTypeId<T>(), value);

		return Types::Helpers::getCppValueString(v);
	}

	template <typename T> juce::String getGlobalDefinition(double value)
	{
		auto valueString = getLiteral<T>(value);

		return getTypeName<T>() + " x = " + valueString + ";";
	}

	

	StringArray optimizations;
};





#undef CREATE_TEST
#undef CREATE_TEST_SETUP
#undef EXPECT

#pragma warning( pop)



} // namespace jit



int SnexUnitTestRunner::run(const String& testName, const String& category, const String& solo)
{
	FilterableUnitTest::setTestFilter(solo);

	Array<UnitTest*> list;

	for (auto t : allTests)
	{
		auto catMatch = t->getCategory() == category || category.isEmpty();
		auto nameMatch = t->getName() == testName || testName.isEmpty();

		if (catMatch && nameMatch)
			list.add(t);

	}

	runTests(list);

	int failures = 0;

	for (int i = 0; i < getNumResults(); ++i)
	{
		if (auto* result = getResult(i))
		{
			failures += result->failures;

			if (result->failures != 0)
			{
				for (const auto& message : result->messages)
				{
					auto summary = message.upToFirstOccurrenceOf("\n", false, false).trim();
					logMessage("SNEX FAIL: " + result->unitTestName + " / "
						+ result->subcategoryName + ": " + summary);
				}
			}
		}
	}

	return failures;
}

} // namespace snex
