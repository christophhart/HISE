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
		testInlining();
	}

	void testInlining();
	void testStaticConst();
	void testJitExpression();
	void testSimpleIntOperations();
	void testScopes();
	void testLogicalOperations();
	void testGlobals();
	void testStructs();
	template <typename T> void testPointerVariables();
	template <typename T> void testOperations();
	template <typename T> void testCompareOperators();
	void testComplexExpressions();
	void testFunctionCalls();
	void testDoubleFunctionCalls();
	void testIfStatement();
	void testTernaryOperator();
	template <typename OpType, int SizeA, int SizeB> void testSpanOperatorWith2Spans();
	template <typename OpType, int SizeA> void testSpanOperatorWithScalar();
	template <typename OpType> void testSpanOperator();
	void testSpanOperators();
	void testBigFunctionBuffer();
	template <typename T> void testMathConstants();
	void testEventSetters();
	void testAuto();
	void testUsingAliases();
	void testBlocks();
	void testEvents();
	template <typename T> void testSpan();
	void testProcessData();
	void testVectorOps();
	void testVectorOps(const StringArray& opt);
	void testVectorOps(bool allowOffset, bool forceSimdSize);
	template <typename T> void testMathInlining();
	void testFunctionInlining();
	void testHiseEventExternalType();
	void testInlinedMathPerformance();

private:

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





}