#if SNEX_STANDALONE_PLAYGROUND && !defined(HI_RUN_UNIT_TESTS)
#define HI_RUN_UNIT_TESTS 1
#endif

#include "hi_snex.h"

#if HISE_INCLUDE_SNEX
#include "snex_public/snex_ExpressionBase.cpp"
#include "snex_mir/snex_Mir.cpp"
#if HISE_INCLUDE_SNOB
#include "snex_snob/SnobSignature.h"
#include "snex_snob/SnobSourceInterface.cpp"
#if !HISE_HEADLESS_SNEX_COMPILER
#include "snex_snob/SnobExporter.cpp"
#if HI_RUN_UNIT_TESTS || SNEX_STANDALONE_PLAYGROUND
#include "snex_core/snex_jit_ComplexTypeLibrary.h"
#include "snex_snob/SnobRuntimeTests.cpp"
#include "snex_snob/SnobParityTests.cpp"
#include "snex_snob/MathScalarSemanticsTests.cpp"
#include "snex_snob/IndexSourceParityTests.cpp"
#if SNEX_STANDALONE_PLAYGROUND
#include "unit_test/system/SystemTests.cpp"
#if HISE_INCLUDE_SCRIPTNODE_METADATA || HISE_INCLUDE_GRAPH_PREPROCESSOR
#include "../tools/snex_playground/system_tests/LibraryParity.cpp"
#endif
#endif

namespace snex
{
void registerSnobTests(OwnedArray<UnitTest>& tests)
{
	tests.add(new snex::snob::RuntimeTests());
	tests.add(new snex::snob::ExportValidationTests());
	tests.add(new snex::snob::ParityTests());
	tests.add(new snex::snob::MathScalarSemanticsTests());
	tests.add(new snex::snob::IndexSourceParityTests());
#if SNEX_STANDALONE_PLAYGROUND
	tests.add(new system_tests::SystemTests());
#if HISE_INCLUDE_SCRIPTNODE_METADATA || HISE_INCLUDE_GRAPH_PREPROCESSOR
	tests.add(new system_tests::LibraryParity());
#endif
#endif
}
}
#endif
#endif
#endif
#endif
