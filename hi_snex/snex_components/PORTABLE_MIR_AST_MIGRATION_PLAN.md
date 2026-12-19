# Portable SNEX shared-lowerer migration

Historical record only. The lowered AST transport and minimal runner have been retired. See
[SNOB project integration](SNOB_PROJECT_NODE_INTEGRATION_PLAN.md) for the source-based format and tests.

## Historical status: M2 complete

Production export and loading now use compiler-independent LoweringInput and the
ordinary MIR lowerer. The restricted portable converter and reconstruction policy
have been removed. There is one executable artifact path: SNOB v2 containing LINP
schema 6, not binary MIR or a second portable language.

macOS and Windows native verification pass, including the scoped playground suite,
minimal runtime and production corpus. The macOS checklist also passes 8 CLI smoke
checks, 20 production portable tests, 9 sampler tests, 14 catalog-diagnostic tests
and 5 portable CLI tests. The maintainer confirmed the Windows suite passes.
Both native corpus runs execute 307 positives in the full and minimal consumers.
Four additional fixtures reject explicitly for unsupported unsafe index policies.
Frame-3/frame-4 interpolation now passes. Of the original 307 M0/M1 sources,
303 execute and four reject. Full execution parity is not claimed; no unexpected
exporter/load failures are converted to skips. The other 87 fixtures have individually reported negative-test
or unsupported scalar CLI metadata dispositions.

Both cross-OS consumption gates pass without re-exporting: macOS-produced artifacts
on Windows and Windows-produced artifacts on macOS. Each direction reports 307
positives, four expected index rejections, 87 listed exclusions and zero failures.
The Windows-to-macOS report is verified-on-mac.json; the maintainer confirmed the
same result on Windows. These results apply to the retired format, not format 8.

## Agreed scope

The maintainer explicitly froze security at the existing guard level. Do not
restart full allocation/extent/lifetime/type/effect proofs or a sandbox redesign
as M2 prerequisites. Preserve bounded closed decoding, constrained MIR generation,
fixed host function maps, managed native lifecycle and explicit known-allocation
starting-offset checks. There are no new per-access DSP checks or duplicated
native function signature/ABI registries.

This is NOT a malicious-artifact sandbox. Ordinary shared MIR memory accesses and
unchecked SNEX indexing remain the source author's responsibility. Checksums are
integrity checks, not authentication. Use trusted artifacts and host coordination
for load/JIT/destruction, never on the audio thread or concurrently with execution.

The previously reviewed dyn/dyn_access2.h rejection belonged to the superseded
static-proof scope. Its fixture input 6 passes functional parity, but input 32
can exceed the allocation. That known unchecked source is explicitly recorded in
portable_corpus.json and every corpus report; it is not certified safe and its
invalid-input case is not executed. No path-specific admission hack was added.

SNEX root/class initializers are not an outside-memory entry point. The separate
constantStorage/StorageId subsystem, typed-storage preparation/validation detour
and speculative general data relocation work are removed. Existing InitValues,
InitValuesB64 and resolved initializer expression tables remain the representation.
A concrete source parity failure is required before adding more relocation work.

## Implemented architecture

- Full compiler resolves ordinary AST and descriptors; no compiler/type-parser
  objects enter the minimal runtime.
- The catalog contains the original 78 entries plus 48 frame interpolation helpers.
  Coordinates/alpha are shared across lanes; existing scalar getInterpolated methods
  provide the arithmetic. Physical frame stride and logical lane count are distinct.
  All 126 entries are sampled; 4,519,776 additional native/reference/portable bitwise
  lane comparisons pass. Schema 6 carries the frame lane count.
- Every index getFrom expansion must become a supported opaque IndexAccess
  request. Unsupported policies/configurations reject atomically. Runtime
  inspection also rejects residual expanded index getFrom bodies before lowering.
  Invalid published requests reject; no ordinary-AST or supplied-MIR fallback exists.
- Registered native root snapshots become symbolic factory bindings and aligned
  JIT-owned BSS. Host wrappers placement-construct and reverse-destroy instances.
- Bounded LINP transports AST, types, functions, layouts, existing initializer
  tables, symbolic external classifications, native bindings and helper requests.
  Function-pointer diagnostics and unused layout defaults are not transported.
- Runtime reconstructs shared input, applies the explicit starting-offset and
  initializer framing guards, lowers, checks MIR structural/transfer policy and
  registered imports, and compares derived function/factory/import metadata.
- --validate performs lowering/scanning but no module loading, linking, code
  generation or payload execution. Failed loads preserve the previous instance.
- Native function pointers resolve through the existing host maps. No compiler
  address replay, general ownership framework or shared_ptr<void> factory exists.

## Completed cleanup

Removed the restricted AST compiler/validator and their vocabulary/codec; PAST
and LAST transports; portableV2 mode, synthetic internal-function/address-taken
lists, prototype-only scalar spills and PortableAddress parser; unused binary-MIR
writer; typed storage graph validation and its extra compiler layout metadata;
reserved callable/root-layout/native-layout metadata; duplicate old batch runner,
prototype policy ledgers and obsolete admission tests/documentation.

Retained the embedded catalog and sampling sources/metadata. Sampled MIR reference
modules/templates are regenerated locally during verification rather than committed.
Temporary optimization experiments and their benchmark test were removed; production
parity tests remain. ASM inliners are outside this work and must not be revisited.
No playground project changes or non-scoped builds were made.

## Later work after M2

The Windows native and both cross-OS gates are closed. Runtime Callable binding
and unfinished stages of PORTABLE_MIR_BACKEND_PLAN.md still need a separate
architectural review before implementation. M2 completion does not mark callback,
expression-node or project/plugin export integration complete. Preserve ordinary
SNEX/interpreter/C++ output, native ABI and HiseScript bindCallback()/finalise().
