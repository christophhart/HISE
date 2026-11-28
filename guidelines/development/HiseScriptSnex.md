# HiseScript and SNEX interop - working spec

Status: design discussion; the initial plain-struct layout fixtures and SNEX playground suite pass with static checks enabled. This is not an implemented API. The supported FFI types and HiseScript syntax still need to be finalized.

## Goal and backend selection

```javascript
const var snexObj = Engine.createSnexObject("test.h");
var buffer = Buffer.create(44100);
snexObj.process(buffer);
```

The HiseScript surface must not expose which backend executes the call. Filenames are fixed; dynamically computed filenames are not supported.

In the HISE IDE, resolve `test.h` under the project's script files and obtain the cached `ExternalScriptFile` from `MainController`. Its shared `CodeDocument` is the source edited by `SnexSessionEditor`, just as `PopupIncludeEditor` edits HiseScript files. A source provider holds an `ExternalScriptFile::Ptr` and exposes its URI and document content to each callable's own `SnexSession`. Multiple callable instances may share the file and document but must not share runtime or debugger state. Exported plugins use the generated filename factory instead; they do not construct an `ExternalScriptFile` or a `SnexSession` for this call.

- HISE uses the JIT in normal operation and the interpreter when stepping through SNEX code.
- Exported plugins use compiled C++ without shipping the SNEX compiler, JIT, or interpreter.
- Each created object owns independent SNEX class state. Methods are resolved once, not repeatedly on the audio path. Buffer views and complex reference arguments must remain valid for the duration of a call.

## Future cross-language debugging

`UriBreakpoint::Owner` already supports an optional parent-child relationship and ancestor lookup. A hosted `SnexSession` can use its parent `JavascriptProcessor` to associate the two debuggers. This relationship identifies possible call boundaries, but it does not describe which child is executing in a particular invocation. Cross-language stepping and callstacks are future features, not consequences of setting the parent link.

At a HiseScript-to-SNEX call boundary, record a per-execution chain of active frames with each owner, executor, and callsite. Pop the child frame on normal or exceptional return. When stepping, transfer StepInto only to the child invocation actually entered; keep StepOver targeted at the caller frame and direct StepOut to its caller. Explicit breakpoints in either language may still interrupt execution. Resume wakes the active sleeper rather than broadcasting an action through the owner tree. Build a combined callstack from active frames, using an explicit continuation or async-callstack link for asynchronous calls rather than treating them as synchronous child frames. This design does not require recursive SNEX interpreter calls.

## SNEX class convention and C++ export

Follow the existing `snex_nodes` pattern: a SNEX file defines a class (optionally templated on a voice count). Development builds add hidden instance and forwarding functions for JIT/interpreter calls. Export takes the class definition from `/Scripts`, converts SNEX-only syntax with `SnexCppConverter`, writes the C++ result to `AdditionalSourceCode`, and generates bindings and a filename-to-constructor factory. The hidden forwarding functions are not copied as source for the C++ class.

The exported `FrontendSnexFactory` returns a lightweight `SnexCallable`, not a literal `JitObject`. The frontend implementation owns the compiled class and calls typed thunks. A backend adapter implements the same callable interface using `JitObject` and `FunctionData`. The HiseScript wrapper handles method lookup, argument validation, and marshalling. The frontend does not require `HISE_INCLUDE_SNEX`, `FunctionData`, or `TypeInfo`; the runtime contract can use types already available in `hi_dsp_library/snex_basics`, including `snex::Types::ID` and `VariableStorage`. `dyn<float>` / `snex::block` is exposed as `Types::ID::Block`; the backend's `FunctionData` invocation still needs a pointer to the temporary view. A parallel FFI type enum is unnecessary.

## HiseScript named types and reference arguments

The proposed TypeScript-shaped declaration is:

```javascript
type MyObj = {
    value: int;
    data: float[3];
    dv: double;
};

reg x: MyObj = { value: 12, data: [1, 2, 3], dv: 2.0 };
snexObj.doSomething(x);
```

`float[3]` is a HiseScript extension for fixed-size storage. `type` must remain a contextual identifier: `reg type = 90; type = 10;` keeps its meaning, while `type MyObj = ...` starts a declaration. The proposed `reg x: MyObj` syntax differs from the current `reg:Type x` syntax and requires parser work.

Extend `VarTypeChecker::WrappedType` to retain a reference-counted named type definition. A dynamic type builder and factory register the schema and create typed values. The existing shadow parser and diagnostic type propagation should check SNEX method arguments at compile/diagnose time. Check a declared HiseScript schema against the SNEX class definition rather than allowing them to drift. Keep runtime type checks at the call boundary as well.

A typed value can offer FixLayout-style HiseScript field access, but the current packed `FixLayoutObject` is not suitable as raw C++ struct storage: it does not support `double` or C++ field alignment. The new factory must allocate and initialize native storage, expose mutable fields, and pass the object by reference. Whether a short array initializer overrides the remaining declared defaults or is rejected is undecided.

## Native memory layout parity

Only supported plain data structs cross the FFI boundary. Inheritance, pointer-owning fields, and unsupported complex members need not be part of the initial contract. Executor classes may use other features internally. For a transferred data struct, SNEX's finalized layout must match the target C++ ABI, including `sizeof`, `alignof`, member offsets, member sizes, and nested span element strides.

`snex::cppgen::StaticAssertBuilder` in `hi_snex/snex_cpp_builder/` takes a finalized `ComplexType*` and emits C++ assertions using `getActualTypeString()`. Export compiles the converted C++ class definition together with these assertions. Expected values come from SNEX metadata at export time, not from the C++ type being checked. The plugin does not need a runtime `ComplexType` instance. Reject unsupported or non-standard-layout transferable types rather than passing incompatible storage.

The parity work includes `SpanType`'s C++ alignment and padded size, `StructType`'s maximum alignment, member padding and tail padding, and aligned allocation. Changes must preserve interpreter and JIT behavior. The playground's `static_includes` fixtures verify the current plain-struct subset: disable `SNEX_STATIC_CHECKS` to build and run the unit tests that regenerate them, then enable it to compile the emitted assertions against C++. Keep passing control fixtures as well as spans, nested structs, mixed scalar types, and alignment-sensitive field order. The fixtures also check existing external types (`sfloat`, `PrepareSpecs`, `ExternalData`) and structs containing them; this verifies internal layout compatibility, not that pointer-bearing external types are transferable FFI data.

C++ `bool` occupies one byte in the current MSVC build while SNEX stores it as a four-byte integer. `SnexCppConverter` in `hi_snex/snex_cpp_builder/` converts the complete `bool` keyword to `int` in copied SNEX source; it does not rewrite identifier substrings, comments, or quoted text. Generated assertions check the converted C++ source. Future conversions, such as handling SNEX-only `Console` calls, require separate rules. Do not silently rewrite unrelated syntax: for example, `span<int, 3> x = 90` is accepted inside a SNEX struct but does not initialize the member correctly; `x = {90}` works in SNEX and C++.

## Deferred backend and network-JIT cleanup

The original Scriptnode network-JIT path compiled C++ generated by `ValueTreeBuilder` back into SNEX so DSP networks could run through the HISE JIT. Compiling networks to C++ DLLs supersedes the need for a performant JIT network executor. This cleanup is separate from the layout-parity work:

- Remove the AsmJit backend and all supporting classes, code-generation paths, build integration, and backend-selection switches. MIR remains the JIT backend; the interpreter remains available for debugging. Confirm that no maintained project still selects AsmJit before deleting it.
- Remove the SNEX `ComplexTypeLibrary` and template-library builders used specifically to compile Scriptnode DSP networks through the JIT. This includes the `wrap`, `container`, and `parameter` builders, their registrations, callback adapters such as `WrapBuilder::ExternalFunctionMapData`, and infrastructure used only by that network-JIT path.
- Retain shared types and functionality required by ordinary SNEX class compilation, HiseScript interop, and the C++ DLL export path. Audit references before removal and verify those remaining paths afterward. Do not preserve the obsolete network-JIT executor solely to support old generated `ValueTreeBuilder` output.
