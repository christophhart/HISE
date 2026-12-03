#include "hi_snex.h"

#if (HISE_INCLUDE_SNEX && SNEX_MIR_BACKEND) || HISE_MINIMAL_SNEX_RUNTIME
#include "snex_mir/snex_Mir.cpp"
#if HISE_INCLUDE_SNEX && SNEX_MIR_BACKEND && HISE_MINIMAL_SNEX_RUNTIME
#include "snex_mir_runtime/PortableMirExporter.cpp"
#if HI_RUN_UNIT_TESTS || SNEX_STANDALONE_PLAYGROUND
#include "snex_mir_runtime/PortableMirRuntimeTests.cpp"
#endif
#endif
#endif
