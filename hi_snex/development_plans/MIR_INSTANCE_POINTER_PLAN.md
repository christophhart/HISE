# MIR instance pointers and reusable compiled programs

Status: Proposed. No implementation yet.

The [SNOB project node integration plan](SNOB_PROJECT_NODE_INTEGRATION_PLAN.md) is the main project
roadmap. This plan covers its reusable MIR program and in-memory caching milestone. The compiler change
applies to ordinary SNEX JIT compilation as well as format 9 SNOB consumption.

## Goal and acceptance criteria

Compile a SNEX program once, then construct multiple live DSP instances with the same machine code and
independent mutable state. A cache hit skips frontend compilation, MIR lowering, linking and code generation.
A cache miss must still produce a fully functional, independently owned instance.

- Keep the SNEX language, public function signatures, format 9, O3 optimizations, interpreter, native import
  conventions, `OpaqueNode` layout and project DLL ABI unchanged. No changes to the bundled MIR library.
- Use one generated calling convention, including for non-shareable programs. Do not switch global storage,
  use thread-local instance selection or generate per-instance trampolines.
- Compilation, cache access, allocation, construction and teardown stay off the audio thread. Processing uses
  prebound pointers, not lookups, locks or reference-count operations per call.
- Active host runtime callables make a program non-shareable. Do not build a receiver rebinding system.
- No persistent cache, machine code serialization, background compilation or new artifact format here.

## Ownership and calling convention

```text
JitObject / snob::Runtime A             JitObject / snob::Runtime B
    MirFunctionCollection A                 MirFunctionCollection B
    aligned instance storage A              aligned instance storage B
    live native roots A                     live native roots B
                 |                                  |
                 +-------- mir::CompiledProgram ----+
                           MIR context and modules
                           generated functions and typed root index
                           layout, initial bytes and native root hooks
                           immutable metadata and shareability decision
```

Keep `MirFunctionCollection` as the instance-side `jit::FunctionCollectionBase`. Each live collection
retains its program. Only the last program owner releases the MIR context. Never retain a compiler,
frontend scope, original instance or mutable host object merely to keep a cache entry alive.
Ordinary compilation still returns a ready-to-use `JitObject`. Creating another instance must be explicit;
copying an existing handle must not silently construct a new DSP object.

| Target | Generated arguments before source arguments |
|---|---|
| SNEX free or static function | `_instance_` |
| SNEX non-static member | `_instance_`, `_this_` |
| Native free function or intrinsic | Unchanged |
| Native member or bound host function | Existing receiver only |

`_instance_` addresses the root storage. `_this_` addresses the current member object, including any base
offset adjustment. Neither is a public SNEX argument. Keep MIR return operands and complex result handling
separate from argument numbering. Initially pass `_instance_` even to stateless generated functions.

## Phase 0 - Baseline and call-site inventory

- [ ] Record current Debug suite results and retain representative pre-change format 9 artifacts and WAVs.
      Request current maintainer Release timings. Do not use the historical StretchPlayer load time as a
      baseline for the recently optimized compiler.
- [ ] Trace raw entry points, unchecked calls, generated function addresses passed to native code, external
      receivers, pointer immediates and global initializers. Include JIT, SNOB, CLI, workbench and test callers.
- [ ] Capture ordinary MIR dumps for scalar, nested member, native call and complex return examples. Include
      a no-inlining configuration so optimizations cannot conceal missing instance propagation.

## Phase 1 - Introduce the hidden argument

- [ ] In `snex_mir/snex_MirInstructions.cpp` and `snex_MirState.{h,cpp}`, use one target classification for
      definitions, prototypes, overloads and calls. Forward `_instance_` through all generated calls, including
      helpers called from members. Preserve native imports, heap/vector helpers and existing `_this_` logic.
- [ ] Initially bind a stable non-null instance address while retaining existing global storage. Do not enable
      sharing yet. In `snex_MirObject.cpp`, hide the internal argument from `FunctionData::args` and bind
      `FunctionData::object` alongside `function`. Preserve typed overload resolution and callback safety.
- [ ] In `snex_snob/SnobSourceInterface.cpp` and `SnobSignature.h`, validate the physical hidden argument
      separately from the public ABI. Do not weaken argument count/type checks or serialize the hidden pointer.
- [ ] Replace raw `Runtime::findFunction()` results with bound object/function pairs. Migrate scalar dispatch,
      expressions, scriptnode callbacks, parameter setters, CLI and direct test invocations. Audit unchecked
      calls in `snex_library/snex_CallbackCollection.cpp`. Prefer existing object-aware call helpers.
- [ ] Keep raw MIR input separate: do not infer a hidden argument or shareability for arbitrary untyped MIR.

Exit: Existing JIT and SNOB suites pass, including pre-change format 9 artifacts, overloads, mixed scalar arguments,
member calls and native imports. The public signature of `float process(float)` remains `float(float)`.

## Phase 2 - Move mutable globals into instance storage

- [ ] Build a root layout from typed declarations before lowering uses. Record symbol identity, offset, logical
      size, alignment and initial bytes. Preserve local shadowing, namespaces and distinct empty-object addresses.
      Use target type alignment, not the padding of `InitValuesB64`. Check size and offset arithmetic.
- [ ] Replace scalar and complex global emission in `snex_MirInstructions.cpp`. Reuse constructor-free initial
      values from `snex_jit/snex_jit_OperationsObjects.h`. Do not copy live native objects. Keep immutable
      constants in shared storage only when their lifetime and immutability are established.
- [ ] Lower global references to `_instance_ + offset` through the existing register manager. Handle scalar
      loads/stores, address-taking, references, by-value copies, spans, nested members and inlined bodies.
- [ ] Resolve `getVariablePtr()`, root storage, debugger inspection and native initialization against the same
      aligned instance block. Keep a valid non-null receiver even when there are no mutable globals.
- [ ] Audit initial references and pointers. Recreate instance-relative links against the new base. Reject
      sharing when provenance cannot be established; never leave a dangling compiler-owned pointer.

Exit: One instance per compilation still passes all existing tests. No mutable SNEX global relies on a
context-owned MIR data address. Check large and nonuniform initializers, padding, alignment and heap storage.

## Phase 3 - Separate program ownership and instance lifetime

- [ ] Extract `mir::CompiledProgram` from `MirFunctionCollection` in `snex_mir/snex_MirObject.{h,cpp}`.
      Finish all module linking and code generation before publishing immutable program data. Do not append
      modules or change host bindings on a published program.
- [ ] Add an explicit instantiation path that allocates aligned storage, initializes it, runs native root hooks
      and binds functions to that instance. Keep the existing compile-and-create-first-instance path.
- [ ] Reuse `FunctionCollectionBase::initialiseNativeRoots()` and `destroyNativeRoots()` in
      `snex_core/snex_jit_JitCompiledFunctionClass.cpp`. Store initial bytes by offset, not by original address.
      On failure destroy only successfully constructed roots in reverse order. Release storage before the
      program, and keep code and required bindings alive throughout destruction.
- [ ] Preserve the sequential scenario workflow in `snex_cli/snex_Scenarios.cpp`. Its `InitialState` currently
      resets fixed addresses. Reuse the new layout without confusing sequential reset with simultaneous sharing.
- [ ] Initially allow additional instances only for audited self-contained programs. Keep the cache disabled.

First acceptance test: compile `int counter = 0; int increment() { return ++counter; }` once. Create A and B.
Assert identical function addresses, different object addresses and results A=1, A=2, B=1. Destroy the compiler
and A, then verify B=2. Repeat in reverse destruction order and with a native object and independent heaps.

## Phase 4 - Enforce shareability and callback lifetime

- [ ] Before cache lookup, bypass it for active host runtime callables. A matching signature, receiver address
      or script ID does not make an API object safe to reuse after script recompilation.
- [ ] Retain direct receiver emission for exclusive programs. Audit `snex_MirCompilerAdapter.cpp`,
      `LoweringInput::getExternalObject()`, `PointerValue`, initial data and native imports. Record the final
      eligibility decision on the program. Unknown or instance-bound dependencies prevent publication.
- [ ] Enforce the same decision for explicit additional instantiation. An exclusive program may run normally
      under its owning session. Invalidate calls and release it before the script's receiver objects die.
- [ ] Stripped debug calls are eligible only when no live receiver dependency remains. Conservatively bypass
      lookup if this cannot be established beforehand. Ordinary stable native library imports are eligible.
- [ ] Test two hosts exposing identical signatures with distinct receivers, script recompilation, stripped
      debug calls and sequential scenario forwarding. No shared program may retain a receiver from host A.

Exit: Independent instances can process concurrently with separate parameters, external data, voices and
native state. Bound host code cannot enter the cache or be independently cloned.

## Phase 5 - Measure correctness, throughput and memory

- [ ] Run the documented Debug playground and compiler workflows. Add focused regressions for nested calls,
      pointer arguments, native lifetime and rollback, FFT, peak/gain, polyphony and source-deleted SNOBs.
      Exercise both direct JIT and SNOB paths, with and without inlining.
- [ ] Compare StretchPlayer output to the same pre-change input, automation and external data. Test concurrent
      instances with different inputs, reversed destruction order and survival after compiler teardown.
- [ ] Request maintainer measurements on Windows x64 and Apple Silicon: cold compile, subsequent instance
      creation, teardown, executable memory, retained program bytes, incremental instance memory, block and
      frame throughput. Investigate regressions before adding selective hidden-argument optimizations.

## Phase 6 - In-memory cache

- [ ] Start with reuse of live programs, not a persistent or unbounded strong-reference cache. Define a
      process/module-local owner and safe acquisition and teardown. Keep all cache operations off the audio thread.
- [ ] Key by exact compilation inputs: prepared source identity, effective referenced runtime definitions,
      optimization settings, target/compiler/library configuration and relevant import contracts. Do not key
      by filename or a short hash alone. Do not fragment the cache for unrelated runtime settings.
- [ ] Validate each artifact and its public interface independently, including parameters, node properties,
      channel requirements and callback contracts. A cache hit must not bypass trust or compatibility checks.
      Keep artifact-specific metadata and per-instance bindings out of shared mutable state.
- [ ] Publish only completed, eligible programs. Handle concurrent misses, failed compilation and failed
      instance creation without exposing partial entries or invalidating live instances.
- [ ] Verify one compilation for two matching live loads, misses for changed dependencies, hits for unrelated
      settings, bypass for host callables and reclamation after the last owner releases the program.

Exit: Warm loads skip compilation and retain independent DSP behavior. Report actual hit/miss timings and
memory costs to the main roadmap before considering retention beyond the last instance or a disk cache.
