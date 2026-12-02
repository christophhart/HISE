

#if (defined (_WIN32) || defined (_WIN64))
#pragma warning( push )
#pragma warning( disable : 4005)
#pragma warning( disable : 4018)
#pragma warning( disable : 4090)
#pragma warning( disable : 4101)
#pragma warning( disable : 4130)
#pragma warning( disable : 4152)
#pragma warning( disable : 4189)
#pragma warning( disable : 4204)
#pragma warning( disable : 4214)
#pragma warning( disable : 4267)
#pragma warning( disable : 4310)
#pragma warning( disable : 4389)
#pragma warning( disable : 4459)
#pragma warning( disable : 4701)
#pragma warning( disable : 4702)
#pragma warning( disable : 4703)
#pragma warning( disable : 4706)
#else
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wconversion"
#pragma clang diagnostic ignored "-Wunguarded-availability-new"
#pragma clang diagnostic ignored "-Wmacro-redefined"
#pragma clang diagnostic ignored "-Wunused-variable"
#pragma clang diagnostic ignored "-Wunused-function"

#endif

/* MIR vendor notes:
   The core and target generators were updated to upstream v1.0.0 in
   0227c862e (May 2024). MIR_API_VERSION 0.2 is not the release version.
   mir-aarch64.c remains based on v0.1.2 and was adapted for macOS in
   400eaf82e; that commit also disabled wrapper/thunk setup in mir.c and
   mir-gen.c. mir-bin-driver.c is v0.1.2 but is not built by HISE.
   Before updating MIR, reconcile these local changes, review the mir.h
   MIR_INLINE workaround and real-time.h Windows guard, and test both
   x64 and Apple Silicon builds. The generator is included by hi_snex_60.c.
 */
#if HISE_INCLUDE_SNEX || HISE_MINIMAL_SNEX_RUNTIME
#define MIR_NO_INTERP 1
#define MIR_NO_IO 0
#if !HISE_INCLUDE_SNEX
#define MIR_NO_SCAN 1
#endif
#include "snex_mir/src/mir.c"
#endif

#if (defined (_WIN32) || defined (_WIN64))
#pragma warning( pop ) 
#else
#pragma clang diagnostic pop
#endif
