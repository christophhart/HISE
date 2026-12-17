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
- H5: expose setSize and makeCopyOf (both always unsafe), size, isEmpty, indexing, iteration, explicit non-resizing copies and borrowed block/dyn views including offsets. Keep ordinary access as cheap as dyn. Audit MIR subscript and referTo representation checks, interpreter descriptor access, empty views and vector operations. No implicit mutable descriptor conversion.
- H6: recursive `canBeHeapElement()` returns Result with member path. Support int/float/double, fixed spans and ordinary numerical structs with methods. Require zero-equivalent defaults, no constructors/destructors, pointers, references, dynamic containers or opaque storage. Use finalised padded size and supported alignment; test mixed and SIMD layouts.
- H7: portable native storage placement and imports, backend parity, lifetime stress, failure cleanup, and Release performance review. Portable consumers outside the JitObject guard retain their own policy.

## Native storage (H4a)

`snex_ArrayTypes.h` provides `Types::HeapStorage` for the compiler's type-erased owner. Native `heap<T>` retains its typed descriptor and API. Both call the same checked allocation helper. An actual resize temporarily needs space for both blocks so the old one survives failure. The runtime descriptor is non-copyable and non-movable. Its logical count and data pointer share the offsets of `dyn`; construct it in place, never treat an owning object as a mutable view.

Supply `trySetSize(count, stride, alignment)` with a fixed, finalised element layout for the lifetime of the owner. The compiler-facing limit is INT_MAX bytes to keep signed offsets representable. Alignment must be a power of two up to 16 and divide the padded stride. Allocation also checks the returned address. The caller must handle false without processing as if the requested capacity existed. No SNEX syntax or callback binding is added by H4a.

## Dynamic type identity (H4b)

`heap<int>`, `heap<float>` and `heap<double>` are registered using `DynType::Storage::Owned`. Registration, type matching, template metadata and descriptor layout are in place. The owning method table deliberately exposes no borrowed methods. Do not expose allocating calls before H4c establishes lifetime and copy checks. H6 will replace the primitive allow-list with aggregate validation.

`heap<T>::makeCopyOf(const ContainerType&)` is implemented in C++ and the erased `HeapStorage::tryMakeCopyOf` is available for H5. Clone a contiguous span, dyn/block or heap with exactly matching elements. The typed C++ method checks `ContainerType::DataType`. In H5 require a resolved `ArrayTypeBase` and compare `getElementType()` against the destination before lowering, not just element sizes. Pass the logical source length and data address, not the descriptor address. Mark the SNEX function unsafe before registration just like `setSize`, even for empty or same-size inputs. Empty releases storage; same-size copies preserve the address; a shorter aliased view is copied before releasing its source. Verify direct and indirect callback rejection and mismatched element errors on both backends. Unlike makeCopyOf, copyFrom and copyTo never resize.

## Verification

`--test:snex_complex_tests --solo:heap-types` checks primitive declarations, identity, descriptor compatibility and absence of owner rebinding. `heap-storage` additionally checks typed and erased clones, including aliasing and independent copies.

`--test:snex_complex_tests --solo:heap-storage` covers typed and erased storage, invalid requests, borrowed views, the descriptor layout, aligned padded records, zeroing and repeated release/destruction. The negative-size regression was reproduced on all three native numerical types before changing the allocator.

H2 implemented. `--test:snex_complex_tests --solo:realtime-safety` passed on interpreter and JIT, each with no optimisations and the full optimisation list. It checks copied descriptors, early and late propagation, cycles, expired callers, overloads, class and method specialisations, a root helper, a generated FFT analyser call, constant branches and short-circuit expressions. `--test:snex_fft_tests --solo:snex-fft-modes` also passed on both backends. These are focused results, not full suite coverage.

Safety follows resolved calls, not every source branch. Preserve normal optimisation: calls eliminated before resolution contribute no dependency, so constant branches can differ between optimisation levels. Runtime conditions still propagate restrictions. Later elimination does not retract a recorded dependency. H3 snapshots unsafe paths on resolved function AST nodes. The interpreter reads the node and MIR preserves the path on the corresponding resolved root descriptor. Both report the selected slots and parameter witness through optional `FunctionCollectionBase::CallbackSafety` metadata during binding. `JitObject::initialiseScriptnodeFunctions()` alone rejects unsafe audio bindings before publishing the collection. No compiler scopes are retained, and local diagnostics are excluded from portable serialization.

`--test:snex_complex_tests --solo:realtime-binding` passed on both backends with no optimisations and the full pass list. The matrix covers all current slots, shared helpers, an FFT analyser called during setup, calls back into prepare from process, numbered and generated parameter callbacks, raw binding and preservation of old bindings on failure. Focused generated template and overload channel wrapper tests, realtime-safety and snex-fft-portable-lifetime also passed.

Use `tools/snex_playground/README.md` and `buildandtest.py` for focused interpreter and JIT checks. Use `snex_complex_tests` for compilation metadata and binding, small regression snippets for language semantics, and existing FFT and portable fixtures for integration. Establish red before compiler bug fixes. Review interpreter hot paths and stop on missing statement implementations. Do not build HISE or Release. Keep application-specific DSP out of these fixtures.
