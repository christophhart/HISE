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

#pragma once

namespace snex {
using namespace hise;
using namespace juce;
using namespace scriptnode;

class SnexComplexTests : public FilterableUnitTest
{
public:

	SnexComplexTests() : FilterableUnitTest("snex_complex_tests", "snex_basic") {}

	void runTest() override
	{
		runInterpreterSafetyTests();
		testParser();
		testValueTreeCodeBuilder();
		testMirExternalFunctionObjects();
		testRealtimeSafety();
		testRealtimeBinding();
		testHeapStorage();
		testHeapTypes();
		testHeapOwnership();
		testHeapMethods();
		testHeapAccess();
		testLiteralPrecision();
		testHeapElements();
		testAnalysisHelpers();
		testAnalysisProcessor();
		testAnalysisFFT();
		testHeapSnob();
		profileHeapAccess();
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
		testReferenceOnlyConnection();
		testRuntimeTargetDispatch();
		testCodeTransformers();
	}

	void testCppKeywordConversion();
	void testCallableWrapperUsage();
	void testHardcodedCallableReset();
	void testCallableBlockConversion();
	void testSessionBufferCallback();
	void testCallableExternalDataHolder();
	void testSessionCallableRefresh();
	void testSessionRecompilation();
	void testSessionBreakpoints();
	void testSessionStepping();
	void testSessionInstructionMoves();
	void testPointerValue();
	void testStaticAssertChecks();
	void testDistinctSpanAlignments();
	void testRemainingStaticAssertChecks();
	void testExternalFunctionCalls();
	void testReferenceOnlyConnection();
	void testRuntimeTargetDispatch();
	void testCodeTransformers();
	void testValueTreeCodeBuilder();
	void testMirExternalFunctionObjects();
	/** Check transitive restrictions on resolved calls without binding audio callbacks. */
	void testRealtimeSafety();
	/** Verify that only the scriptnode binding guard rejects unsafe realtime callbacks. */
	void testRealtimeBinding();
	/** Check the native heap descriptor, allocation semantics and padded record storage. */
	void testHeapStorage();
	/** Check distinct owning and borrowed template identities and the shared descriptor layout. */
	void testHeapTypes();
	/** Check persistent owner lifetimes and rejection of unsafe heap declarations and copies. */
	void testHeapOwnership();
	/** Allocation, cloning, access and callback safety of primitive heaps. */
	void testHeapMethods();
	/** Realtime access, transfers and borrowed views of heap storage. */
	void testHeapAccess();
	/** Validate numerical heap elements, padded layout and zero defaults. */
	void testLiteralPrecision();
	void testHeapElements();
	void testAnalysisHelpers();
	void testAnalysisProcessor();
	void testAnalysisFFT();
	/** Compare heap operations across native, interpreter, MIR and reloaded SNOB objects. */
	void testHeapSnob();
	/** Opt-in steady-state owner versus borrowed view timing. */
	void profileHeapAccess();
	void testMirRuntimeCallback();
	void testMirBlockReturn();
	void testGeneratedChannelWrappers();
	void testSessionChannelSwitch();
	void testSessionRetainsTransformers();
	void testSharedRootStorage();
	void testZeroRootStorage();
	void testCompoundRootStorage();
	void testInterpreterInspection();
	void runInterpreterSafetyTests();
	void testNativeNodeOverloadLabels();
	void testNativeNodeFunctionMapParity();
	void testLazyNativeNodeRegistration();
	void testNativeBuiltinFunctionMapParity();
	void testUniformSpanMirData();
	void testSelectedLibraryNativeImports();
	void testDataReadLockTryReadParity();
	void testFailedRootNodeCompilation();
	void testParser();

private:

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

	using OpList = StringArray;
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

	void testExternalStructDefinition();

	void testOptimizations();

	void expectAllFunctionsDefined(JITTestModule*)
	{}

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

}