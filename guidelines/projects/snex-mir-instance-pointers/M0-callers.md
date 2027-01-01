# M0 - Generated function address consumers

Static source audit at `3d1cdc7e5` on `snex-mir-instance-pointers`. Line numbers refer to this baseline.
No builds or runtime checks. Lifecycle, global storage, artifact loading and Q7 are separate investigations.
Paths below are relative to the repository root unless a section specifies a shorter prefix.

## Method and classification

Search from the repository root with ripgrep (normal ignore rules), then trace stored addresses through
copies, captures, wrappers and indirect calls. Representative searches:

```sh
rg -n 'findFunction\(|MIR_gen\(|machine_code|(\.|->)function\b' -g '*.{cpp,h,hpp,inl,mm}'
rg -n 'call(Void)?Unchecked|call(Void)?Dynamic|\.call<|\.callVoid\(' -g '*.{cpp,h,hpp,inl,mm}'
rg -n 'parameterFunctions|ParameterCall::|snexCable|bindCables|NativeRuntimeCable|callRawPtr' -g '*.{cpp,h}'
rg -n 'CallWrapper|SnexCallableObjectNode|getScriptnodeFunctions|\.object\s*=' -g '*.{cpp,h}'
rg -n 'reinterpret_cast|\(\*\)|functionPtr|externalObjects|getExternalObject' hi_snex hi_dsp_library/node_api
```

Checked unity includes and local preprocessor guards. Search hits include native registrations, interpreter
trampolines, third-party implementation and disabled examples, not just generated calls. This is a source
inventory, not proof about external consumers of public headers or emitted code outside this checkout.

- **Raw**: code address alone. Migrate producer and consumer together; a changed prototype alone is unsafe.
- **Pair**: code and opaque receiver already travel together. Verify the producer supplies the correct root
  and each copy retains it. A non-null receiver is not necessarily a MIR root.
- **Indirect**: uses a wrapper or descriptor. Preserve binding, visible argument counts and invalidation.
- **Native/other**: not a generated MIR entry. Keep its existing calling convention.

## JIT and expressions (relative to `hi_snex/`)

- **Raw to pair**: `snex_mir/snex_MirObject.cpp:625-636` obtains machine code and inserts `FunctionData`.
  `snex_mir/snex_MirObject.cpp:315-338` returns map entries or resolves an unambiguous source name.
  `snex_core/snex_jit_JitCompiledFunctionClass.cpp:278-292` exposes copies via `JitObject::operator[]`.
  Bind at publication/lookup, not only in the scriptnode path. Property queries also call code at `:43-48`.
- **Pair**: `snex_public/snex_jit_FunctionData.h:388-392,453-518` stores `object` and `function`.
  `callVoid` and `call<R>` prepend a non-null object. Plain unchecked calls cast to exactly the supplied
  parameters. The `WithObject` variants always prepend the receiver and assert it is present. Do not add a
  second root to checked dispatch. `snex_public/snex_jit_FunctionData.cpp:815-945,958-1171,1179-1191`
  routes dynamic void/value calls through these checked paths. The hidden argument is not a user argument.
- **Indirect**: `snex_public/snex_Session.cpp:542-572` captures `fToUse` by value for scalar and buffer
  dispatch. Rebinding only the original descriptor will not update this capture. The script-side index cache
  checks staleness and calls through `hi_scripting/scripting/engine/JavascriptEngineAdditionalMethods.cpp:437,473-478,507-509`.
- **Raw bypass**: `snex_library/snex_CallbackCollection.cpp:201-208,223,231,238` looks up `get` and `process`
  then invokes unchecked `double(double)`, `float(float,float)` and `void(void*,float)`. The process data
  pointer is an explicit argument, not the root. Use object-aware dispatch. The same file's callback and
  parameter discovery at `:76-100,158-162` and prepare/reset at `:144-147` are separate from this bypass.
- **Indirect**: `snex_public/snex_jit_JitCompiledNode.cpp:46,157-165,203` and
  `snex_public/snex_jit_JitCompiledNode.h:89-112,132-134` retain descriptors for external data, prepare,
  reset, block/frame, events and indexed setters. Check each copied descriptor, not just the first process slot.

## SNOB (relative to `hi_snex/snex_snob/`)

- **Raw**: `SnobSourceInterface.cpp:78-82` records generated machine addresses. `SnobRuntime.h:112-124`
  documents untyped pointers. `SnobRuntime.cpp:259-281` resolves a unique name; `:283-305` resolves a
  unique name plus nonempty ABI signature. Both return the address by MIR name. Return a bound entry from
  both paths, retaining missing/ambiguous lookup behavior and the source-level ABI checks.
- **Raw**: `SnobCallableObject.cpp:45-99,102-156,218-230` selects zero to three argument scalar thunks,
  captures a raw pointer and casts it for void and non-void results. Cable names, empty signatures and
  pointer signatures are skipped. Capture the binding by value and pass the root inside each thunk, not
  through `var::NativeFunctionArgs`. Do not increase the public arity.
- **Raw**: `SnobRuntime.h:170-171` and `SnobRuntime.cpp:337-353,363-379` cache and cast expression `get`
  and optional `process` separately. Update both caches, validity and failure clearing. Same three explicit
  signatures as JIT expressions. Scriptnode population below is a different consumer of the typed lookup.

## Scriptnode, setters and native cable round trip

- **Pair producers**: `hi_snex/snex_mir/snex_MirObject.cpp:264-268,302-308` copies object and code to
  internal cables, parameter entries and callback slots. **Raw producer**:
  `hi_snex/snex_snob/SnobCallableObject.cpp:271-309` explicitly supplies null receivers in all three paths
  (`:276`, `:291`, `:298`). Preserve signature checks and parameter index matching. Bind before publication.
- **Pair consumers**: `hi_dsp_library/node_api/helpers/NativeNodeFunctionMap.h:177-229,282-342,381-413,453-473`
  selects receiver or bare casts for prepare, events, modulation, reset, block/frame (fixed and dynamic),
  runtime-target connection, external data and setters. The connection path has its own casts at `:398-400`.
  `hi_dsp_library/node_api/nodes/OpaqueNode.cpp:61-64` inspects slot availability, not a second invocation.
- **Pair or raw setter**: `hi_dsp_library/snex_basics/snex_Callable.cpp:612,651-657,679-685` serves the
  parameter table, scalar call map and exported parameter callbacks. A wrapped callback borrows the address
  of a parameter record; a bare callback uses the code address as its opaque data. `hi_dsp_library/snex_basics/snex_Callable.h:292-306`
  casts to `void(void*,double)` or `void(double)` respectively. Keep the table stable while referenced;
  rebuild cached callbacks on instance changes. Do not confuse the wrapper's record pointer with its `obj`.
- **Generated to native to generated**: `hi_snex/snex_library/snex_ExternalObjects.cpp:743-762` emits
  `snexCableBindN(const CableBinding&)` and `snexCableValueN(double)` per placement. The value signature
  matches a setter but is not a public parameter. `hi_dsp_library/snex_basics/snex_Callable.cpp:734-761`
  groups by index, rejects bad/duplicate/incomplete pairs and calls the binder with or without its receiver,
  passing the value record by pointer. Binding occurs at `hi_snex/snex_core/snex_jit_JitCompiledFunctionClass.cpp:348`
  and `hi_snex/snex_snob/SnobCallableObject.cpp:309`.
- **Escaping pair**: `hi_dsp_library/node_api/helpers/NativeBuiltinFunctionMap.cpp:74` registers native bind.
  `hi_dsp_library/node_api/helpers/NativeBuiltinFunctionMap.h:40-74` copies the delivery record into the
  native cable and later chooses wrapped/raw delivery; destroy disconnects and clears it. The native cable
  address, binder root and retained delivery root have different roles. Supplying the binder root alone can
  make setup succeed but leave later delivery calling the wrong ABI or instance. Test two instances with the
  same placement index, distinct values, disconnect and backend switch. Existing probes:
  `hi_snex/unit_test/snex_jit_SnexComplexTests.cpp:1301-1351,1525-1554`.

## CLI, workbench and host adapters

- **Indirect**: `tools/snex_compiler/Source/Main.cpp:101` delegates to the shared CLI. In
  `hi_snex/snex_cli/snex_CommandLineRunner.cpp:1110-1136` scalar calls use the selected backend's
  `CallWrapper`; `:1236,1313,1352,1374,1390` uses the wrapped node, prepare, automation callbacks and
  process. `hi_snex/snex_cli/snex_CommandLineHelpers.cpp:755` connects runtime targets;
  `hi_snex/snex_cli/snex_ProjectProvider.cpp:70-85,100` wraps project nodes. These inherit the above fixes.
- **Raw**: `tools/snex_playground/Source/Main.cpp:257-271,300-305` reconstructs a descriptor from SNOB
  metadata, writing only `function.function` before dynamic calls. Transfer both fields. The JIT calls at
  `:588,603,625` use dynamic dispatch directly.
- **Existing member receiver**: `hi_snex/snex_components/snex_WorkbenchData.h:46-80` assigns `d.dataPointer`
  to member callback objects. `hi_snex/snex_components/snex_ExtraComponents.cpp:895` calls a setter.
  `hi_snex/snex_components/snex_JitPlayground.cpp:439-621` contains seven bare unchecked sample, channel and
  frame calls at `:473,496,515,521,538,558,576`, all under `#if 0`, not live coverage.
- Under `hi_scripting/scripting/scriptnode/snex_nodes/`, `SnexSource.cpp:795,813` explicitly assigns
  `obj.getObjectPtr()` and replays setters; `SnexSource.h:156,253` calls setters and external data.
  `SnexNode.h:180-236` uses `CALL_SNEX_VOID` and object-aware modulation/plot calls. `SnexShaper.h:93-124`
  and `SnexOscillator.cpp:101,109` use object-aware or checked calls (`:86-94` disabled tick).
  `SnexOscillator.h:82` and `SnexTimer.h:192-211` use checked calls. Do not overwrite an existing member
  receiver with a root; distinguish member entry ABI from top-level wrappers. Conditional includes:
  `hi_scripting/hi_scripting_03.cpp:65-76,142-150`, `hi_snex/hi_snex.cpp:215-234`.
- **Indirect backend hosts**: `hi_scripting/scripting/scriptnode/api/DspNetwork.cpp:2111,2178-2186` and
  `hi_scripting/scripting/scriptnode/node_library/BackendHostFactory.cpp:349` derive from the callable node.
  Verify cached pairs are replaced when selecting a different backend, even if code addresses compare equal.

## Tests that must migrate (relative to `hi_snex/`)

| File and lines | Classification and risk |
| --- | --- |
| `snex_snob/SnobRuntimeTests.cpp:83,92,131,144,155,219-220,275,309,347,395,408,480` | Raw int/float calls, multiple runtimes and retained address comparisons. Compare binding identity separately from code reuse. |
| `snex_snob/SnobParityTests.cpp:116,130,194-195,384,387,399` | Raw `int(int)` calls across runtimes and debug modes. |
| `snex_snob/IndexSourceParityTests.cpp:131-158,175` | Raw JIT and SNOB addresses in one loop. Scalar and explicit output-frame calls differ. Preserve output storage and argument order; identify backend independently of address. |
| `unit_test/snex_jit_SnexFFTTest.cpp:839-854,976-977,1003` | Raw prepare, retained render/level, external data, seek, init and check including fresh lookup. Bind cached functions too. |
| `unit_test/snex_jit_SnexComplexTests.cpp:3625,3629,3864-3869,4178,4200-4206,4222-4226,4284-4288` | Raw pointer arguments, float/double no-arg casts, JIT `last` pointer return, SNOB missing lookup and independent runtime probes. |

Checked descriptor examples, not independent cast sites: `unit_test/snex_jit_UnitTestCase.h:237`,
`unit_test/snex_jit_UnitTestCase.cpp:545`, `unit_test/snex_jit_UnitTests.cpp:293`,
`unit_test/snex_jit_SnexBasicTests.cpp:1504`, `unit_test/snex_jit_SnexComplexTests.h:334`,
`unit_test/snex_jit_SnexComplexTests.cpp:201`, `unit_test/snex_jit_SnexFFTTest.cpp:90`,
`unit_test/snex_jit_NativeRootLifetimeTest.cpp:163` and `unit_test/snex_GraphFoundationTests.cpp:1018`.

## Boundaries that must not receive a blanket ABI change

- **Native imports**: `hi_snex/snex_public/snex_jit_GlobalScope.cpp:56,115` associates a host callback
  receiver and native pointer. `hi_snex/snex_core/snex_jit_FunctionClass.cpp:284-285` copies both.
  `hi_snex/snex_mir/snex_MirCompilerAdapter.cpp:149` records external objects;
  `hi_snex/snex_mir/snex_MirInstructions.cpp:113,1405-1408` checks receiver presence and resolves by
  signature. `hi_snex/snex_mir/snex_MirObject.cpp:569` imports native code. These point out of generated
  code. The callable receiver is not the generated root. `hi_dsp_library/snex_basics/snex_Callable.h:126,195`
  invokes the host callback via a native trampoline.
- **Native node registry**: `hi_dsp_library/node_api/helpers/NativeNodeFunctionMap.h:59` is a different
  `findFunction`; `hi_snex/snex_library/snex_jit_NodeLibrary.cpp:166,229,241,252` imports native methods,
  setters and hooks. `hi_snex/unit_test/snex_jit_SnexComplexTests.cpp:6071-6072,6144,6221-6241` checks
  native pointer identity. Do not convert these registry entries to generated bindings.
- **Interpreter**: `hi_snex/snex_interpreter/snex_InterpreterFunction.cpp:161-165` installs trampolines;
  `hi_snex/snex_interpreter/snex_InterpreterExpressions.cpp:310,315,354,359,535,545` includes unchecked
  zero-argument dispatch and a dynamic cast. `hi_snex/snex_interpreter/snex_Engine.cpp:789-817` fills the
  shared cable, setter and slot tables with interpreter pairs. Do not assume every pair targets MIR.
- **Exported C++**: `hi_dsp_library/snex_basics/snex_Callable.h:649-662,677-712` uses native adapter
  receivers and scoped wrappers; `hi_snex/snex_cpp_builder/snex_jit_SnexSessionExporter.cpp:247` emits
  parameter records. Preserve the adapter contract when changing shared dispatch. Generated lifecycle
  calls separately save code and context at `hi_snex/snex_core/snex_jit_JitCompiledFunctionClass.cpp:129-158`.
