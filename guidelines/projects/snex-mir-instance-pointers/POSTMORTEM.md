# Retrospectives - snex-mir-instance-pointers

## 2026-12-31 - Completed

### Closure and outcome

The North Star was met for eligible live programs. Multiple SNOB instances can now execute the same compiled functions with independent state. Automatic loading avoids recompilation while a matching program remains live; explicit instantiation also avoids artifact processing. Neither mechanism is a persistent cache.

The maintainer accepted M0-M6, including the public InstanceEcho baseline and M6 without an additional Windows run. This project implemented production A under delegation from `snex`. The parent project's unchecked proxy rows do not override that acceptance or establish downstream acceptance. (`PLAN.md`; `HISTORY.md`, M0-M6; `snex/FUTURE.md`.)

### Minimal usage

Verified fixture excerpt: `hi_snex/snex_snob/SnobRuntimeTests.cpp:85-105`, case `Source export, load, and execution`. Use the existing SNOB test harness off the audio thread. Omitted setup: `makeArtifact` exports `int test(int x) { return x * 2 + 1; }` through MIR with channel capacity 2. The first `Runtime runtime` has successfully loaded `artifact` without reuse and obtained `auto function = runtime.findFunction("test");`. Harness registration is omitted.

```cpp
expect(function != nullptr);
if (function != nullptr)
    expectEquals(function.call<int>(12), 25);

Runtime secondRuntime;
result = secondRuntime.load(artifact, 2);
expect(result.wasOk(), result.getErrorMessage());
auto secondFunction = secondRuntime.findFunction("test");

expect(secondRuntime.didReuseProgram());
expect(secondFunction != nullptr);
expect(secondFunction.function == function.function);
expect(secondFunction.object != function.object);
runtime.clear();
if (secondFunction != nullptr)
    expectEquals(secondFunction.call<int>(9), 19);
secondRuntime.clear();
result = secondRuntime.load(artifact, 2);
expect(result.wasOk(), result.getErrorMessage());
expect(!secondRuntime.didReuseProgram());
```

Expected: identical code addresses, distinct roots, a result of 19 from the surviving instance, and a fresh compilation after both owners release the program.

### Architecture and compatibility

Generated calls forward `_instance_` separately from the member receiver `_this_`. The immutable `CompiledProgram` owns executable code, layout, initial bytes and the lifetime schedule. Each `MirFunctionCollection` constructs aligned storage and binds its own receivers. Failed construction unwinds completed steps in reverse; live roots are destroyed before their code is released. Copying a handle is not construction. (`hi_snex/snex_mir/snex_MirInstructions.cpp:167-170,315,1274`; `snex_MirState.cpp:290-295`; `snex_MirObject.cpp`, `CompiledProgram` and `instantiateProgram`; `hi_snex/snex_core/snex_jit_JitCompiledFunctionClass.cpp`, `initialiseNativeRoots` and `destroyNativeRoots`.)

Public SNEX signatures and prepared-source SNOB v10 transport survived the change. Raw C++ invocation did not: both `findFunction` overloads return a borrowed object/function pair, and `BoundFunction::call` supplies the hidden argument. This distinction matters to callers migrating raw casts. The generated prefix is not a new public ABI guarantee. (`hi_snex/snex_snob/SnobArtifact.h:52-54,94-106`; `SnobRuntime.h`, `BoundFunction`; `SnobSourceInterface.cpp`, `describeSource`; `SnobRuntimeTests.cpp:213-232`.)

M6 added default automatic acquisition through a weak module-local registry with per-key publication locking. Exact compilation inputs distinguish programs; hits still validate the artifact and construct fresh state. The target and compiler environment are local to the module, not a portable cache identity. Providers, project dependencies, callback declarations, dumps and sequential capture bypass lookup. Explicit instantiation can qualify after debug calls are stripped if no receiver dependency survives. (`hi_snex/snex_snob/SnobRuntime.cpp:40-83,227-381`; `SnobRuntime.h:184`; `hi_snex/snex_mir/snex_MirObject.cpp:580-599,627-690`.)

### Proposal disposition and isolation

The runtime connection proposal was adopted into established `SPEC.md` requirements. `snex-runtime-targets` M3/M7/M8 supplied placement and switching invariants; this project's M3/M4 added evidence for shared execution. Placement-local binding before synchronous delivery, valid bindings through disconnect and fail-closed replacement remain essential. Shared code is not synchronization: callers must still prevent teardown racing callbacks. (`guidelines/proposals/snex-runtime-mir-pointers.md`; `HISTORY.md`, M3-M4; `hi_snex/unit_test/snex_jit_SnexComplexTests.cpp:1529-1559,6485-6590`; `hi_snex/snex_library/snex_ExternalObjects.cpp`, `appendCableBindings`.)

The separate proposed-requirements block in `SPEC.md` still lacks an explicit disposition as standing policy. The implementation and milestone sign-off establish observed behavior, not independent approval of every proposed convention as a permanent requirement.

### Implementation obstacles and lessons

- O0 alone did not expose forwarding failures because MIR could still inline calls. Exceeding its 200-instruction limit exposed incorrect hidden-argument indexing after complex return operands. Test the physical call boundary, not just source-level signatures. (`HISTORY.md`, M0-M1; `tools/snex_compiler/test_mir_forwarding.py:52-55`.)
- Correct layout offsets were insufficient: constructor scheduling and initial-state capture still used leaf identifiers. Qualified identities and unique non-null storage even for empty roots were needed for correct construction and interpreter borrowing. (`HISTORY.md`, M2.)
- Registration alone was an unreliable eligibility test because debug stripping could remove calls. Auditing surviving imports and emitted pointers avoided rejecting otherwise eligible explicit instances. Automatic acquisition deliberately remains more conservative. (`HISTORY.md`, M4; `hi_snex/snex_mir/snex_MirObject.cpp:627-690`; `hi_snex/snex_snob/SnobRuntime.cpp:251-381`.)
- Public InstanceEcho replaced private StretchPlayer by agreement. Its sample oracle exposed a pre-existing 37/53 delay discrepancy. Equal lengths with distinct levels preserved a usable baseline but did not resolve that discrepancy. (`HISTORY.md`, M0; `tools/snex_compiler/graph_tests/handwritten/InstanceEcho.snex:31-32`.)

### HISE and verification tooling friction

Playground backend overrides selected the interpreter in explicit sibling tests. Selecting MIR explicitly restored the intended coverage without adding interpreter instantiation. Separately, Windows CDB exceeded 15 minutes; the documented `--no-cdb` route completed the suite. Neither issue established an implementation regression. (`HISTORY.md`, M1 and M3.)

### Measurement and verification limits

Apple Silicon M6 InstanceEcho measurements across six balanced mode orders showed 13.44645 ms per additional independent load, 0.933625 ms per automatic hit and 0.0162705 ms per explicit sibling. The meaningful automatic-load speedup was **14.40x**. The 826.43x explicit ratio excludes artifact processing. At 16 instances, automatic reuse reduced measured RSS from 33,210,368 to 16,007,168 bytes (51.8%); explicit siblings used 12,746,752 bytes. RSS is not a direct measure of object storage. (`M5-verification.md`; `M6-verification.md`.)

Recorded M6 results include 1285 playground passes, three forwarding checks, four exact M0 replays, 29 focused CLI passes and one Python-version skip. Tests cover synchronized acquisition, last-owner release, input changes, failure preservation, concurrent siblings and native rollback. These results were not independently rerun. (`M6-verification.md`; `hi_snex/snex_snob/SnobRuntimeTests.cpp`; `hi_snex/unit_test/snex_jit_NativeRootLifetimeTest.cpp:209,235-296`; `hi_snex/unit_test/snex_jit_SnexComplexTests.cpp:6485-6590`.)

Windows x64 M5 correctness and explicit construction were accepted. [Post-sign-off Windows M6 verification](M6-verification.md) confirmed 13.58x faster validated automatic hits and 50.7% lower RSS at 16 instances. Same-host historical Windows M0 Release cold-load parity remains unmeasured. M5 mode-order variation does not establish a regression. Platform-specific M0 render hashes preserved a pre-existing one-LSB difference without relaxing tolerances. No plugin-startup result, full HISE build or universal binary compatibility certification follows from this evidence. (`HISTORY.md`, M1, M5-M6; `M5-verification.md`; `M6-verification.md`.)

### Knowledge transfer and remaining boundaries

`snex-runtime-targets` already transferred the connection constraints into this project's `SPEC.md`; `snex` R separately consumed M8. This project's ownership and reuse guidance is already in `guidelines/snex/runtime.md:59-114`. Neither handover establishes receipt of M3-M6 results by the downstream projects.

The remaining handover is from `snex-mir-instance-pointers` to `guidelines/projects/snex/HISTORY.md` and `guidelines/projects/snex-snob-project-integration/HISTORY.md`: record isolation evidence, eligibility exclusions, validated hit costs and measurement limits when received. Receipt is not confirmed. (`FUTURE.md`; `snex/HISTORY.md`, R; `snex-runtime-targets/FUTURE.md`.)

Backend acceptance, replacement, distribution trust and frontend work remain with `snex-snob-project-integration` B/C/D. Q7 remains open; compatibility validation is neither authoring-context replay nor authentication. Bridge-lifetime verification belongs to `snex-hisescript-interop`. Longer retention and disk storage remain deferred, not approved by the availability of measurements. (`snex-snob-project-integration/FUTURE.md`; `hi_snex/snex_snob/SnobRuntime.cpp`, `load`; `hi_snex/snex_public/snex_jit_JitCompiler.h:195`.)

### Possible follow-ups

- Isolate the unresolved 37/53 EchoLine specialization discrepancy against the independent sample oracle, retaining the accepted equal-length InstanceEcho baseline.
- Transfer the M3-M6 isolation and measurement evidence from snex-mir-instance-pointers to the snex and snex-snob-project-integration HISTORY.md records, distinguishing explicit construction from validated automatic hits.
- Record the owner's disposition of the remaining SPEC.md proposed requirements separately from milestone sign-off, distinguishing implementation details from standing compatibility guarantees.
- If a historical Windows cold-load parity claim becomes necessary, compare M0 and M6 Release builds on the same host with balanced mode ordering; the saved M0 Debug executable is unsuitable.
