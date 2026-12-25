# snex-mir-instance-pointers - reusable MIR programs

North Star: Speed up plugin loading by sharing compiled JIT code without sharing DSP state between instances.

Currently multiple instances of the same SNOB need to be recompiled because the data pointers are embedded
in the JIT code. This project changes that to allow reusing JIT functions with different instance pointers
to speed up compilation times for multiple SNOB objects.

This has implications for the usability of end-user facing plugins so it's not just a backend-focussed 
optimization like you would expect it from other compiler-optimizations.

This is the proposed I phases 0-6, S9 production A, for ordinary SNEX JIT and v9 SNOB consumption. No shared
program implementation or acceptance is claimed. `snex` delegates A here directly. Supply isolation evidence
and measured reuse costs to `snex` and `snex-snob-project-integration`. Only reuse depends on this work, not
existing factory checks, handwritten network proof or XML generation. Host replacement and trust belong to B/C.

A miss still returns a ready, independently owned `JitObject` or `snob::Runtime`. Copying a handle must not
construct a second processor. Make new instantiation explicit. Use one generated convention even for exclusive
programs. Do not switch global storage, select instances through thread-local state or generate trampolines.
Keep SNEX syntax, public signatures, v9 bytes, O3, interpreter, native import conventions, `OpaqueNode` layout,
project DLL ABI and bundled MIR unchanged. No background compilation, persistent cache, serialized machine
code or new format. Keep compilation, lookup, allocation, construction and teardown off the audio thread.
Processing calls prebound pointers without locks, lookup or per-call reference counting.

## Phase 0 - establish the baseline and find every caller
- Record current Debug results and keep representative v9 artifacts, input and rendered WAVs. Ask the
  maintainer for fresh Release and headless cold/repeated loads, peak and retained memory, binary size and
  throughput. S9's Windows x64 O3 v8 StretchPlayer Release median (278.39 ms, seven fresh processes after
  one warmup) predates compiler cleanup. Neither v8 exchange nor portable MIR retirement proves v9 parity.
- S9:7-20 reports 960 playground and 41 CLI cases including source-free multi-node parameter dispatch,
  not shared execution. Trace `snex_snob/SnobExporter.cpp:40-104` (embedded prepared source),
  `SnobArtifact.h:52-54` and `SnobArtifact.cpp:463` (v9 only), `SnobRuntime.cpp:203-219` (restore parameter
  enum scopes before parsing, compile locally and compare interfaces). Keep ABI/language/library at 1,
  units and `validate --agent` output `parameterEnums` intact. Source-free means no authoring files.
- Paths below are under `hi_snex/` unless qualified. Trace raw entry points, unchecked calls, generated
  addresses passed to native code, external receivers, pointer immediates and global initializers through
  JIT, SNOB, CLI, workbench and tests. Save ordinary MIR dumps for scalar, nested member, native call and
  complex return cases, including no inlining so missing forwarding is visible.
- Follow `scheduleRootLifetime()` in `snex_core/snex_jit_BaseScope.cpp` through `resolveLifecycleBody()`,
  construction, failure cleanup, teardown and `InitialState` replay. Record `native-root-lifetime`,
  `template_root_constructor.h` and `template_plain_parameter.h` before changes.
- Q7: `snex_cli/snex_Scenarios.cpp:15-53,61-71` rebinds callbacks and manages adapter lifetimes.
  `snex_core/snex_jit_JitCompiledFunctionClass.cpp:63-71` restores bytes at fixed addresses with roots
  inactive, then reconstructs them. `tools/snex_compiler/test_cli_additions.py:978` checks fresh globals.
  This exceeds DSP reset but proves no concurrency. Keep the reported Windows smoke and 18 sweep renders
  separate from `testHardcodedCallableReset` in `unit_test/snex_jit_SnexComplexTests.cpp:90-169`
  (binding reset and nested dispatch; result unconfirmed).

## Phase 1 - forward a hidden root pointer, still without sharing

In `snex_mir/snex_MirInstructions.cpp` and `snex_MirState.{h,cpp}`, classify definitions, prototypes,
overloads and calls identically. Prefix source arguments as follows, even for stateless generated helpers:

| Target | Prefix |
| --- | --- |
| Generated free or static function | `_instance_` (root storage) |
| Generated member | `_instance_`, `_this_` (current receiver with base adjustment) |
| Native free function, intrinsic, heap or vector helper | No change |
| Native member or bound host function | Existing receiver only |

Forward the same `_instance_` through every generated call, including free helpers called from members.
Keep return operands and complex results separate from argument numbering. Initially bind a stable non-null
address with existing globals. In `snex_mir/snex_MirObject.cpp` bind `FunctionData::object` alongside
`function`, not in public `FunctionData::args`. In `snex_snob/SnobSourceInterface.cpp` and `SnobSignature.h`
check the physical prefix separately. Preserve public argument count and type checks, typed overload
resolution and callback safety. Never serialize the pointer.
Replace raw `Runtime::findFunction()` results with bound pairs. Migrate scalar dispatch, expressions,
scriptnode callbacks, parameter setters, CLI and direct test calls. Audit unchecked invocations in
`snex_library/snex_CallbackCollection.cpp`. Prefer existing object-aware helpers. Do not infer hidden
arguments or sharing for arbitrary untyped MIR. Keep raw MIR export rejection coverage in
`snex_snob/SnobRuntimeTests.cpp:487-491`. Preserve the interpreter's context convention.
Update lifecycle registration and `MirFunctionCollection::resolveLifecycleBody()` to match void generated
constructor/destructor bodies taking both pointers instead of just `_this_`. Preserve full MIR labels and
concrete specialization. For default construction and destruction bind `_instance_` as `FunctionData::object`
and pass the adjusted receiver as `_this_`. Native placement and destruction hooks take storage only.
Require passing JIT and SNOB suites, including pre-change v9 artifacts, overloads, mixed scalars, members
and native imports.
`float process(float)` must still expose `float(float)`.

## Phase 2 - move globals into aligned instance storage

Build the typed root layout before lowering uses. Check size and offset arithmetic. Record symbol identity,
offset, logical size, target alignment and constructor-free bytes from `snex_jit/snex_jit_OperationsObjects.h`.
Preserve namespaces, shadowing and distinct empty-object addresses. `InitValuesB64` padding is not alignment.
Never copy a live native object. Share constants only with established immutability and lifetime.
Replace scalar and complex global emission in `snex_mir/snex_MirInstructions.cpp`. Lower references through
the register manager to `_instance_ + offset`. Cover scalar loads and stores, address-taking,
references, value copies, spans, nested members and inlined bodies. For `MemoryReference` with `IsPointerMember`
materialize the base in a register even for direct globals. Keep member offsets receiver-relative and pointer
loads, stores and null checks full width. Use the same block for `getVariablePtr()`, debugger inspection and
native initialization, with a non-null base even for empty state.
Rebase internal links, exclude uncertain provenance from sharing and never retain compiler-owned pointers.
Keep `parameter::plain` targets null until constructors wire final storage. Never copy A's bound target to B.
Require existing tests to pass with one instance per compilation. Check large and nonuniform initializers,
padding, alignment and heaps. No mutable global may rely on a context-owned MIR data address.

## Phase 3 - separate immutable programs from live collections

Extract `mir::CompiledProgram` in `snex_mir/snex_MirObject.{h,cpp}`. Finish linking and code generation before
publication. Freeze context, modules, generated functions, typed root index, layout, initial bytes by offset,
schedule, lifecycle identities and metadata. No later modules or binding changes. Each `MirFunctionCollection`
remains a `jit::FunctionCollectionBase` owning aligned state, resolved receivers, bound teardown contexts
and `liveRoots`. It retains the program, not the compiler, frontend scope or first instance. The last program
owner releases the MIR context.

1. Retain the compiler schedule. `FunctionCollectionBase::NativeRoot` can identify native placement or a SNEX
   body. Share identity, relative offset, size, stable hooks and unbound bodies. Keep `StructType::visitLifetime()`
   order: bases, owned members, enclosing body. Do not rediscover leaves or double-construct implicit children.
2. For both compilation's first instance and explicit instantiation, allocate aligned storage, restore bytes,
   bind lifecycle functions and run the schedule before exposing callbacks. A borrowing interpreter does
   not replay the schedule. Reuse `initialiseNativeRoots()` and `destroyNativeRoots()` in
   `snex_core/snex_jit_JitCompiledFunctionClass.cpp`. Run native placement in C++, not through MIR unwinding.
3. Arm destructors only after success. Reverse completed steps including SNEX bodies on failure. Keep storage,
   code and bindings alive through teardown, then release storage before code. Preserve `InitialState` replay
   in `snex_cli/snex_Scenarios.cpp` using the new layout. Allow explicit additional instances only for
   audited self-contained code. Keep caching disabled through phase 5.

**Prove isolation before caching.** Compile `int counter = 0; int increment() { return ++counter; }` once.
Require identical function addresses but different objects. Expect A=1, A=2, B=1. Destroy compiler and A;
expect B=2. Reverse destruction order and repeat with a native object and independent heaps.
Adapt `tools/snex_playground/test_files/inheritance/template_plain_parameter.h`: two globals in one instance
are insufficient. Interleave separate setter and frame calls on A and B. Set 3 and 5, process zero-valued
frames and expect 3 and 5. Set A to 12; B stays 5. Destroy A and compiler, then update and process B. Reverse
order and repeat with and without inlining. Fail midway through B in `native-root-lifetime`: only completed
B steps unwind and A remains usable.

## Phase 4 - exclude active host receivers

Bypass lookup before compilation for active host runtime callables. Forbid publication and extra instances too.
Matching signatures, addresses or script IDs do not guarantee lifetime. Keep direct receivers session-exclusive;
invalidate calls and release before receivers die. Never prolong a script API object's lifetime for reuse.
No receiver rebinding system. Audit `snex_mir/snex_MirCompilerAdapter.cpp`,
`LoweringInput::getExternalObject()`, `PointerValue`, initial bytes and imports. Freeze final eligibility on
`CompiledProgram` and enforce it on explicit instantiation too.
Unknown or instance-bound dependencies prevent publication. Stable native imports can qualify. Stripped debug
calls qualify only without receiver dependencies; bypass lookup if uncertain. Check identical signatures on
two hosts with distinct receivers, script recompilation, stripping and scenario forwarding. Prove concurrent
processing keeps parameters, external data, voices and native state independent. No program shared with B
may retain host A's receiver.

## Phase 5 - measure before reuse

Compare Debug playground and compiler results for JIT and source-deleted SNOB, with and without inlining.
Add focused regressions for nested calls, pointer arguments, native lifetime and rollback, FFT, peak/gain
and polyphony. Compare StretchPlayer renders against phase 0 with identical input, automation and external
data, then concurrent distinct inputs, both teardown orders and survival after compiler teardown. Request
maintainer Windows x64 and Apple Silicon cold compile, instantiation, teardown, executable and retained bytes,
per-instance memory and block/frame throughput. Investigate regressions before selective optimizations.

## Phase 6 - reuse only eligible live programs

Define process/module-local safe acquisition and release without unbounded strong retention. Key exact prepared
source, referenced effective definitions, optimizations, target/compiler/library settings and import contracts,
not filename or short hash. Independently validate each artifact, authorization, compatibility, parameters,
properties, channels and callbacks even on hits. Reject an incompatible interface even if prepared source
matches. Do not equate interface checks with replaying authoring context (Q7; policy remains with C/D).
Keep artifact metadata and instance bindings separate.
Publish completed eligible programs only. Race misses and inject compile/construction failures without partial
entries or damage to live instances. Two matching live loads compile once. Changed dependencies miss, unrelated
settings hit, host callables bypass and last release reclaims. Hits skip frontend, lowering, linking and codegen.
Require independent DSP behavior on warm loads. Report hit/miss timings, warm instantiation cost and memory
savings before considering longer retention or disposable disk storage.

## Future document relationships
- `maintains` [guidelines/snex/runtime.md](../../../../guidelines/snex/runtime.md) for instance and root lifetime.
- `references` [guidelines/snex/snob-format.md](../../../../guidelines/snex/snob-format.md) for v9 compatibility.
- `references` [guidelines/snex/callables.md](../../../../guidelines/snex/callables.md) for receiver contracts.

Provenance: [I](../../migration_payload/MIR_INSTANCE_POINTER_PLAN.md),
[S9](../../migration_payload/SNOB_PROJECT_NODE_INTEGRATION_PLAN.md), [ownership](../ARCHITECTURE.md),
[inventory](../INVENTORY.md) and [Q3/Q7](../CLAIM_RESEARCH.md). These links are context, not gates.
