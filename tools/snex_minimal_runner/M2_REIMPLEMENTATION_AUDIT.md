# M2 implementation and cleanup audit

## Current result: M2 complete

Production export/load now use shared LoweringInput and ordinary MIR lowering.
macOS executes 307 scalar positives in both consumers. Four fixtures reject
explicitly at the restored opaque index boundary for unsafe policies. Aggregate
frame interpolation is implemented. Of the original 307 M0/M1 sources, 303
execute and four reject; all are accounted for, not all claimed as execution passes.
Unexpected compiler/export/load/execution failures are not converted to skips. The 87 other fixtures are individually listed by pathname
with negative-test or scalar CLI metadata reasons in coverage.json.

Windows native verification and both cross-OS consumption directions pass.
The Windows-to-macOS report records 307 positives, four expected index rejections,
87 exclusions and zero failures; the maintainer confirmed the same result for
macOS-to-Windows consumption. Together with both native suites, this completes M2.
The original scope and unsupported-policy boundary remain unchanged.

The maintainer explicitly froze security at existing guards. This is not a
malicious-artifact sandbox or a complete allocation/lifetime/bounds proof.
Known unchecked dyn/dyn_access2.h is recorded as functional parity at fixture
input 6, not safety for input 32. The prior mandatory static rejection required
the now-superseded hardening scope. Malformed code/receiver tests are validation-only;
CLI framing tests also check early --run failure without payload execution.

## Production integration

- Exporter uses the ordinary compiler adapter, mandatory fail-closed index extraction,
  native-root preparation, shared lowering inspection and LINP schema 6 encoding.
- Runtime bounded-decodes LINP, applies the explicit starting-offset/B64 framing
  guards, lowers/scans and compares the derived metadata surface before loading.
- Native root keys are real mangled source IDs, not synthetic n0/n1 identities.
  Existing host factory metadata supplies placement lifecycle and actual alignment.
- Native imports reuse existing maps. No extra host signature registry or general
  pointer relocation/ownership framework was introduced.
- Every getFrom must become a supported opaque request or reject atomically.
  The accidental ordinary-AST fallback has been removed. Runtime inspection
  independently rejects residual expanded index getFrom bodies before lowering.
  Unsupported safe configurations remain explicit coverage gaps, not safety claims.
  Published invalid helper requests reject; they never fall back to supplied code.
- Compiler destruction before load, repeated export/invocation, independent state,
  constructors/destructors, reload and failed-load preservation are tested.

## Parity fixes exposed during integration

- InitialiserList::ExpressionChild can read an already-folded constant without a
  live scope. Previously a second AST snapshot could lose cast initializer values.
- Existing initializer text/B64 strings use bounded payload-sized lengths instead
  of the 512-byte identifier cap. No constantStorage table was reintroduced.
- Empty objects receive actual aligned stack storage instead of alloca(0), so
  their constructor/destructor addresses have a valid starting byte.
- Removed a stray VectorOp tree dump from ordinary lowering.

The ordinary MIR dyn::referTo inliner still assigns an explicitly provided size
verbatim; new nonempty-view tests use a concrete extent rather than assuming the
native C++ -1 size convention. This pre-existing shared-lowerer behavior is not a
portable-specific regression or a new safety guarantee.

## Frame interpolation extension

The catalog now contains 126 entries: original 78 plus 48 generic scalar-lane frame
interpolators. New sampled SNEX harnesses calculate coordinates/alpha once and call
the existing scalar getInterpolated method per channel. Separate raw/reference
harnesses retain the actual ordinary getFrom path; original scalar samples remain.
Physical input stride and logical payload bytes have independently verified numeric
markers. Requests carry frameElements separately from elementSize and materialize
aggregate results in existing shared-lowerer stack storage. Schema 6 transports
that count; no old-schema fallback or expanded-body admission was added.

All 48 new configurations pass 336 instantiations and 4,519,776 bitwise lane
comparisons, including padding/tiny bounds and production load versus ordinary
getFrom/native C++ references. Frame-3/frame-4 and small dyn frame alias CLI cases
pass. The final compressed payload is 8,192 dictionary + 98,482 frames = 106,674
bytes, versus 52,320 before frame interpolation.

Small-width sampling exposed stale nested display aliases (eg. dyn<Element> after
Element acquires a builtin alias). Namespace layouts now retain cached actual type
identity as CanonicalID. Shared data/member lookup accepts both identities rather
than special-casing float2/float4 or deleting aliases such as block. This metadata
has a live ordinary/minimal-lowering use, unlike the removed storage-proof engine.
A same-function frame-3/frame-4 regression also exposed repeated MIR declarations
for aggregate inline temporaries/references. Their registers now use the existing
function-local declaration registry (allocations/assignments still execute each
time). No index-inliner refactor or new DSP access checks were introduced.

## Removed code and detours

- PortableAstCompiler.cpp and PortableAstValidation.cpp: restricted converter,
  second AST vocabulary and reconstruction/admission policy.
- PAST codec/API/primitive enum and LAST staging codec/API. LINP is the only
  executable payload transport; old magics/schemas are negative test inputs only.
- portableV2 mode, synthetic internalFunctions/addressTaken tables, special
  scalar spill implementation and PortableAddress parser/vocabulary entry.
- Unused MirCompiler binary writer, byte callback and thread-local writer state.
- PortableStorageValidation.h/.cpp/tests: unused independent storage/type proof
  engine. Removed its extra compiler layout tags and test-only call sites.
- constantStorage/StorageId preparation, records, wire branch and tests were
  already removed at the maintainer's request and remain absent.
- Reserved callable/root-layout tables and duplicated native size/alignment
  claims from artifact metadata; host factories remain authoritative.
- Unused MirFunctionCollection portability-violation accumulation; the actual
  shared-lowerer checks remain live at production inspection.
- Old binary-era batch corpus loop and flags, including its blanket exporter
  rejection skips. One production corpus runner handles native/cross-OS checks.
- Prototype handcrafted-PAST admission tests and obsolete policy ledgers/review.
  Replaced with production framing, metadata, corruption and parity regressions.

Retained the embedded index catalog, sampling sources and verification metadata,
scalar math corrections/inliners, ternary fix, instance import resolver and generic
native lifecycle. Raw MIR and templates are regenerated locally during verification,
not committed. Temporary interpolation experiments and their benchmark test were
removed before committing; production parity coverage remains. ASM inliners were
not revisited. No playground project changes or non-scoped builds.

## Coding-style follow-up

Portable/shared-lowering code now uses explicit nested namespace blocks, get-prefixed
accessors, methods before data members, named static helper structs and private
owning-class implementation helpers. Header dependencies moved from included .cpp
files to their unity translation units; the generated catalog remains class-scope
payload data. Heap-owned runtime/catalog states carry non-copyable leak detectors.
Control scopes and local-declaration/call boundaries follow the project's whitespace
conventions. The sampler emits the catalog's class-scope constants reproducibly;
compressed fragment contents and the LINP schema are unchanged.

ScopedMirImportResolver now uses JUCE ThreadLocalValue instead of C++ thread_local.
Per-thread borrowed tables remain isolated during simultaneous linking. Nested
scopes restore the outer table, and the outermost destructor returns its slot for
reuse with releaseCurrentThreadStorage(). First access can allocate and is confined
to load/JIT, never DSP execution. Existing nested/concurrent/exception resolver
tests pass with the JUCE implementation.

## Verification

- Full scoped playground unit suite: pass.
- Minimal build: pass, with full compiler/interpreter types excluded.
- Minimal CLI smoke: 8/8.
- Production portable regressions: 20/20, including frame interpolation, unsafe index export rejection,
  runtime expanded-body bypass rejection, native frame DSP and reference output.
- Sampler/catalog integrity: 9/9.
- Catalog diagnostics: 14/14, including fixed-dictionary reuse for changed samples.
- Portable CLI: 5/5.
- Production corpus: 307 positive executions, four explicit index rejections;
  original 303 positives + four rejections = 307 accounted for; 87 separate exclusions.
- Windows native suite: maintainer-confirmed pass.
- Windows-produced artifacts consumed on macOS: 307 positives, four expected
  rejections, 87 exclusions and zero failures.
- macOS-produced artifacts consumed on Windows: maintainer-confirmed same result.
- Dictionary packaging reuses the exact embedded 8 KiB dictionary, with no training
  or platform-dependent candidate selection. Strict catalog reproduction remains checked.

Commands, paths and expected results are in README.md. Current design and scope
are in hi_snex/snex_mir_runtime/PORTABLE_AST_V2.md and the migration plan. Later
Runtime Callable/roadmap stages still require architectural review before M3;
M2's completed cross-platform gate does not complete those integrations.
