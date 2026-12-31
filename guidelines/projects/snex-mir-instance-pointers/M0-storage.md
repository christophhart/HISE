# M0 - Storage, receivers and lifetime before instance pointers

Source audit at `3d1cdc7e5`. Paths are relative to `hi_snex/` unless marked otherwise.
No builds or test runs here. Test results below are source expectations, not observed passes.
Raw entry-point callers are covered separately.

**One MIR collection owns both executable code and linked mutable storage.** The dual interpreter aliases
that storage. Q7 reuses the same addresses at different times. Neither gives two independently live roots
for the same machine code.

## Where addresses and initial values enter MIR

- Scalar: outside a function, assignment exports the raw destination, emits a labelled MIR data directive
  typed from that destination with child 0 as its initializer, and registers the layout. Symbol lowering
  reuses global operands (`snex_mir/snex_MirInstructions.cpp:306-325,487-506`). This is not a store
  relative to an incoming instance.
- Complex: `ComplexTypeDefinition::toValueTree` records IDs, type and logical `NumBytes`. With initializers
  it rounds the nonzero size up to 8, zeroes the buffer, calls `initialise` with `callConstructor=false`,
  ignores its result, and saves both textual `InitValues` and `InitValuesB64`
  (`snex_jit/snex_jit_OperationsObjects.h:226-265`). The global non-reference branch does not execute
  child expressions. For each ID it decodes the bytes and emits labelled then anonymous `i64` data, or,
  for at least 100 identical elements of known size, `repeat` plus trailing `i8` padding
  (`snex_mir/snex_MirInstructions.cpp:818-850,852-930`). Padding is not alignment or logical size.
- Do not interpret every pointer-shaped initializer token as an address. The adapter skips pointer into
  pointer entries in the textual list and uses a pointer-valued token for a non-pointer destination as an
  expression index. The local path can load child expressions or immediates or use the byte image
  (`snex_mir/snex_MirCompilerAdapter.cpp:100-119`, `snex_mir/snex_MirInstructions.cpp:933-998`).
  This filtering does not sanitize global bytes.
- Actual pointer literals have a separate path: `PointerValue` stores `getDataPointer()` as `int64`,
  `Immediate` converts back through `intptr_t` and registers a pointer value, and `immediateOperand`
  prints the address as a signed integer (`snex_jit/snex_jit_OperationsSymbols.h:147-154`,
  `snex_mir/snex_MirInstructions.cpp:330-345`, `snex_mir/snex_MirState.cpp:158-169`). In contrast,
  `IsPointerMember` stores an address and computes a memory operand from a register base and offset
  (`snex_mir/snex_MirInstructions.cpp:472-478,1828-1845`). Preserve pointer width and indirection.
- After link, named non-dot MIR data items supply `f->addr` and a physical extent including subsequent
  anonymous data, BSS and reference items. `dataIds` uses an integer placeholder, not the actual layout
  (`snex_mir/snex_MirObject.cpp:565-592`, `snex_mir/snex_MirDescriptors.h:254-272`). `getVariablePtr`,
  `getRootStorage` and layout inspection use the same address map; borrowing also needs matching
  `globalData` type metadata (`snex_mir/snex_MirObject.cpp:118-139,161-188,367,502`). Do not derive a
  typed layout from `dataIds`, copy physical padding over the next slot, or assume leaf identifier lookup
  preserves namespace identity. Preserve distinct addresses for empty objects.

## Host receiver provenance

`JitCallableObject` can bind `this` (`snex_core/snex_jit_JitCallableObject.h:66`). In particular,
`GlobalScope::RuntimeCallableFunctionClass` allocates an Item, copies the callback, points `fData.object`
at the Item's callback field, and registers copies of that FunctionData
(`snex_public/snex_jit_GlobalScope.cpp:38-100`). This address belongs to the callable class, not to DSP
storage or the MIR context.

1. `snex_core/snex_jit_FunctionClass.cpp:280-285` copies the object separately from the native function
   into `StaticFunctionPointer`. `snex_mir/snex_MirCompilerAdapter.cpp:139-150` maps signature to object;
   `snex_mir/snex_MirDescriptors.cpp:220-226` looks it up.
2. Prototype emission checks for an object. Non-member calls try full then plain signature and emit a
   `mov` of the non-null pointer immediate before explicit arguments
   (`snex_mir/snex_MirInstructions.cpp:109-120,1403-1420`). This is separate from linking function labels,
   heap helpers and PolyHandler imports (`snex_mir/snex_MirObject.cpp:565-571`). A stable thunk address
   does not imply a stable receiver. Rebinding only a public entry point cannot change that `mov`.
3. Session finalization registers classes before compilation; clear drops dispatch, executor and compiled
   objects before deregistration (`snex_public/snex_Session.cpp:85-154`). SNOB keeps callbacks, scope,
   classes and object together, checks requirements, synthesizes parser stubs for producer-stripped debug
   calls, and installs classes before local compilation (`snex_snob/SnobRuntime.cpp:44-47,186-234`).
   Do not outlive these owners or assume a debug flag proves no receiver survived lowering.

Sharing risk: classify emitted addresses, imports and embedded initial bytes, including dependencies of
child factories. Exclude active host receivers and unknown provenance. Distinguish null defaults and
links wired to final placement from process addresses. For example `parameter::plain` starts with a null
`target` (`snex_library/snex_jit_ParameterTypeLibrary.cpp:96,119`); copying a connected live target would
send another instance's changes to the first one.

## From compiler schedule to final-address teardown

1. The compiler enables deferral (`snex_public/snex_jit_JitCompiler.cpp:268,405`). Class compilation clears
   `nativeRoots` and passes the optional array to `callRootConstructors`
   (`snex_core/snex_jit_ClassScope.cpp:79,139-140`). In symbol order, initialized complex non-reference
   roots are scheduled; adding steps skips frontend construction. Otherwise the fallback can resolve
   member pointers, symbols and dot expressions against frontend table addresses, then initialize with
   constructors enabled and track constructed entries (`snex_core/snex_jit_BaseScope.cpp:401-502`).
   Those possible pointer sources are not evidence of relocatable bytes.
2. `scheduleRootLifetime` (`snex_core/snex_jit_BaseScope.cpp:359-399`) uses `StructType::visitLifetime`
   (`snex_core/snex_jit_ComplexTypeLibrary.cpp:887-930`). Storage owners and externally sized structs
   are opaque leaves. Otherwise visit bases once, skip flattened duplicates, descend non-reference complex
   members including padding, then append the explicit enclosing body. Eligible span elements run in index
   order at element stride. Do not rediscover children when replaying the schedule.
3. Each `NativeRoot` has root ID, relative offset and size. Native leaves require default construction,
   placement and destruction hooks. Body steps keep concrete receiver spelling and optional lexical
   constructor/destructor IDs (`snex_public/snex_jit_FunctionData.h:575-586`). MIR registers generated void
   functions taking only `_this_` under the full name, not the shortened ordinary lookup key.
   `resolveLifecycleBody` rebuilds the void label with the concrete receiver and returns the function
   without an object (`snex_mir/snex_MirObject.cpp:87-97,595-636`). Adding a root prefix changes both
   registration and dispatch: bind the instance separately from adjusted `_this_` and keep specialization.
4. After backend creation (`snex_public/snex_jit_JitCompiler.cpp:285,325,440-441`),
   `initialiseNativeRoots` checks storage, offset and remaining size before computing the address.
   Native placement must succeed before recording its hook. For bodies, resolve teardown first, reject
   missing functions, then call the optional constructor with the adjusted address. Only completed steps
   enter `liveRoots`, including constructor-only markers. Store the destructor function AND object context
   (`snex_core/snex_jit_JitCompiledFunctionClass.cpp:100-132`).
5. String and other exceptions unwind completed steps only. Teardown pops in reverse, skips null hooks,
   restores FunctionData context, calls with the recorded address and catches each failure independently
   (`snex_core/snex_jit_JitCompiledFunctionClass.cpp:134-166`). A partially failed placement must clean up
   its own unfinished work. MIR destroys roots before `MIR_finish`; the base asserts an empty list
   (`snex_mir/snex_MirObject.cpp:225-229`, `snex_public/snex_jit_FunctionData.h:569-574`). A shared
   schedule cannot own these bound contexts, addresses or rollback lists.

## Interpreter ownership

Standalone scopes allocate zeroed aligned memory with overflow checking. Only a root can borrow; each
symbol must have a non-null address, sufficient extent, exact type spelling and required alignment
(`snex_interpreter/snex_InterpreterScope.cpp:122-168`). Standalone compilation runs the schedule on the
engine, without the MIR snapshot argument. Engine resolves bodies via class definitions with the receiver
filter and uses interpreter function context (`snex_interpreter/snex_Engine.cpp:700-709,850-860`,
`snex_interpreter/snex_InterpreterFunction.cpp:160`, `snex_public/snex_jit_JitCompiler.cpp:280-285`).

Dual compilation initializes MIR first. Engine retains the owning collection, finalizes borrowed references,
skips duplicate root initialization and destroys its own live steps on teardown
(`snex_public/snex_jit_JitCompiler.cpp:440-460`, `snex_interpreter/snex_Engine.h:186`,
`snex_interpreter/snex_Engine.cpp:105,154,219-228`). Retain the specific instance, not just its code.
See `unit_test/snex_jit_SnexComplexTests.cpp:5514-5567,5568-5610` for shared and zero-root coverage.

## Q7 - Sequential scenarios, not simultaneous instances

- `snex_cli/snex_Scenarios.cpp:4-59` keeps stable forwarding signatures. Each scenario refreshes `active`
  from metadata. Reuse requires matching count, ordered callable equality, debug and realtime flags.
  The installed lambda captures bindings and index and forwards to the current callback. It does not
  patch generated addresses. Session and SNOB take a one-shot capture target
  (`snex_public/snex_Session.cpp:288`, `snex_snob/SnobRuntime.cpp:163,230`).
- `InitialState` retains the collection, copied steps and address/image pairs
  (`snex_public/snex_jit_FunctionData.h:588-602`). Before first placement it rejects an already-bound
  snapshot and missing or zero-sized storage, then copies every enumerated global. `endInstance` unwinds;
  `beginInstance` requires a program and empty `liveRoots`, copies bytes back to the original addresses,
  then reruns the schedule (`snex_core/snex_jit_JitCompiledFunctionClass.cpp:63-100`). The guard is not a
  lock or even an activity flag for a program with no lifetime steps. It cannot establish isolation.
- `ScopedInstance` ends MIR roots or drops the native compiler/session before clearing active callbacks,
  while metadata still exists. The next native run creates a fresh adapter with its own DSP state. The
  snapshot member dies before the compiler, which dies before the callback lists. Compilation failure
  stops the loop (`snex_cli/snex_Scenarios.cpp:7-13,61-104,135-141`). Keep teardown callbacks valid even
  on errors. Native binding reset and nested dispatch are separate evidence
  (`unit_test/snex_jit_SnexComplexTests.cpp:90-142`), not concurrent MIR reuse.

## Pre-change checks to retain

- `native-root-lifetime`, `unit_test/snex_jit_NativeRootLifetimeTest.cpp:81-126,139-175,214-238`:
  ordered construction and reverse destruction (`+1+22-1-`), failed construction (`+1+1-`), dual replay,
  and four attempted owners with only three destroyed on late failure and no leaked payloads.
- Repository `tools/snex_playground/test_files/inheritance/template_root_constructor.h:6-7,13-37`:
  input 12 expects 66; base adds N before derived doubles, with specialized roots and a local.
- Repository `tools/snex_playground/test_files/inheritance/template_plain_parameter.h:6-7,17-42`:
  input 12 expects 32 (3 + 12 + 5 + 12); constructor connects each target, unbound call is harmless.
  These are two globals in one compilation. Neither this nor Q7 tests two live instances of one program,
  peer survival after teardown, or rollback confined to a failing second instance.
