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
- H5: expose setSize (unsafe even for zero), size, isEmpty, indexing, iteration, explicit copying and borrowed block/dyn views including offsets. Keep ordinary access as cheap as dyn. Audit MIR subscript and referTo representation checks, interpreter descriptor access, empty views and vector operations. No implicit mutable descriptor conversion.
- H6: recursive `canBeHeapElement()` returns Result with member path. Support int/float/double, fixed spans and ordinary numerical structs with methods. Require zero-equivalent defaults, no constructors/destructors, pointers, references, dynamic containers or opaque storage. Use finalised padded size and supported alignment; test mixed and SIMD layouts.
- H7: portable native storage placement and imports, backend parity, lifetime stress, failure cleanup, and Release performance review. Portable consumers outside the JitObject guard retain their own policy.

## Verification

H2 implemented. `--test:snex_complex_tests --solo:realtime-safety` passed on interpreter and JIT, each with no optimisations and the full optimisation list. It checks copied descriptors, early and late propagation, cycles, expired callers, overloads, class and method specialisations, a root helper, a generated FFT analyser call, constant branches and short-circuit expressions. `--test:snex_fft_tests --solo:snex-fft-modes` also passed on both backends. These are focused results, not full suite coverage.

Calls in discarded branches can now undergo type checking before folding. Watch for existing code relying on early elimination of invalid calls. H3 must transfer safety results from the resolved frontend definitions, not assume backend descriptors reconstructed from signatures still have the shared pointer. Do not retain compiler scopes in the compiled object.

Use `tools/snex_playground/README.md` and `buildandtest.py` for focused interpreter and JIT checks. Use `snex_complex_tests` for compilation metadata and binding, small regression snippets for language semantics, and existing FFT and portable fixtures for integration. Establish red before compiler bug fixes. Review interpreter hot paths and stop on missing statement implementations. Do not build HISE or Release. Keep application-specific DSP out of these fixtures.
