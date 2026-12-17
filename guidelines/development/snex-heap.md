# SNEX heap storage and realtime safety

## Contract

`heap<T>` is explicitly sized, persistent, owning DSP storage. No automatic growth or ownership copies. Allocate or release with `setSize()` during `prepare()` or `setExternalData()`. A same-size call preserves contents and views. Changing size discards contents, zeroes the new storage and invalidates borrowed views. Zero releases storage. Reject negative sizes and overflow without damaging the existing allocation. Never allocate implicitly during access or content copies.

Realtime safety is a transitive function property, not a naming convention. Only `JitObject::initialiseScriptnodeFunctions()` enforces it. A nested `process()` called by offline setup may allocate; the same path from a bound audio callback must fail. Calls to `prepare()` from an audio callback do not grant permission. Consumers bypassing this guard are responsible for their own execution context. The host must run allocation-permitted callbacks in a suitable context. This is not a proof of safety for unannotated native code.

## Implementation sequence

- H1 (audit complete): function descriptors are copied; `StructType::getFunctionClass()` creates snapshots. Pre-symbol simplification can discard calls. Native root discovery currently recognises opaque structs. MIR has textual `dyn` checks in addition to C++ type checks.
- H2a: share reference-counted safety metadata across `FunctionData` copies. Explicitly mark unsafe native functions. Propagate via weak reverse dependencies at resolved calls before inlining, in either discovery order. Keep overloads, concrete template instances and recompilations independent. No central registry or execution-time check.
- H2b: retain a diagnostic witness to the first unsafe operation. Test unoptimised and optimised paths including helpers, generated calls, inlining and early constant branch elimination. Preserve existing template selection semantics. Establish safety results before H3 without rejecting a function for being unsafe.
- H3: carry resolved callback safety through interpreter and MIR binding without changing the invocation ABI. Reject unsafe slots except prepare and setExternalData, including every parameter variant, at the JitObject guard before publishing callbacks. Test both successful compilation and binding failure with call chains.
- H4a: share checked native allocation logic with `Types::heap<T>` in `snex_ArrayTypes.h`. Support compiler-provided element strides without confusing bytes and element counts. Verify descriptor layout, alignment, failure handling and existing native compatibility.
- H4b: register `heap<T>` using an immutable owned mode of `DynType`. Distinguish identity, template metadata, available methods and lifetime from borrowed `dyn<T>` without introducing a third array category.
- H4c: extend native root discovery, construction, teardown and opaque copy checks to owners in nested structs. Reject local owning definitions (also inferred and indirect) with a diagnostic explaining realtime deallocation at scope exit. Allow references. Check mixed roots with nonzero neighbouring defaults and partial construction failure.
- H5a (complete): expose setSize and makeCopyOf (both always unsafe), size, isEmpty and indexing. Support explicit matching borrowed sources and offset aliases for cloning.
- H5b (complete): iteration, empty and offset views, VectorMath through explicit borrowed blocks and non-resizing copies. No implicit mutable descriptor conversion.
- H6 (complete): recursive `canBeHeapElement()` validates numerical structs and fixed spans, including member defaults, finalised stride and alignment. Rejections include the offending member path.
- H7a-H7b (complete): portable native storage placement, imports and parity with C++, interpreter and MIR JIT.
- H7c: Debug lifetime, failure and profiling smoke checks passed. Release portable and profiling checks passed on the maintainer-built Windows playground. Portable consumers outside the JitObject guard retain their own policy.

## Native storage (H4a)

`snex_ArrayTypes.h` provides `Types::HeapStorage` for the compiler's type-erased owner. Native `heap<T>` retains its typed descriptor and API. Both call the same checked allocation helper. An actual resize temporarily needs space for both blocks so the old one survives failure. The runtime descriptor is non-copyable and non-movable. Its logical count and data pointer share the offsets of `dyn`; construct it in place, never treat an owning object as a mutable view.

Supply `trySetSize(count, stride, alignment)` with a fixed, finalised element layout for the lifetime of the owner. The compiler-facing limit is INT_MAX bytes to keep signed offsets representable. Alignment must be a power of two up to 16 and divide the padded stride. Allocation also checks the returned address. The caller must handle false without processing as if the requested capacity existed. No SNEX syntax or callback binding is added by H4a.

## Dynamic type identity (H4b)

`heap<int>`, `heap<float>` and `heap<double>` are registered using `DynType::Storage::Owned`. Registration, type matching, template metadata and descriptor layout are in place. The owning method table deliberately exposes no descriptor rebinding methods. H6 extends these primitive types with validated aggregates.

`heap<T>::makeCopyOf(const ContainerType&)` checks `ContainerType::DataType` in C++. The erased `HeapStorage::tryMakeCopyOf` takes a data address and logical element count. Empty releases storage; same-size copies preserve the address; a shorter aliased view is copied before releasing its source.

## Persistent ownership (H4c)

Owned DynType descriptors participate in the existing native root visitor alongside opaque structs. Initialiser bytes are not live owners. Construct each heap at its final backend address; the backend unwinds completed hooks in reverse order on failure or destruction. In paired compilation the interpreter borrows MIR storage and keeps that collection alive. Persistent roots, nested members and fixed spans of owners use the same traversal. A span of owners is not the same as a heap of owners: the latter is not a valid zero-initialisable element type.

Only references may be local. The parser explains the deallocation hazard before inserting stack cleanup. The opaque-storage rules reject copies and by-value arguments and returns. By-value iteration over owners, explicit aggregate initialisers on owning types and manual lifetime calls are rejected. Declaration defaults on ordinary neighbouring members are preserved. Portable placement uses the same descriptor in runtime-owned MIR storage (H7).

## Primitive methods (H5a)

`setSize(int)` and `makeCopyOf(source)` return void. Both are marked unsafe before registration, even when called with zero, an empty source or unchanged size. Check `size()` before indexing after an allocation attempt. `size()` and `isEmpty()` return int and are realtime-safe, as is ordinary indexed access.

The compiler checks `ArrayTypeBase::getElementType()` before lowering span, dyn/block and heap sources. The call carries `NumElements` for a fixed span; otherwise the backend reads the current source descriptor. The interpreter selects the copy implementation at construction and caches borrowed-block conversion at reference resolution. MIR emits checked resize and clone imports only for allocating calls. Transfers use a separate non-resizing helper.

## Realtime access and views (H5b)

`owner.copyFrom(source)` and `owner.copyTo(destination)` transfer the whole source into existing storage. The other container may be a span, dyn/block or heap with exactly matching elements. Neither descriptor changes. A longer destination keeps its tail. An empty source or insufficient destination capacity causes no writes. Overlapping ranges use memmove. A const owner can be a source but not a destination or the backing storage for a mutable view.

Use a separate borrowed descriptor for VectorMath. For example, with persistent `heap<float> samples; block slice;`, after checking that `samples.size() >= 12`:

```cpp
slice.referTo(samples, 8, 4);
Math.vramp(slice, 1.0f, 0.5f);
for (auto& sample : samples)
    sample *= 0.5f;
```

A count of -1 selects the full source length (use offset 0). A zero-length view has null data, including at the end of a nonempty owner. Supply valid ranges: the interpreter diagnoses an invalid range, while MIR and native container binding clear the view. Rebind views after a size change. VectorMath never receives a rebindable owner descriptor.

MIR checks loop bounds before loading value iterators, reads SNEX integers as 32-bit memory and declares each named iterator once across repeated inline expansions. Interpreter construction selects fixed-span or descriptor access for views and transfers. Only current addresses, lengths, bounds and content operations remain at execution. Both MIR linkers resolve the same `snexHeapTransfer` import.

## Numerical aggregate elements (H6)

Heaps may contain fixed spans and plain SNEX structs composed recursively of int, float and double. Ordinary methods are allowed. For example:

```cpp
struct Frame
{
    int position = 0;
    span<float, 8> levels;
    double energy = 0.0;

    void clearEnergy() { energy = 0.0; }
};

heap<Frame> frames;
```

The template factory checks finalised structure and layout. The namespace check runs once member defaults are available, before root hooks or backend execution, including types introduced in function signatures. Both member defaults and explicit nested initialisers must be provably zero-equivalent. A nonzero nested default produces a diagnostic such as `Unsupported heap element Frame.stats.energy: expected a zero default`. Constructors, destructors, inheritance, uncertified native definitions, dynamic containers, pointers, references, const storage, invalid extents and unsupported alignment are rejected. For a fully registered native numerical record, use `StructType::finaliseHeapRecord<T>()` to check the native eligibility traits, zero defaults, declared offsets, size, alignment and recursive member types. Registration must describe all fields; C++17 cannot discover omitted members. No per-element lifecycle code runs on resize.

Use `for (auto& frame : frames)` to edit records in place. By-value iteration copies the full padded element into a reusable local slot. Prefer references for large elements to avoid stack and copy costs. Interpreter resolution caches the slot and the loop dispatches outside the inner iteration. MIR allocates the slot before entering the loop and emits a full-width copy after the bounds check. No AsmJit support is planned.

## Portable storage and parity (H7)

Portable artifacts carry type layouts and initialiser bytes, never live owner addresses, allocated contents or native hook pointers. An exported instance starts empty even when the exporting object was populated. Re-run setup after loading. `PortableInlineRoots.cpp` generalises the former FFT placement walk to cover direct, nested and aliased owners as well as mixed FFT/heap roots. Compact spans with more than 16 items retain one repeated child layout. Heap discovery does not depend on the presence of a resize import.

The loader checks descriptor offsets and size, element stride and supported alignment, enclosing extents, repeated counts, actual linked storage alignment and overlapping placements. It constructs in declaration order and unwinds constructed objects in reverse before releasing MIR data. A failed replacement leaves the old instance and its function pointers live. The full and portable MIR linkers share `snexHeapResize`, `snexHeapCopy` and `snexHeapTransfer` through `MirDescriptorHelpers::getHeapImports()`. Older runtimes without heap layout and import support cannot load these artifacts.

### Release verification

Both checks passed on the maintainer-built Windows Release playground (Core i9-9900K). MIR median reads ranged from 0.853 to 0.856 ns/element across owners and views. Interpreter range reads were 32.593 to 33.997 ns/element; indexed reads measured 83.252 to 84.778 for owners and 90.857 to 92.688 for views. These measurements cover preallocated reads, not resizing or publication. To repeat:

```sh
python tools/snex_playground/buildandtest.py --test-release --no-cdb --test:snex_complex_tests --solo:heap-portable
python tools/snex_playground/buildandtest.py --test-release --no-cdb --test:snex_complex_tests --solo:heap-profile
```

The opt-in profile compares indexed and range reads of the same preallocated float storage through heap and borrowed block descriptors. It tests interpreter and MIR at 64, 1024 and 8192 elements, checks exact sums and reports median ns/element over nine runs after warmup. Setup and binding are excluded. Debug timing is a smoke test only, not a Release performance result.

## Verification

H7: `--test:snex_complex_tests --solo:heap-portable` first reproduced an unregistered resize import. It now compares the same numerical record sequence in native C++, interpreter, JIT and portable MIR. Eight portable loads execute 1024 calls including same-size, changed-size, empty and live-at-teardown cases. Tests inspect compact and unused owner construction, independent runtimes, mixed FFT/heap roots and seven malformed replacements while retaining the previous entry point. `heap-profile` passed its Debug checksum smoke test. Focused existing portable FFT lifetime, portable native ownership and reinitialization, concurrent import resolution, uniform span data and builtin-map parity tests passed. These checks use the playground's portable runtime, not a separately built minimal runner.

H6: `--test:snex_complex_tests --solo:heap-elements` passed on interpreter and MIR JIT, each without optimisations and with all passes. Includes padded records with methods, nested spans, float4 alignment, zeroed padding after resize, view cloning, transfer, by-reference and by-value iteration, invalid defaults and prohibited element types. By-value iteration originally truncated records in the interpreter and dereferenced record bytes as a pointer in MIR. Focused heap-access, heap-methods, heap-types, heap-ownership, distinct-span-alignments, realtime-binding, snex-fft-modes, snex-fft-portable-lifetime and process-data-parity also passed with both backend selections. The separate H7 fixture covers portable heap support.

H5b: `--test:snex_complex_tests --solo:heap-access` passed on interpreter and JIT, each without optimisations and with all passes. Reproduced the empty JIT value-loop crash, incorrect integer loads, duplicate iterator declarations, full-length view mismatch and native empty-slice assertion before fixes. Covers all primitive heaps, borrowed dyn loops, overlapping and short copies, const/type diagnostics, callback binding and VectorMath slices. Focused heap-methods, heap-storage, heap-ownership, realtime-binding, callable-block-argument-and-return-conversion, snex-vector-math, snex-fft-modes and snex-fft-portable-lifetime also passed on both backends.

H5a: `--test:snex_complex_tests --solo:heap-methods` passed on interpreter and JIT, each without optimisations and with all passes. Covers primitive indexing, resize, zeroing, release, same-size address preservation, nested owners, self-copy, offset aliases, const block sources, invalid sources, mismatched views, descriptor rebinding and direct/indirect callback restrictions. Focused heap-ownership, heap-types, realtime-binding and callable-block-argument-and-return-conversion also passed on both backends.

H4c: `--test:snex_complex_tests --solo:heap-ownership` passed on interpreter and JIT after reproducing the missing placements and invalid ownership transfers. Includes repeated instances, shared roots, a partial placement failure with unwind and retry, and negative compiler cases. Focused heap-types, failed-compilation-with-a-native-root-node, snex-fft-wrapper and snex-fft-portable-lifetime regressions also passed.

`--test:snex_complex_tests --solo:heap-types` checks primitive declarations, identity, descriptor compatibility and absence of owner rebinding. `heap-storage` additionally checks typed and erased clones, including aliasing and independent copies.

`--test:snex_complex_tests --solo:heap-storage` covers typed and erased storage, invalid requests, borrowed views, the descriptor layout, aligned padded records, zeroing and repeated release/destruction. The negative-size regression was reproduced on all three native numerical types before changing the allocator.

H2 implemented. `--test:snex_complex_tests --solo:realtime-safety` passed on interpreter and JIT, each with no optimisations and the full optimisation list. It checks copied descriptors, early and late propagation, cycles, expired callers, overloads, class and method specialisations, a root helper, a generated FFT analyser call, constant branches and short-circuit expressions. `--test:snex_fft_tests --solo:snex-fft-modes` also passed on both backends. These are focused results, not full suite coverage.

Safety follows resolved calls, not every source branch. Preserve normal optimisation: calls eliminated before resolution contribute no dependency, so constant branches can differ between optimisation levels. Runtime conditions still propagate restrictions. Later elimination does not retract a recorded dependency. H3 snapshots unsafe paths on resolved function AST nodes. The interpreter reads the node and MIR preserves the path on the corresponding resolved root descriptor. Both report the selected slots and parameter witness through optional `FunctionCollectionBase::CallbackSafety` metadata during binding. `JitObject::initialiseScriptnodeFunctions()` alone rejects unsafe audio bindings before publishing the collection. No compiler scopes are retained, and local diagnostics are excluded from portable serialization.

`--test:snex_complex_tests --solo:realtime-binding` passed on both backends with no optimisations and the full pass list. The matrix covers all current slots, shared helpers, an FFT analyser called during setup, calls back into prepare from process, numbered and generated parameter callbacks, raw binding and preservation of old bindings on failure. Focused generated template and overload channel wrapper tests, realtime-safety and snex-fft-portable-lifetime also passed.

Use `tools/snex_playground/README.md` and `buildandtest.py` for focused interpreter and JIT checks. Use `snex_complex_tests` for compilation metadata and binding, small regression snippets for language semantics, and existing FFT and portable fixtures for integration. Establish red before compiler bug fixes. Review interpreter hot paths and stop on missing statement implementations. Do not build HISE or Release. Keep application-specific DSP out of these fixtures.
