#if SNEX_STANDALONE_PLAYGROUND && !defined(HI_RUN_UNIT_TESTS)
#define HI_RUN_UNIT_TESTS 1
#endif

#include "hi_snex.h"

#if HISE_INCLUDE_SNEX
#include "snex_public/snex_ExpressionBase.cpp"
#include "snex_mir/snex_Mir.cpp"
#if HISE_INCLUDE_SNOB
#include "snex_mir_runtime/PortableMirSignature.h"
#include "snex_mir_runtime/SnobSourceInterface.cpp"
#if !HISE_HEADLESS_SNEX_COMPILER
#include "snex_mir_runtime/PortableMirExporter.cpp"
#if HI_RUN_UNIT_TESTS || SNEX_STANDALONE_PLAYGROUND
#include "snex_core/snex_jit_ComplexTypeLibrary.h"
#include "snex_mir_runtime/PortableMirRuntimeTests.cpp"
#include "snex_mir_runtime/PortableProductionParityTests.cpp"
#include "snex_mir_runtime/MathScalarSemanticsTests.cpp"
#include "snex_mir_runtime/IndexSourceParityTests.cpp"

namespace snex
{
void registerPortableTests(OwnedArray<UnitTest>& tests)
{
	tests.add(new mir_runtime::PortableMirRuntimeTests());
	tests.add(new mir_runtime::PortableMirProvenanceTests());
	tests.add(new mir_runtime::PortableProductionParityTests());
	tests.add(new mir_runtime::MathScalarSemanticsTests());
	tests.add(new mir_runtime::IndexSourceParityTests());
}
}
#endif
#endif
#endif
#endif
