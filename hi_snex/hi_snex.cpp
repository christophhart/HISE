
#define ASMJIT_STATIC 1
#define ASMJIT_EMBED 1

#if SNEX_STANDALONE_PLAYGROUND && !defined(HI_RUN_UNIT_TESTS)
#define HI_RUN_UNIT_TESTS 1
#endif

#include "hi_snex.h"

#if JUCE_MAC
#pragma clang diagnostic ignored "-Weverything"
#endif

#if HISE_INCLUDE_SNEX || HISE_MINIMAL_SNEX_RUNTIME
#include "snex_library/snex_FFTBridge.h"
#include "snex_library/snex_AnalysisBridge.h"
#endif
#if HISE_MINIMAL_SNEX_RUNTIME
#include "snex_mir_runtime/PortableFFT.h"
#endif

#if HISE_INCLUDE_SNEX

#if HISE_INCLUDE_SNEX_X64_CODEGEN || SNEX_MIR_BACKEND

#if SNEX_ASMJIT_BACKEND
#include "src/asmjit/asmjit.h"
#endif

#include "asmjit_definitions.h"

#endif

using String = juce::String;

#include "snex_parser/snex_jit_TokenIterator.h"

#include "snex_core/snex_jit_ComplexTypeLibrary.h"
#include "snex_library/snex_jit_ApiClasses.h"
#include "snex_core/snex_jit_ClassScope.h"
#include "snex_jit/snex_jit_AssemblyRegister.h"
#include "snex_core/snex_jit_FunctionScope.h"
#include "snex_core/snex_jit_BaseCompiler.h"
#include "snex_jit/snex_jit_OperationsBase.h"

#include "snex_parser/snex_jit_SymbolParser.h"
#include "snex_parser/snex_jit_TypeParser.h"
#include "snex_parser/snex_jit_BlockParser.h"
#include "snex_parser/snex_jit_ClassParser.h"

#include "snex_jit/snex_jit_CodeGenerator.h"
#include "snex_jit/snex_jit_OptimizationPasses.h"
#include "snex_jit/snex_jit_SyntaxTreeWalker.h"

#include "snex_jit/snex_jit_OperationsSymbols.h"
#include "snex_jit/snex_jit_OperationsFunction.h"
#include "snex_jit/snex_jit_OperationsOperators.h"
#include "snex_jit/snex_jit_OperationsBranching.h"

#include "snex_jit/snex_jit_OperationsObjects.h"
#include "snex_jit/snex_jit_OperationsTemplates.h"
#include "snex_parser/snex_jit_FunctionParser.h"
#include "snex_jit/snex_jit_TemplateClassBuilder.h"
#include "snex_library/snex_jit_ContainerTypeLibrary.h"
#include "snex_library/snex_jit_ParameterTypeLibrary.h"
#include "snex_library/snex_jit_WrapperTypeLibrary.h"
#include "snex_library/snex_jit_NodeLibrary.h"
#include "snex_library/snex_jit_IndexLibrary.h"

#include "snex_core/snex_jit_TypeInfo.cpp"
#include "snex_core/snex_jit_TemplateParameter.cpp"
#include "snex_core/snex_jit_Inliner.cpp"
#include "snex_public/snex_jit_FunctionData.cpp"
#include "snex_core/snex_jit_ComplexType.cpp" // SyntaxTreeInlineData is defined in FunctionData.cpp
#include "snex_core/snex_jit_FunctionClass.cpp"

#if HISE_INCLUDE_SNEX_PREPROCESSOR
#include "snex_parser/snex_jit_PreProcessor.cpp"
#endif

#include "snex_cpp_builder/snex_jit_CppBuilder.cpp"
#include "snex_cpp_builder/snex_jit_StaticAssertBuilder.cpp"
#if !HISE_HEADLESS_SNEX_COMPILER
#include "snex_cpp_builder/snex_jit_SnexCppConverter.cpp"
#endif
#include "snex_cpp_builder/snex_jit_ValueTreeBuilder.cpp"

#include "snex_parser/snex_jit_SymbolParser.cpp"
#include "snex_parser/snex_jit_TypeParser.cpp"
#if HISE_INCLUDE_SNEX_PREPROCESSOR
#include "snex_parser/snex_jit_DiagnosticsParser.cpp"
#endif
#include "snex_parser/snex_jit_BlockParser.cpp"
#include "snex_parser/snex_jit_ClassParser.cpp"

#include "snex_library/snex_jit_NativeDspFunctions.cpp"
#include "snex_core/snex_jit_NamespaceHandler.cpp"

#if HISE_INCLUDE_SNEX_API_DOCS
#include "snex_docs/snex_docs_ComplexTypeLibrary.cpp"
#include "snex_docs/snex_docs_ApiClasses.cpp"
#endif
#include "snex_core/snex_jit_ComplexTypeLibrary.cpp"
#include "snex_library/snex_jit_ApiClasses.cpp"
#include "snex_jit/snex_jit_AssemblyRegister.cpp"
#include "snex_core/snex_jit_FunctionScope.cpp"
#include "snex_core/snex_jit_ClassScope.cpp"
#include "snex_core/snex_jit_BaseCompiler.cpp"


#include "snex_jit/snex_jit_OperationsBase.cpp"
#include "snex_core/snex_jit_BaseScope.cpp"
#include "snex_public/snex_jit_GlobalScope.cpp"
#include "snex_core/snex_jit_JitCallableObject.cpp"

#include "snex_jit/snex_jit_OptimizationPasses.cpp"
#include "snex_jit/snex_jit_CodeGenerator.cpp"
#include "snex_jit/snex_jit_SyntaxTreeWalker.cpp"

#include "snex_jit/snex_jit_OperationsBranching.cpp"
#include "snex_jit/snex_jit_OperationsSymbols.cpp"
#include "snex_jit/snex_jit_OperationsFunction.cpp"
#include "snex_jit/snex_jit_OperationsOperators.cpp"
#include "snex_jit/snex_jit_OperationsObjects.cpp"
#include "snex_jit/snex_jit_OperationsTemplates.cpp"
#include "snex_parser/snex_jit_FunctionParser.cpp"

#include "snex_core/snex_jit_JitCompiledFunctionClass.cpp"
#include "snex_public/snex_jit_JitCompiler.cpp"
#include "snex_public/snex_UriLocationBuilder.cpp"

#if SNEX_INTERPRETER_BACKEND

#include "snex_interpreter/snex_InterpreterScope.cpp"
#include "snex_interpreter/snex_InterpreterStatement.cpp"
#include "snex_interpreter/snex_InterpreterFunction.cpp"
#include "snex_interpreter/snex_InterpreterDataExpressions.cpp"
#include "snex_interpreter/snex_InterpreterControlStatements.cpp"
#include "snex_interpreter/snex_InterpreterExpressions.cpp"

#include "snex_interpreter/snex_InterpreterOperators.cpp"
#include "snex_interpreter/snex_InterpreterInlineStatements.cpp"
#include "snex_interpreter/snex_ExpressionTreeBuilder.cpp"
#include "snex_interpreter/snex_Engine.cpp"
#endif

#include "snex_jit/snex_jit_TemplateClassBuilder.cpp"
#include "snex_library/snex_CallbackCollection.cpp"

#if HISE_INCLUDE_SNEX_API_DOCS
// Definitions are shared by the standalone catalogue and the registrations below.
#include "snex_docs/snex_docs_ExternalComplexTypeLibrary.cpp"
#include "snex_docs/snex_docs_ExternalObjects.cpp"
#include "snex_docs/snex_docs_IndexLibrary.cpp"
#include "snex_docs/Helpers.cpp"
#endif

#include "snex_library/snex_jit_ExternalComplexTypeLibrary.cpp"
#include "snex_library/snex_jit_ContainerTypeLibrary.cpp"
#include "snex_library/snex_jit_ParameterTypeLibrary.cpp"
#include "snex_library/snex_jit_FFTLibrary.cpp"
#include "snex_library/snex_jit_SampleAnalysisLibrary.cpp"
#include "snex_library/snex_jit_WrapperTypeLibrary.cpp"
#include "snex_library/snex_jit_NodeLibrary.cpp"
#include "snex_library/snex_jit_IndexLibrary.cpp"
#include "snex_library/snex_ExternalObjects.cpp"

#include "snex_public/snex_jit_JitCompiledNode.cpp"




#include "snex_parser/snex_jit_TokenIterator.h"
#if HISE_INCLUDE_SNEX_PREPROCESSOR
#include "snex_parser/snex_jit_PreProcessor.h"
#endif

#include "snex_core/snex_jit_ComplexTypeLibrary.h"
#include "snex_library/snex_jit_ApiClasses.h"
#include "snex_core/snex_jit_ClassScope.h"
#include "snex_jit/snex_jit_AssemblyRegister.h"
#include "snex_core/snex_jit_FunctionScope.h"
#include "snex_core/snex_jit_BaseCompiler.h"

#if SNEX_MIR_BACKEND
#include "snex_mir/snex_MirIndexExtraction.cpp"
#endif

#if HI_RUN_UNIT_TESTS
#include "unit_test/snex_jit_UnitTestCase.cpp"
#include "unit_test/snex_jit_IndexTest.cpp"
#include "unit_test/snex_jit_UnitTests.cpp"

#include "unit_test/snex_jit_CppExporterTest.h"
#include "unit_test/snex_jit_CppExporterTest.cpp"

#include "unit_test/snex_jit_SnexNodeTest.h"
#include "unit_test/snex_jit_SnexNodeTest.cpp"
#include "unit_test/snex_jit_SnexFFTTest.h"
#include "unit_test/snex_jit_SnexFFTTest.cpp"
#include "unit_test/snex_jit_NativeRootLifetimeTest.cpp"

#include "unit_test/snex_jit_SnexBasicTests.h"
#include "unit_test/snex_jit_SnexBasicTests.cpp"

#include "unit_test/snex_jit_SnexComplexTests.h"
#include "unit_test/snex_jit_SnexComplexTests.cpp"

#include "unit_test/snex_jit_DiagnosticsParserTest.cpp"
#endif
#include "api/SnexApi.cpp"


#if !HISE_HEADLESS_SNEX_COMPILER
#if HISE_INCLUDE_DIAGNOSTIC_TOOLS || !HISE_NO_GUI_TOOLS
#include "snex_components/snex_DebugTools.cpp"
#endif

#include "snex_public/snex_Session.cpp"
#include "snex_public/snex_SnexMetaFactory.cpp"

#if !HISE_NO_GUI_TOOLS
#include "snex_components/snex_WorkbenchData.cpp"
#include "snex_components/snex_ExtraComponents.cpp"
#include "snex_components/snex_JitPlayground.cpp"
#include "snex_components/snex_SnexSessionEditor.cpp"
#endif

#include "snex_cpp_builder/snex_jit_SnexSessionExporter.cpp"
#endif // !HISE_HEADLESS_SNEX_COMPILER

#endif

#if HISE_MINIMAL_SNEX_RUNTIME
#include "../JUCE/modules/juce_cryptography/juce_cryptography.h"
#ifndef ZSTD_STATIC_LINKING_ONLY
#define ZSTD_STATIC_LINKING_ONLY
#include "../hi_zstd/zstd/zstd.h"
#undef ZSTD_STATIC_LINKING_ONLY
#else
#include "../hi_zstd/zstd/zstd.h"
#endif
#include "snex_mir/src/mir-gen.h"
#include "snex_mir/snex_MirBuilder.h"
#include "snex_mir_runtime/PortableMirSignature.h"
#include "snex_mir_runtime/PortableMirValidation.h"
#include "snex_mir_runtime/PortableMirArtifact.cpp"
#include "snex_mir_runtime/PortableAstCodec.cpp"
#include "snex_mir_runtime/PortableInlineRoots.cpp"
#include "snex_mir_runtime/PortableLowering.cpp"
#include "snex_mir_runtime/PortableMirRuntime.cpp"
#include "snex_mir_runtime/PortableMirSnexObject.cpp"

#if HI_RUN_UNIT_TESTS
#include "snex_mir_runtime/PortableMirArtifactTests.cpp"

namespace snex {
SnexUnitTestRunner::SnexUnitTestRunner(const StringArray& optimizations)
{
	setAssertOnFailure(false);
	setPassesAreLogged(false);

	allTests.add(new CppExporterTest());
	allTests.add(new DiagnosticsParserTest());
	allTests.add(new mir_runtime::PortableMirArtifactTests());
	allTests.add(new IndexUnitTests());
	allTests.add(new SnexFileUnitTests());
	allTests.add(new SnexBasicTests());
	allTests.add(new SnexComplexTests());
	allTests.add(new SnexNodeTests());
	allTests.add(new SnexFFTTest());

#if HISE_INCLUDE_SNEX && SNEX_MIR_BACKEND
	registerPortableTests(allTests);
#endif

	for (auto t: allTests)
	{
		if (auto ft = dynamic_cast<jit::FilterableUnitTest*>(t))
		{
			ft->setOptimizations(optimizations);
		}
	}
}
}

#endif
#endif


