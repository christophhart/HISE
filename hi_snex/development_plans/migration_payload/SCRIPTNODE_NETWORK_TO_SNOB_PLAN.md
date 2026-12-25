# Scriptnode network to SNOB

Status: D0 is the next [roadmap](SNEX_META_PLAN.md) feature sprint. The portable MIR transport retirement
in [SNOB project node integration](SNOB_PROJECT_NODE_INTEGRATION_PLAN.md#retirement---portable-mir-transport)
is implemented; keep outstanding maintainer configuration and cross-platform checks visible. Do not wait for
full library coverage, editor polish, J or C5 before starting the converter.

## D0.1 progress - handwritten inheritance

The playground now passes ordinary, fixed and dependent template bases plus `template_base_methods.h`
(inherited `setParameter<P>` and `get<I>` on two specializations). `template_native_chain.h` and
`template_native_chain_block.h` use the real `<parameter>` include, `parameter::empty` and an inherited
`container::chain` of `math::add<NV>` and `math::mul<NV>`. They check named setters through child references,
implicit and explicit receivers, frame processing and stereo block processing. These supersede the corresponding
historical probe failures below.

`template_plain_parameter.h` now binds `parameter::plain` to a native child from a handwritten template
constructor. Two instances retain independent targets across frame calls. Native indexed setters resolve by
registered index. `template_root_constructor.h` covers distinct specializations and stack construction.

For default construction the compiler emits a lifetime schedule: bases, owned members, then handwritten
bodies. Native placement hooks run directly in C++, not through MIR. The backend resolves each body against
its concrete receiver. Successful steps unwind in reverse order. `native-root-lifetime` exercises failure
partway through a nested object, shared MIR/interpreter storage and explicit instance replay. This does not
provide general exception unwinding through MIR for arbitrary calls inside a handwritten body. Parameterized
root constructors are outside this slice.

`template_parameter_list.h` binds two controls to distinct `math::add` children separated by a multiplier.
Container and list access share checked compile-time index resolution. Direct `list.call<P>()`, invalid
indices and the two-control frame fixture pass on both backends.

Wrapped callbacks and static properties now use a declaration-only specialization, not source substring
checks or the diagnostic tree. `Channel wrappers: inherited native chain` exercises a constructor-bound
inherited setter and stereo frame processing on MIR and the interpreter. The CLI tests compile an empty
derived chain with `--wrap-node` at O3, check mono-voice and `--poly` metadata, validate the SNOB without
source and cover inherited properties and a reset override. Last macOS Debug run: 989 playground cases,
9 focused CLI tests and 50 LSP tests passed. The gain/tanh/gain reference and standalone audio comparison
remain open; validating the empty chain's ABI is not the end-to-end DSP proof.

## D/E sprint rules

- Optimize for the shortest working path through D0 and E. Use one representative end-to-end fixture and
  focused checks for the behaviour being added. Defer speculative edge cases, exhaustive test matrices and
  broad abstractions. Keep the existing acceptance checks; do not silently accept known incorrect DSP.
- Guard exceptionally hacky temporary constructs with `HISE_DSL_EXPERIMENTAL` so the R review can find
  every one. Add a short comment stating the limitation and what should replace it. Preserve a safe
  disabled path and all real feature and target guards. Do not blanket-guard ordinary implementation work.
- Existing defects are not prototype shortcuts. Reproduce the issue, fix the root cause in the owning
  subsystem and add a focused regression test now, including for the SNEX compiler issues below. Keep
  general fixes and their tests independent of the experimental guard. Do not defer correctness, realtime
  safety, ownership or ABI obligations to R.

## D0 - Whole-network execution proof

Prove one network can run as one standalone JIT-compiled SNOB. Recompiling individual imported nodes with
separate instance IDs remains useful for debugging, but does not prove composition or deployment.

1. Pick a small serial reference graph, ideally gain -> tanh -> gain with independent Drive and Volume
   controls. Verify support first; substitute supported equivalents if needed. Record the network ValueTree
   and reference output. Use the same input, channel layout, initial state and automation for every path.
2. Recheck the known gaps below on a handwritten wrapped SNEX equivalent. Address only the D blockers
   needed to demonstrate real parameter bindings and execution. Do not ship dummy parameter libraries.
3. Compile and reload a single source-based SNOB without the original source files, XML, project DLL or a
   live DspNetwork. Compare mono/stereo samples, defaults, control independence, automation timing across
   blocks and reset behaviour. Record failures and numerical tolerances; compilation alone is not success.
4. Carry that same fixture into E through ValueTreeBuilder. Repeat the checks on generated output. Report
   handwritten and generated results separately: the former proves execution, not the exporter.

Use the proof to prioritize remaining D/E work and reassess the editor UX. No clone coverage, new artifact
format, production UI or full catalogue required. Keep the existing DLL export path intact.

## Goal

Use the scriptnode graph editor as a visual authoring tool for standalone SNEX processors:

```sh
snex_compiler compile --input:MyNetwork.xml
```

The result is `MyNetwork.snob`, a self-contained source-based artifact. It must execute the same DSP as the
supported network, including callback order, parameter defaults and connections, without the original XML,
a live `DspNetwork`, a project DLL or a second set of external data holders. External assets still come from
the host through the declared slots. No freeze button, dual runner or live synchronization.

Keep the C++ DLL export path for static deployment. Do not model this as another SNOB format or runtime.
The XML importer and code generator belong to the authoring side only.

## Architecture

```text
Network XML -> validated network ValueTree -> ValueTreeBuilder
                                              |-- CppDynamicLibrary -> existing C++ export
                                              `-- JitCompiledInstance -> wrapped SNEX class
                                                      + parameter and node metadata
                                                      -> existing CodeTransformers
                                                      -> existing SNOB exporter
```

- Rehabilitate `ValueTreeBuilder::Format::JitCompiledInstance`. Share traversal, node and parameter type
  declarations, connection paths, ranges, defaults, channel calculations and data slot mapping. Specialize
  syntax and root glue where needed. Do not maintain a second graph traversal that emits calls to every
  child in every callback. Containers and wrappers own processing semantics.
- Always generate the `--wrap-node` shape: `template <int NV> struct MyNetwork : public ...`. Do not require
  the user to pass `--wrap-node`. This is not the old `wrap::node` boilerplate type. Use simple non-virtual
  inheritance and the existing class-to-free-function transformers. The derived class supplies initialization,
  connections, properties and any genuinely network-specific overrides. Inherit ordinary DSP callbacks.
- Use the existing mono/poly specialization mechanism (`1` or `NUM_POLYPHONIC_VOICES`). Forward `NV` only
  to polyphonic children. Preserve fixed mono nodes, wrapper channel counts and per-voice state. Do not
  conflate voice count with channel count or introduce a runtime macro for the public interface.
- Supply parameter PODs and node properties directly from the validated network to the existing export path.
  Avoid round-tripping through a C++ metadata struct, parsing generated text for parameter IDs, or generating
  a second XML sidecar. Verify the resulting callback ABI against the declared network interface.
- Keep the SNEX library usable independently of the generator. Ordinary handwritten SNEX should support
  the same declarations, including containers, wrappers, native nodes and parameter types.

Illustrative target syntax, not a currently passing fixture:

```cpp
#include <container>
#include <parameter>
#include <wrap>
#include <math>

template <int NV> struct MyNetwork: public container::chain<
    parameter::plain<math::add<NV>, 0>,
    wrap::fix<2, math::add<NV>>,
    math::mul<NV>>
{
    MyNetwork()
    {
        auto& add = this->get<0>();
        auto& multiply = this->get<1>();
        this->getParameter<0>().connect<0>(add);
        multiply.setParameter<0>(0.5);
    }
};
```

The transformer, not the network generator, should produce `MyNetwork<1> instance;` and entry points such
as `void process(ProcessData<2>& data) { instance.process(data); }`. Verify construction and connection
ordering before applying defaults. Do not reconnect on every `prepare()` or `reset()`.

## Baseline and known gaps

The following are observations from Windows x64 Debug CLI probes at O3, not claims of complete support:

- Serial and nested chains, native math nodes, `get<I>()`, named setters, mixed native/SNEX children and
  basic `wrap::fix` and `wrap::frame` cases executed. The probes supplied a temporary handwritten
  `namespace parameter { struct empty {}; }` because the actual parameter library is not registered.
  Do not ship this workaround.
- `container::split` currently uses the same serial forwarding inliner as `chain`. A stereo silence test
  with `add(v)` followed by `mul(2*v)` and `v = 0.25` returned 0.125 for both containers. Parallel branches
  should return 0.25. Reject split until the block and frame semantics are correct, even if it compiles.
- A non-template derived class called an inherited chain callback. A templated derived class could not
  resolve `process`, even with an ordinary non-container base. Using `NV` in the base argument list failed
  with `NV can't be resolved`; the equivalent member specialization worked.
- `snex_jit_ClassParser.cpp` parses bases before registering class template arguments. The ordinary class
  path copies base symbols and passes bases to `ClassStatement`; the template path does not forward the
  parsed bases to `TemplateDefinition`. Check both declaration and specialization, not just parsing.
- `ScriptnodeCallbacks::createCodeTransformer()` in `snex_ExternalObjects.cpp` discovers callbacks using a
  diagnostic tree and source text. An inherited callback need not appear anywhere in the source text.
- `ParameterLibraryBuilder` exists but is absent from the include resolver. Native nodes expose named
  setters, while the original parameter library expects `setParameter<P>()`. The C++ exporter also emits
  helper macros such as `getT`, `connectT`, `getParameterT` and `setParameterT` which the JIT output lacks.
- The original workbench execution path is disabled. `JitCompiledNode`, `ValueTreeCodeProvider` and the
  old workbench glue are not the deployment model. Audit remaining users before removing them. Preserve
  `TemplateClassBuilder`, high-level inliners, the builder formats and reusable DSP libraries during cleanup.

## D - Offline interpreter probes

Start alongside phases 1-3 on handwritten SNEX containers, before DSL code generation. Test numerical
and algorithmic correctness, not realtime performance. Reuse the interpreter debugger and existing CLI
input runner. No probe nodes, DSL debug syntax, separate trace runtime or changes to XML, MIR or SNOB.
This work does not gate export.

- [ ] Enable blink-only hits in `snex_interpreter/snex_Engine.cpp`. `setResolvedBreakpoints()` and the
      runtime hit check currently require `breakOnHit`. Support `blinkOnHit` without suspending, changing
      stepping state or suppressing repeated hits. Preserve ordinary breaks and combined break/blink behavior.
      Reuse `UriBreakpoint::Owner::sendUriBreakpointEvent()` in `hi_tools/hi_dev/UriLocation.cpp`.
      Its `Blink` path requires a registered matching breakpoint. Verify repeated delivery to a CLI listener.
- [ ] Opt in at interpreter compilation only. At `ContainerNodeBuilder::Helpers::defaultForwardInliner()`
      and `TemplateClassBuilder::VariadicHelpers::callEachMember()`, identify each expanded child `process`
      call and arrange a probe immediately after it. Use the already evaluated argument; do not repeat calls
      or argument side effects. Keep the shared helper's other uses (constructors, parameter fan-out) untouched.
      Distinguish generated sites even when they share one source location. Start with child index paths and
      types; retain source locations for display. Later associate paths with network IDs during generation.
- [ ] Attach the site, call sequence, buffer dimensions and captured values to `UriError` metadata. Copy
      samples before the next child mutates the buffer. Offline allocation is fine. Reuse the typed inspection
      behind `Engine::dumpAtDebugLocation()` for state where useful, without requiring an interactive stop.
      Have the CLI listener collect a simple per-child report; no separate event transport.

First check: run a handwritten serial add (+0.25), multiply (2), clear chain on two silent stereo blocks.
Expect 0.25, 0.5 and 0 in order on both blocks, no suspension, and identical final audio with probes off.
Then consider nested paths, actual `prepare` specs, `processFrame`, and parameter writes. Use the existing
HSC Phase 3 trace evidence in `tools/api generator/scriptnode_enrichment/hsc/phase3/` for selected examples,
not as a requirement to reproduce the entire live HISE trace system.

## Phase 1 - Template inheritance

Primary files: `snex_parser/snex_jit_ClassParser.cpp`, `snex_jit/snex_jit_OperationsTemplates.*`,
`snex_jit/snex_jit_OperationsFunction.cpp`, `snex_core/snex_jit_ComplexTypeLibrary.*`.

- [x] Add failing minimal cases first: ordinary base, fixed template base, dependent base using `NV`,
      inherited `get<I>()` and `setParameter<P>()`, and two instantiations with different constants.
- [ ] Make class template arguments visible while parsing base types. Preserve symbolic base arguments
      until specialization. Resolve each base in the concrete instance's namespace, without mutating
      shared template definitions or leaking one specialization's symbols into another.
- [ ] Reuse existing base member and method lookup, overload resolution, receiver adjustment and layout.
      Test inherited calls from outside and inside the class, `this->`, derived overrides and constructors.
      Require only simple public non-virtual inheritance. No vtables or general C++ inheritance expansion.
- [ ] Verify alignment, base-before-derived construction, reverse destruction, independent mutable state
      and cleanup after compilation errors. Test MIR and interpreter where supported.

Exit: the following works without redeclaring `process` in the derived class. Verify both mono and
polyphonic specializations. Use `math::add<1>` as an intermediate test to isolate inherited method lookup
from `NV` propagation. Use an ordinary test base first if the parameter library is not ready.

```cpp
template <int NV> struct MyClass: public container::chain<
    parameter::empty, math::add<NV>, math::add<NV>> {};

MyClass<1> instance;
void process(ProcessData<2>& data) { instance.process(data); }
```

## Phase 2 - Inheritance-aware wrapped nodes

Primary files: `snex_library/snex_ExternalObjects.cpp`, `snex_public/snex_jit_FunctionData.*`,
`snex_cpp_builder/snex_jit_SnexCppConverter.cpp`.

- [x] Discover effective callbacks on the resolved specialization, including inherited native and generated
      methods. Do not depend on literal `code.contains()` matches or IDE-only diagnostic trees. Avoid
      constructing a second executable DSP object just to inspect the type.
- [ ] Resolve mono, stereo and dynamic `process` / `processFrame` pairs, prepare, reset, events, modulation,
      external data, parameter templates and static properties. Do not emit duplicate or phantom callbacks.
- [ ] Exercise wrapped and unwrapped handwritten nodes, template overrides and missing callbacks. Verify
      `--wrap-node`, `--poly`, ABI inspection, export and source-deleted reload. Keep the existing SNOB
      specialization interface checks and realtime safety validation.

Exit: an empty derived wrapped class can expose inherited callbacks through the ordinary CLI and SNOB path.

## Phase 3 - Parameter bindings and declarative composition

Primary files: `snex_library/snex_jit_{Parameter,Container,Wrapper}TypeLibrary.*`,
`snex_library/snex_jit_NodeLibrary.cpp`, `snex_library/snex_ExternalObjects.cpp`, and
`hi_dsp_library/node_api/helpers/{NativeNodeFunctionMap,parameter}.*`.

- [x] Register the parameter library through the normal include and resolved-library paths. Verify `parameter::empty`.
- [ ] Define dependencies for container and wrapper use. Verify `plain` and `list`.
- [ ] Expose `setParameter<P>(double)` alongside named native setters. Resolve the constant index to the
      registered setter. Verify actual parameter indices against `createParameters()`; do not assume the
      vector position is the index for sparse or reordered parameters. Reject invalid indices and types.
- [ ] Implement the simplest correct persistent connections first. Store a target reference/pointer in
      instance-owned parameter state, resolve target type and setter statically where possible, and bind
      after child construction. Never serialize process addresses. Test wrapper unwrapping, nested paths,
      repeated identical node types, fan-out and separate instances. Do not require static graph analysis.
- [ ] Restore parameter chains, normalized/unscaled ranges, inversion, skew, step, expressions and bypass
      incrementally. Reject unsupported conversions rather than silently using identity scaling.
- [ ] Verify `wrap::mod` forwarding, including conditional updates and callback order during reset, events,
      block and frame processing. Treat local send/receive audio routing separately from host runtime targets.

Exit: a handwritten wrapped template network with real parameter bindings, no stubs, nested child access
and stereo automation passes a source-free O3 SNOB round trip. No XML generator changes required yet.

## Phase 4 - ValueTreeBuilder and eligibility

Primary files: `snex_cpp_builder/snex_jit_ValueTreeBuilder.*`, `snex_cpp_builder/snex_jit_CppBuilder.*`,
`snex_cpp_builder/snex_jit_SnexCppConverter.*`. Use `hi_backend/snex_workbench/WorkbenchProcessor.cpp` as
an export reference, not a dependency of the CLI.

- [ ] Load and validate the network XML schema, root node, IDs, paths and connections. Distinguish network
      XML from existing parameter XML. Audit headless availability of `CustomNodeProperties`, channel
      rules, polyphonic declarations, range metadata and any backend-only code providers.
- [ ] Preflight every node, wrapper and connection against available bindings and verified semantics.
      Collect actionable diagnostics with network path, node ID, factory ID and reason. Do not skip nodes,
      silently change processing order or publish a partial artifact. Keep DLL export eligibility unchanged.
- [ ] Initially reject Faust, embedded SNEX nodes, unbound third-party nodes, clone, global cables and
      other runtime target requirements. Reject unimplemented routing, data modes, containers and wrappers,
      including split until verified. Reassess embedded SNEX only if source inclusion, namespacing and
      dependency closure are straightforward. No host runtime connection callback is assumed.
- [ ] Emit deterministic includes, nested type declarations, the wrapped root template, legal SNEX method
      syntax and constructor wiring. Preserve child order and defaults. Use the existing root parameter
      order, ranges, IDs, defaults, channel configuration, tail, event, modulation and external slot metadata.
- [ ] Preserve per-type data indices and embedded versus external ownership. Reject unsupported embedded
      resources instead of retaining hidden file dependencies. Keep all authoring data out of load-time code.
- [ ] Compare existing DLL output for representative networks before and after the shared builder changes.

Exit: a real network ValueTree yields readable, compilable wrapped SNEX, with no second runtime graph.

## Phase 5 - CLI and end-to-end verification

Primary files: `tools/snex_compiler/Source/snex_CommandLineRunner.*`, `snex_CommandLineHelpers.*`,
`tools/snex_compiler/test_cli_additions.py` and `tools/snex_compiler/README.md`.

- [ ] Implement `compile --input:MyNetwork.xml` with normal output naming, explicit output paths, O3,
      structured diagnostics and no required wrapping flag. Never treat the input network as its own
      sibling parameter file. Preserve existing source, XML sidecar and SNOB behavior.
- [ ] Add `validate` for eligibility and compiler diagnostics, `process` for fixture-based rendering, and
      an opt-in generated SNEX dump for debugging. Keep artifact inspection independent of the original XML.
- [ ] Add differential tests: feed the interpreted scriptnode network and exported SNOB identical input,
      block partitions, events, automation and data. Compare samples, timing, modulation, state and reset
      behavior, not just peaks. Use exact results where appropriate and documented numerical tolerances
      otherwise. Run the interpreted reference in the maintainer's HISE environment or capture reference
      fixtures there; do not link a DspNetwork runner into the SNOB consumer.
- [ ] Seed coverage with serial add/multiply, nested chains, repeated types, parameter fan-out and a mixed
      native/handwritten library fixture. Reuse 513 stereo samples with an Amount event at sample 128:
      add(v) then multiply(2*v) yields 0.125 on silence at v=0.25; a true split yields 0.25. Assert the
      transition sample. Add negative fixtures for every rejected feature and mismatched interface.
- [ ] Delete temporary source and XML after export. Check fresh-process loading, Debug/Release and platform
      interchange, independent instances, polyphonic voice isolation and use as an ordinary project SNOB.

Verification workflow: use the documented Debug `snex_compiler` and `snex_playground` build/test scripts.
HISE builds, HISE unit tests, Release builds and live host acceptance remain maintainer-run.

## Independent library roadmap

Library coverage is a separate goal, not a prerequisite for the first XML export.

- [ ] Inventory the full scriptnode catalogue and wrappers. Aim for parity for suitable nodes. Track explicit
      exclusions and distinguish type registration, working callbacks and verified network semantics.
      Grow supported exports as library capabilities become available. Do not equate registration with parity.
- [ ] Repair split using independent branch inputs and summed outputs for blocks and frames. Verify scratch
      allocation in prepare, resets, events, variable block lengths and no audio-thread allocation.
- [ ] Extend supported wrappers, external data, local routing and modulation incrementally. Avoid requiring
      `wrap::node` for export. Clone and host-specific integrations can remain unsupported.
- [ ] Continue `tools/snex_compiler/examples/scriptnode_reimpl/` as a language hardening and parity suite.
      Reimplement suitable nodes such as `core::gain`, including smoothing, automation, prepare/reset and
      voice behavior. Keep complex native infrastructure such as convolution tail rendering in C++.

## Future optimizations - explicitly not required for initial export

1. Static connections. C++ `parameter::plain<T, P>` stores an object pointer but calls a statically typed
   setter. It is not necessarily an indirect function call. Investigate replacing immutable, unconditional,
   constructor-bound local connections with known member paths to improve alias analysis and eliminate
   target loads. Preserve update order, per-voice state and feedback latency. Benchmark peak-to-gain
   modulation inside frame/split and a frame receive -> fixed delay -> send feedback loop.
2. Alternative library implementations. Keep one public node interface. Compare native bindings with
   lazy SNEX source registration and ordinary frontend inlining for verified equivalent implementations.
   Avoid parsing the entire standard library for every program. Measure load time, code size and DSP cost.
3. Explicit vector operations remain available. SNEX `Math.vadds(pd.toChannelData(ch), value.get())`
   uses the same JUCE `FloatVectorOperations::add` kernel as native `math::add` for a scalar offset.
   `Math.vadd` is block-to-block. This is separate from automatic loop vectorization. Benchmark block
   and frame paths separately: native vector kernels can provide competitive block throughput while
   inlined scalar SNEX may avoid per-sample native calls. Test loop fusion only where semantics permit.
4. Compare with optimized C++ DLL and handwritten reference implementations. Do not assume that removing
   a pointer load or changing implementation language beats LLVM O3. Require measured parity first.
