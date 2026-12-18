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

/******************************************************************************

BEGIN_JUCE_MODULE_DECLARATION

  ID:               hi_snex
  vendor:           HISE
  version:          4.9.7
  name:             Snex JIT compiler
  description:      A (more or less) C compiler based on ASMJit
  website:          http://hise.audio
  license:          GPL / Commercial

  dependencies:     juce_core
  OSXFrameworks:    Accelerate
  iOSFrameworks:    Accelerate

END_JUCE_MODULE_DECLARATION

***************************************************************************** */

#pragma once


#define REMOVE_REUSABLE_REG 0

// Temporary macro: enables unit test run, disable XML dump per interpreter run, force interpreter to be enabled, set to 1 when running the test suite
#define TEST_RUN 1
#define SNEX_STATIC_CHECKS 1

/** Config: SNEX_ENABLE_SIMD

Enables SIMD processing for consecutive float spans (not functional yet). 
*/
#ifndef SNEX_ENABLE_SIMD
#define SNEX_ENABLE_SIMD 0
#endif



#include "../JUCE/modules/juce_gui_extra/juce_gui_extra.h"



/** Config: HISE_INCLUDE_SNEX
 
Set to 0 to disable SNEX compilation (default on iOS).
*/
#ifndef HISE_INCLUDE_SNEX
#if defined (__arm__) || defined (__arm64__)
#define HISE_INCLUDE_SNEX 0
#else
#if USE_BACKEND
#define HISE_INCLUDE_SNEX 1
#else
#define HISE_INCLUDE_SNEX 0
#endif
#endif
#endif

/** Config: SNEX_STANDALONE_PLAYGROUND
 
 Enables the playground.
*/
#ifndef SNEX_STANDALONE_PLAYGROUND
#define SNEX_STANDALONE_PLAYGROUND 0
#endif

/** Config: HISE_MINIMAL_SNEX_RUNTIME

 Enables the lightweight JIT runtime that generates native code from saved SNEX program descriptions.
*/
#ifndef HISE_MINIMAL_SNEX_RUNTIME
#define HISE_MINIMAL_SNEX_RUNTIME 0
#endif

// Headless compiler: no editing sessions, workbench or source export.
#ifndef HISE_HEADLESS_SNEX_COMPILER
#define HISE_HEADLESS_SNEX_COMPILER 0
#endif

// The headless MIR compiler has no editor or interpreter consuming per-statement locations.
#ifndef SNEX_PARSE_LINE_NUMBERS
#define SNEX_PARSE_LINE_NUMBERS (!HISE_HEADLESS_SNEX_COMPILER)
#endif

// Only the headless MIR consumer can omit raw source handling. HISEScript needs it in the IDE.
#ifndef HISE_INCLUDE_SNEX_PREPROCESSOR
#define HISE_INCLUDE_SNEX_PREPROCESSOR 1
#endif

#ifndef SNEX_MIR_BACKEND
#define SNEX_MIR_BACKEND 1
#endif


#ifndef SNEX_INTERPRETER_BACKEND
#define SNEX_INTERPRETER_BACKEND 1
#endif

/** The SNEX compiler is only available on x64 builds so this preprocessor will allow compiling HISE on ARM withouth the JIT compiler. */
#ifndef HISE_INCLUDE_SNEX_X64_CODEGEN
#if JUCE_ARM
#define HISE_INCLUDE_SNEX_X64_CODEGEN 0
#else
#define HISE_INCLUDE_SNEX_X64_CODEGEN HISE_INCLUDE_SNEX
#endif
#endif


/** Config: SNEX_INCLUDE_MEMORY_ADDRESS_IN_DUMP

Set to 1 if you want the memory address to be included in the data dump string. 
*/
#ifndef SNEX_INCLUDE_MEMORY_ADDRESS_IN_DUMP
#define SNEX_INCLUDE_MEMORY_ADDRESS_IN_DUMP 0
#endif

#include "../hi_lac/hi_lac.h"
#include "../hi_zstd/hi_zstd.h"
#include "../hi_dsp_library/hi_dsp_library.h"


#if !HISE_INCLUDE_SNEX_X64_CODEGEN

namespace asmjit {
namespace x86 {

struct Compiler
{
    
};

} // namespace x86
} // namespace asmjit

#endif

#define HNODE_JIT_OPERATORS(X) \
    X(semicolon,     ";")        X(dot,          ".")       X(comma,        ",") \
    X(openParen,     "(")        X(closeParen,   ")")       X(openBrace,    "{")    X(closeBrace, "}") \
    X(openBracket,   "[")        X(closeBracket, "]")       X(double_colon, "::")   X(colon,        ":")    X(question,   "?") \
    X(typeEquals,    "===")      X(equals,       "==")      X(assign_,       "=") \
    X(typeNotEquals, "!==")      X(notEquals,    "!=")      X(logicalNot,   "!") \
    X(plusEquals,    "+=")       X(plusplus,     "++")      X(plus,         "+") X(pointer_, "->") \
    X(minusEquals,   "-=")       X(minusminus,   "--")      X(minus,        "-") \
    X(timesEquals,   "*=")       X(times,        "*")       X(divideEquals, "/=")   X(divide,     "/") \
    X(moduloEquals,  "%=")       X(modulo,       "%")       X(xorEquals,    "^=")   X(bitwiseXor, "^") \
    X(andEquals,     "&=")       X(logicalAnd,   "&&")      X(bitwiseAnd,   "&") \
    X(orEquals,      "|=")       X(logicalOr,    "||")      X(bitwiseOr,    "|")  \
     X(lessThanOrEqual,  "<=")  X(lessThan,   "<")  		X(destructor,   "~") \
      X(greaterThanOrEqual, ">=")  X(greaterThan,  ">")	    X(syntax_tree_variable, "$") 

#define HNODE_JIT_KEYWORDS(X) \
    X(float_,      "float")      X(int_, "int")     X(double_,  "double")   X(bool_, "bool") \
    X(return_, "return")		X(true_,  "true")   X(false_,    "false")	X(const_, "const") X(constexpr_, "constexpr") \
	X(void_, "void")			X(public_, "public")	X(private_, "private") \
	X(class_, "class")			X(for_, "for")      X(enum_, "enum") \
	X(if_, "if")				X(else_, "else")	X(protected_, "protected") \
	X(auto_, "auto")			X(struct_, "struct")	\
	X(using_, "using")		    X(static_, "static")	X(break_, "break") X(continue_, "continue")			X(namespace_, "namespace") \
	X(template_, "template")    X(typename_, "typename") X(while_, "while") \
	X(__internal_property, "__internal_property"); X(this_, "this"); X(operator_, "operator")

namespace JitTokens
{
#define DECLARE_HNODE_JIT_TOKEN(name, str)  static const char* const name = str;
	HNODE_JIT_KEYWORDS(DECLARE_HNODE_JIT_TOKEN)
		HNODE_JIT_OPERATORS(DECLARE_HNODE_JIT_TOKEN)
		DECLARE_HNODE_JIT_TOKEN(eof, "$eof")
	DECLARE_HNODE_JIT_TOKEN(literal, "$literal")
	DECLARE_HNODE_JIT_TOKEN(identifier, "$identifier")
}


namespace snex
{
    namespace jit
    {
#define DECLARE_ID(x) static const juce::String x(#x);

        namespace OptimizationIds
        {
            DECLARE_ID(SmallObjectOptimisation);
            DECLARE_ID(ConstantFolding);
            DECLARE_ID(Inlining);
            DECLARE_ID(AutoVectorisation);
            DECLARE_ID(DeadCodeElimination);
            DECLARE_ID(BinaryOpOptimisation);
            DECLARE_ID(LoopOptimisation);
            DECLARE_ID(AsmOptimisation)
            DECLARE_ID(NoSafeChecks);
            DECLARE_ID(NoDebugCalls);

#if HISE_INCLUDE_SNEX
			struct Helpers
			{

				static StringArray getDefaultIds()
				{
#if SNEX_MIR_BACKEND
					return { BinaryOpOptimisation, ConstantFolding, DeadCodeElimination };
#else
					return { BinaryOpOptimisation, ConstantFolding, DeadCodeElimination, Inlining, LoopOptimisation, AsmOptimisation, NoSafeChecks };
#endif
				}

				static StringArray getAllIds()
				{
					return { BinaryOpOptimisation, ConstantFolding, DeadCodeElimination, Inlining,
						LoopOptimisation, AsmOptimisation, NoSafeChecks, NoDebugCalls };
				}
			};
#endif
        }

#undef DECLARE_ID
    }
}

#if HISE_INCLUDE_SNEX || HISE_MINIMAL_SNEX_RUNTIME
#include <algorithm>
#include <cmath>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <iterator>
#include <limits>
#include <map>
#include <memory>
#include <set>
#include <type_traits>
#include <vector>
#if HI_RUN_UNIT_TESTS || SNEX_STANDALONE_PLAYGROUND
#include <atomic>
#include <thread>
#endif
#include "snex_public/snex_ExpressionBase.h"
#include "snex_mir/src/mir.h"
#include "snex_mir/snex_MirVocabulary.h"
#include "snex_mir/snex_MirIndexHelpers.h"
#include "snex_mir/snex_MirDescriptors.h"
#endif

#if HISE_INCLUDE_SNEX

#define SNEX_ASMJIT_BACKEND !SNEX_MIR_BACKEND

#if !HISE_INCLUDE_SNEX_PREPROCESSOR && (!HISE_HEADLESS_SNEX_COMPILER || USE_BACKEND || SNEX_INTERPRETER_BACKEND)
#error Disabling the SNEX preprocessor requires a headless compiler without the interpreter or HISE backend.
#endif


#if SNEX_ASMJIT_BACKEND
#define USE_ASMJIT_NAMESPACE using namespace asmjit;
#define ASMJIT_ONLY(x) x
#else
#define USE_ASMJIT_NAMESPACE
#define ASMJIT_ONLY(x)
#endif


#ifndef SNEX_INCLUDE_NMD_ASSEMBLY
#if defined (__arm__) || defined (__arm64__)
#define SNEX_INCLUDE_NMD_ASSEMBLY 0
#else
#define SNEX_INCLUDE_NMD_ASSEMBLY 1
#endif
#endif


#define JIT_MEMBER_WRAPPER_0(R, C, N)					  static R N(void* o) { return static_cast<C*>(o)->N(); };
#define JIT_MEMBER_WRAPPER_1(R, C, N, T1)				  static R N(void* o, T1 a1) { return static_cast<C*>(o)->N(a1); };
#define JIT_MEMBER_WRAPPER_2(R, C, N, T1, T2)			  static R N(void* o, T1 a1, T2 a2) { return static_cast<C*>(o)->N(a1, a2); };
#define JIT_MEMBER_WRAPPER_3(R, C, N, T1, T2, T3)		  static R N(void* o, T1 a1, T2 a2, T3 a3) { return static_cast<C*>(o)->N(a1, a2, a3); };
#define JIT_MEMBER_WRAPPER_4(R, C, N, T1, T2, T3, T4)	  static R N(void* o, T1 a1, T2 a2, T3 a3, T4 a4) { return static_cast<C*>(o)->N(a1, a2, a3, a4); };
#define JIT_MEMBER_WRAPPER_5(R, C, N, T1, T2, T3, T4, T5) static R N(void* o, T1 a1, T2 a2, T3 a3, T4 a4, T5 a5) { return static_cast<C*>(o)->N(a1, a2, a3, a4, a5); };



namespace snex
{
	struct ApiHelpers
	{
		enum DebugObjectTypes
		{
			LocalFunction = 9000,
			ApiCall,
			Template,
			Constants,
			BasicTypes,
			numDebugObjectTypes
		};

		static void getColourAndLetterForType(int type, Colour& colour, char& letter)
		{
			auto typedType = (Types::ID)type; // type;

			if (typedType < Types::ID::Dynamic)
			{
				colour = Types::Helpers::getColourForType(typedType);
				letter = Types::Helpers::getTypeChar(typedType);
			}

			if (type == ApiHelpers::DebugObjectTypes::Template)
			{
				colour = Colours::yellow.withSaturation(0.3f);
				letter = 'T';
			}

			if (type == ApiHelpers::DebugObjectTypes::Constants)
			{
				colour = Colours::blanchedalmond;
				letter = 'C';
			}

			if (type == ApiHelpers::DebugObjectTypes::BasicTypes)
			{
				colour = Colours::white;
				letter = 'T';
			}


			if (type == ApiHelpers::DebugObjectTypes::ApiCall)
			{
				colour = Colours::aqua;
				letter = 'A';
			}

			if (type == ApiHelpers::DebugObjectTypes::LocalFunction)
			{
				colour = Colours::dodgerblue;
				letter = 'F';
			}
		}
	};
}

#include "snex_core/snex_jit_ComplexType.h"
#include "snex_core/snex_jit_TypeInfo.h"
#include "snex_core/snex_jit_TemplateParameter.h"
#include "snex_core/snex_jit_Inliner.h"
/** Config: HISE_INCLUDE_SNEX_API_DOCS
    Include the standalone catalogue and live documentation for migrated SNEX registrations.
*/
#ifndef HISE_INCLUDE_SNEX_API_DOCS
#define HISE_INCLUDE_SNEX_API_DOCS (!(USE_FRONTEND || HI_EXPORT_AS_PROJECT_DLL))
#endif

#if HISE_INCLUDE_SNEX_API_DOCS
#include "snex_docs/Helpers.h"
#define SET_SNEX_DOCS(target, className) \
	(target)->setApiMetadata(::snex::docs::className::create().toMetadata( \
		::snex::docs::DocumentationContext::Autocomplete))
#else
#define SET_SNEX_DOCS(target, className) ((void)0)
#endif
#include "snex_public/snex_jit_FunctionData.h"

#include "snex_core/snex_jit_FunctionClass.h"
#include "snex_core/snex_jit_NamespaceHandler.h"
#include "snex_core/snex_jit_BaseScope.h"
#include "snex_public/snex_UriLocationBuilder.h"
#include "snex_public/snex_jit_GlobalScope.h"
#include "snex_mir/snex_MirObject.h"
#if HISE_MINIMAL_SNEX_RUNTIME && SNEX_MIR_BACKEND
#include "snex_mir_runtime/PortableMirExporter.h"
#endif
#include "snex_core/snex_jit_JitCallableObject.h"
#include "snex_core/snex_jit_JitCompiledFunctionClass.h"
#include "snex_public/snex_jit_JitCompiler.h"

#if SNEX_INTERPRETER_BACKEND
#include "snex_interpreter/snex_InterpreterIds.h"
#include "snex_interpreter/snex_InterpreterScope.h"
#include "snex_interpreter/snex_InterpreterStatement.h"
#include "snex_interpreter/snex_ExpressionTreeBuilder.h"
#include "snex_interpreter/snex_Engine.h"
#endif

#include "snex_cpp_builder/snex_jit_CppBuilder.h"
#include "snex_cpp_builder/snex_jit_StaticAssertBuilder.h"

#include "snex_cpp_builder/snex_jit_ValueTreeBuilder.h"

#if HISE_INCLUDE_SNEX_PREPROCESSOR
#include "snex_parser/snex_jit_PreProcessor.h"
#endif

namespace snex {
	namespace jit {
		using namespace juce;

#if HNODE_BOOL_IS_NOT_INT
		using BooleanType = unsigned char
#else
		using BooleanType = int;
#endif

		using PointerType = uint64_t;


		typedef uint64_t AddressType;
	} // end namespace jit
} // end namespace snex



#include "api/SnexApi.h"

#include "snex_library/snex_CallbackCollection.h"
#include "snex_library/snex_ExternalObjects.h"
#include "snex_library/snex_jit_ExternalComplexTypeLibrary.h"
#include "snex_public/snex_jit_JitCompiledNode.h"
#include "snex_library/snex_jit_NativeDspFunctions.h"

#if HISE_INCLUDE_SNEX_PREPROCESSOR
#include "snex_parser/snex_jit_DiagnosticsParser.h"
#endif
#if !HISE_HEADLESS_SNEX_COMPILER
#include "snex_public/snex_Session.h"
#include "snex_cpp_builder/snex_jit_SnexCppConverter.h"

#if !HISE_NO_GUI_TOOLS
#include "snex_components/snex_WorkbenchData.h"
#include "snex_components/snex_ExtraComponents.h"
#endif

#include "snex_cpp_builder/snex_jit_SnexSessionExporter.h"

#include "snex_public/snex_SnexMetaFactory.h"

#include "unit_test/snex_jit_UnitTestCase.h"

#if !HISE_NO_GUI_TOOLS
#include "snex_components/snex_JitPlayground.h"
#endif
#if HISE_INCLUDE_DIAGNOSTIC_TOOLS || !HISE_NO_GUI_TOOLS
#include "snex_components/snex_DebugTools.h"
#endif
#if !HISE_NO_GUI_TOOLS
#include "snex_components/snex_SnexSessionEditor.h"
#endif
#endif // !HISE_HEADLESS_SNEX_COMPILER
#endif

#if HISE_MINIMAL_SNEX_RUNTIME
#include "snex_mir_runtime/PortableMirArtifact.h"
#include "snex_mir_runtime/PortableAst.h"
#include "snex_mir_runtime/PortableMirRuntime.h"
#include "snex_mir_runtime/PortableMirSnexObject.h"
#endif

#if HISE_INCLUDE_SNEX
using SnexExpressionPtr = snex::JitExpression::Ptr;
#else
using SnexExpressionPtr = void*;
#endif

#if HI_RUN_UNIT_TESTS
#include "unit_test/snex_jit_FilterableUnitTest.h"
namespace snex {
#if HISE_INCLUDE_SNEX && SNEX_MIR_BACKEND && HISE_MINIMAL_SNEX_RUNTIME
void registerPortableTests(OwnedArray<UnitTest>& tests);
#endif
struct SnexUnitTestRunner : public UnitTestRunner
{
	SnexUnitTestRunner(const StringArray& optimizations);

	int run(const String& testName, const String& category, const String& solo);

	OwnedArray<UnitTest> allTests;
};
}
#endif