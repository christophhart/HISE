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

#pragma warning( push )
#pragma warning( disable : 4244)Do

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





String FilterableUnitTest::isolatedTestName;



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

	// Exercise the shared metadata contract without making hi_tools depend on SNEX.
	if (testName == "validated_json")
	{
		for (auto* test : UnitTest::getAllTests())
			if (test->getName() == "JSON Validator tests" || test->getName() == "JSON Schema tests")
				list.add(test);
		if (list.size() != 2) return 1;
	}

	// The native storage fixture is registered in hi_dsp_library, not owned by the SNEX runner.
	if (testName == "analysis_storage_tests")
	{
		for (auto test : UnitTest::getTestsInCategory("node_tests"))
			if (test->getName() == testName)
				list.add(test);

		if (list.isEmpty())
			return 1;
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
