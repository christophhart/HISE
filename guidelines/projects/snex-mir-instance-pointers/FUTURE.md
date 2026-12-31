# Outstanding work - snex-mir-instance-pointers

### Outstanding notes

- Supply isolation evidence and measured reuse costs to `snex` and `snex-snob-project-integration`. Only reuse depends on this work, not existing factory checks, handwritten network proof or XML generation. See [S9](../../../hi_snex/development_plans/migration_payload/SNOB_PROJECT_NODE_INTEGRATION_PLAN.md) and [ownership](../../../hi_snex/development_plans/migration/ARCHITECTURE.md).
- Use [runtime](../../snex/runtime.md), [SNOB v10](../../snex/snob-format.md) and [callables](../../snex/callables.md) as current references. Update runtime ownership documentation with the implementation. Older migration plans are historical, not the current artifact contract. Source paths below are relative to `hi_snex/` unless qualified.
- C4.1 metadata lookup and DSL library resolution can proceed independently. Coordinate changes to generated callbacks, project imports, host replacement and HiseScript receiver lifetime before integration. Do not redesign the exporter or change the shared catalogue to implement the hidden argument.
- Longer retention or disposable disk storage is deferred until hit/miss timings, warm instantiation cost and memory savings are reported.

## M0 - Establish the baseline and find every caller

- Record commit, toolchain, architecture, flags and current Debug results. Retain pre-change v10 bytes, inputs, automation, external data and rendered WAVs for a raw function, a wrapped processor, a generated network with runtime targets and [InstanceEcho](../../../tools/snex_compiler/graph_tests/handwritten/InstanceEcho.snex), the public stereo delay fixture replacing private StretchPlayer. Rebuild stale fixtures before starting: `Artifact::FormatVersion` is 10 and the reader rejects v9. Keep an older version as a negative test only.
- Capture fresh Release headless measurements for cold and repeated loads, peak and retained memory, binary size and throughput. Use the [merged performance measurements](../../../tools/snex_compiler/compile_baseline.md) for context only. Separate cold local compilation, repeated independent loads and, once available, explicit instantiation from one program. Record live instance counts and compiler teardown. Do not infer warm costs from XML export.
- Trace `snex_snob/SnobExporter.cpp`, `SnobArtifact.{h,cpp}` and `SnobRuntime.cpp` through prepared source, project node resolution, callback checks, enum restoration, `compilePreprocessedCode`, `describeSource` and `checkInterface`. Compare public metadata, not generated MIR labels.
- Inventory raw entry points, unchecked calls, generated addresses passed to native code, external receivers, pointer immediates and global initializers across JIT, SNOB, CLI, workbench and tests. Save ordinary MIR dumps for scalar, nested member, native call and complex return cases, including builds without inlining to expose missing forwarding.
- Follow `scheduleRootLifetime()` in `snex_core/snex_jit_BaseScope.cpp` through `resolveLifecycleBody()`, construction, failure cleanup, teardown and `InitialState` replay. Record `native-root-lifetime`, `template_root_constructor.h` and `template_plain_parameter.h` before changes.
- Trace Q7 callback rebinding, adapter lifetimes and fixed-address state restoration. Distinguish the existing reset evidence from concurrency and shared-instance isolation.

## M1 - Forward a hidden root pointer without sharing

- In `snex_mir/snex_MirInstructions.cpp` and `snex_MirState.{h,cpp}`, classify definitions, prototypes, overloads and calls identically. Implement the generated calling convention, initially binding a stable non-null address with existing globals.
- In `snex_mir/snex_MirObject.cpp`, bind `FunctionData::object` alongside `function`, outside public `FunctionData::args`. In `snex_snob/SnobSourceInterface.cpp` and `SnobSignature.h`, check the physical prefix separately from the public signature.
- Replace raw `Runtime::findFunction()` results with bound pairs. Migrate scalar dispatch, expressions, scriptnode callbacks, parameter setters, CLI and direct test calls. Audit unchecked invocations in `snex_library/snex_CallbackCollection.cpp`; prefer existing object-aware helpers.
- Update lifecycle registration and `MirFunctionCollection::resolveLifecycleBody()` to match void generated constructor/destructor bodies taking both pointers. Preserve full MIR labels and concrete specialization. Bind `_instance_` as `FunctionData::object` and pass the adjusted receiver as `_this_` for default construction and destruction.

### Acceptance

- Pass JIT and SNOB suites with pre-change v10 artifacts, overloads, mixed scalars, members and native imports. Check Apple Silicon and Windows x64 at this boundary, including non-inlined calls and complex returns, before moving storage.
- Check both `Runtime::findFunction` overloads, `SnobCallableObject.cpp` callback slots, setters and cable functions, FFT and complex-test raw casts. Verify `snexCableBind*` and delivery callbacks receive the right root even where delivery and setter signatures coincide.
- `float process(float)` still exposes `float(float)`. Preserve public argument counts, type checks, typed overload resolution and callback safety.
- Retain raw MIR export rejection coverage in `snex_snob/SnobRuntimeTests.cpp:487-491`.

## M2 - Move globals into aligned instance storage

- Build the typed root layout before lowering uses. Check size and offset arithmetic. Record symbol identity, offset, logical size, target alignment and constructor-free bytes from `snex_jit/snex_jit_OperationsObjects.h`. Preserve namespaces, shadowing and distinct empty-object addresses. Do not treat `InitValuesB64` padding as alignment.
- Replace scalar and complex global emission in `snex_mir/snex_MirInstructions.cpp`. Lower references through the register manager to `_instance_ + offset`, covering scalar loads and stores, address-taking, references, value copies, spans, nested members and inlined bodies.
- For `MemoryReference` with `IsPointerMember`, materialize the base in a register even for direct globals. Keep member offsets receiver-relative and pointer loads, stores and null checks full width.
- Use the same block for `getVariablePtr()`, debugger inspection and native initialization, with a non-null base even for empty state. Rebase internal links and exclude uncertain provenance from sharing.

### Acceptance

- Pass existing tests with one instance per compilation. Check large and nonuniform initializers, padding, alignment and heaps. Preserve `getRootStorage()` borrowing checks in `testSharedRootStorage` and `testZeroRootStorage`, including compiler reset. Exercise the current MIR-specific `MemoryReference` lowering with and without inlining.
- No mutable global relies on a context-owned MIR data address. `parameter::plain` targets remain null until constructors wire final storage; A's bound target is never copied to B.

## M3 - Separate immutable programs from live collections and prove isolation

- Extract `mir::CompiledProgram` in `snex_mir/snex_MirObject.{h,cpp}`. Finish linking and code generation before publication. Freeze context, modules, generated functions, typed root index, layout, initial bytes by offset, schedule, lifecycle identities and metadata.
- Keep each `MirFunctionCollection` a `jit::FunctionCollectionBase` owning aligned state, resolved receivers, bound teardown contexts and `liveRoots`. Retain the program independently of the compiler, frontend scope and first instance.
- Retain the compiler schedule. Use `FunctionCollectionBase::NativeRoot` to identify native placement or a SNEX body. Share identity, relative offset, size, stable hooks and unbound bodies, preserving `StructType::visitLifetime()` order without rediscovering leaves or double-constructing implicit children.
- For the compilation's first instance and explicit instantiation, allocate aligned storage, restore bytes, bind lifecycle functions and run the schedule before exposing callbacks. Reuse `initialiseNativeRoots()` and `destroyNativeRoots()` in `snex_core/snex_jit_JitCompiledFunctionClass.cpp`.
- Implement failure rollback and teardown, and preserve `InitialState` replay in `snex_cli/snex_Scenarios.cpp` using the new layout. Allow explicit additional instances only for audited self-contained code.

### Acceptance

- Prove isolation before caching. Compile `int counter = 0; int increment() { return ++counter; }` once. Require identical function addresses but different objects. Expect A=1, A=2, B=1. Destroy the compiler and A; expect B=2. Reverse destruction order and repeat with a native object and independent heaps.
- Adapt `tools/snex_playground/test_files/inheritance/template_plain_parameter.h` to separate instances rather than two globals in one instance. Interleave setter and frame calls on A and B. Set 3 and 5, process zero-valued frames and expect 3 and 5. Set A to 12; B stays 5. Destroy A and the compiler, then update and process B. Reverse order and repeat with and without inlining.
- Fail midway through B in `native-root-lifetime`. Only completed B steps unwind and A remains usable.
- Extend the existing two-load generated network proof to two explicit instances of one eligible program. Check placement-local synchronous delivery for equal resource hashes, independent disconnect and surviving callbacks after peer teardown. If a binding cannot be isolated, prove rejection rather than sharing it. See [runtime connection evidence](../../proposals/snex-runtime-mir-pointers.md).

## M4 - Exclude active host receivers

- Keep active host runtime callables exclusive: prohibit shared publication and extra instances. Invalidate calls and release direct receivers before they die. Distinguish embedded host addresses from freshly bound per-placement runtime targets. Audit child project factories and their retained contexts as well as root imports.
- Audit `snex_mir/snex_MirCompilerAdapter.cpp`, `LoweringInput::getExternalObject()`, `PointerValue`, initial bytes and imports. Freeze final eligibility on `CompiledProgram` and enforce it on explicit instantiation.
- Distinguish stable native imports from unknown or instance-bound dependencies. Check stripped debug calls for remaining receiver dependencies and deny sharing when uncertain. Record exclusions for M6; do not add a lookup path here.

### Acceptance

- Check identical signatures on two hosts with distinct receivers, script recompilation, stripping and scenario forwarding.
- Prove concurrent processing keeps parameters, external data, voices and native state independent. No program shared with B may retain host A's receiver.

## M5 - Measure before reuse

- Compare Debug playground and compiler results for JIT and source-deleted SNOB, with and without inlining.
- Add focused regressions for nested calls, pointer arguments, native lifetime and rollback, FFT, peak/gain and polyphony.
- Request maintainer Windows x64 and Apple Silicon measurements of cold compilation, instantiation, teardown, executable and retained bytes, per-instance memory and block/frame throughput.
- Investigate regressions before selective optimizations.

### Acceptance

- Compare InstanceEcho renders against M0 with identical input, automation and external data, then test concurrent distinct inputs, both teardown orders and survival after compiler teardown.

## M6 - Reuse only eligible live programs

- M6 is automatic reuse, not a prerequisite for explicit instantiation. Review M3-M5 evidence and agree the consumer and lifetime boundary before implementation. Do not assume a global cache or thread-local instance selection.
- Define safe process/module-local acquisition and release without unbounded strong retention. Implement eligibility-aware lookup and publication of completed programs only.
- Key exact prepared source, referenced effective definitions, optimizations, target/compiler/library settings and import contracts, not filename or short hash.
- Independently validate each artifact, authorization, compatibility, parameters, properties, channels and callbacks even on hits. Keep artifact metadata and instance bindings separate.
- Race misses and inject compile and construction failures. Report hit/miss timings, warm instantiation cost and memory savings.

### Acceptance

- Two matching live loads compile once. Changed dependencies miss, unrelated settings hit, host callables bypass and last release reclaims the program.
- Hits skip frontend, lowering, linking and code generation. Warm loads retain independent DSP behavior.
- Reject an incompatible interface even when prepared source matches. Races and failures leave no partial entries or damage to live instances.
