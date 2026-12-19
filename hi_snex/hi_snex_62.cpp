#if SNEX_STANDALONE_PLAYGROUND && !defined(HI_RUN_UNIT_TESTS)
#define HI_RUN_UNIT_TESTS 1
#endif

#include "hi_snex.h"

#if (HISE_INCLUDE_SNEX && SNEX_MIR_BACKEND) || HISE_MINIMAL_SNEX_RUNTIME
#include "snex_public/snex_ExpressionBase.cpp"
#include "snex_mir/snex_Mir.cpp"
#if HISE_INCLUDE_SNEX && SNEX_MIR_BACKEND && HISE_MINIMAL_SNEX_RUNTIME
#include "snex_mir_runtime/PortableMirSignature.h"
#include "snex_mir_runtime/PortableMirExporter.cpp"
#if HI_RUN_UNIT_TESTS || SNEX_STANDALONE_PLAYGROUND
#include "snex_core/snex_jit_ComplexTypeLibrary.h"
#include "snex_mir_runtime/PortableMirValidation.h"
#include "snex_mir_runtime/PortableMirRuntimeTests.cpp"
#include "snex_mir_runtime/PortableProductionParityTests.cpp"
#include "snex_mir_runtime/PortableLoweringTransportTests.cpp"
#include "snex_mir_runtime/MathScalarSemanticsTests.cpp"
#include "snex_mir_runtime/IndexCatalogParityTests.cpp"
#include "snex_mir_runtime/IndexFrameCatalogParityTests.cpp"
#include "snex_mir_runtime/IndexHelperPolicyTests.cpp"

namespace snex
{
void registerPortableTests(OwnedArray<UnitTest>& tests)
{
	tests.add(new mir_runtime::PortableMirRuntimeTests());
	tests.add(new mir_runtime::PortableMirProvenanceTests());
	tests.add(new mir_runtime::PortableProductionParityTests());
	tests.add(new mir_runtime::PortableLoweringTransportTests());
	tests.add(new mir_runtime::MathScalarSemanticsTests());
	tests.add(new mir_runtime::IndexCatalogParityTests());
	tests.add(new mir_runtime::IndexFrameCatalogParityTests());
	tests.add(new mir_runtime::IndexHelperPolicyTests());
}
}
#endif
#endif
#endif
