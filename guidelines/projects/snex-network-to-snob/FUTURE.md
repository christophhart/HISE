# Outstanding work - snex-network-to-snob

### Initialization review

- D0.1 is described as an implemented checkpoint, not explicitly complete. Its reported coverage overlaps Phases 1-3; the source does not establish whether it needs separate sign-off or should remain historical context for those groups.
- For optional probes, route shared interpreter and debugger changes to `snex-interactive-graph`. Retain the local scenarios and CLI report here.

### Outstanding notes

- `snex` owns R and release review, not a second implementation of D/E. The handwritten D0 proof supports editor UX reassessment; the generated E comparison is the handover to R.
- Register the project-level `related` relationship to `snex-graph-dsl` once both projects exist. XML compilation requires no new DSL work. `snex-scriptnode-metadata` supplies structural facts; neither full C5 nor J is required.
- `snex-snob-project-integration` owns host deployment and trust, including the open authoring-context and pragma-policy question Q7. `snex-mir-instance-pointers` owns reusable programs. Neither project must finish before this proof. Coordinate builder retention with `snex-workbench-retirement`.
- `snex-interactive-graph` owns shared debugger behavior; local offline probe ownership is limited to handwritten scenarios and CLI reports.
- Intended document relationships are not yet registered. Maintain [tools/snex_compiler/README.md](../../../tools/snex_compiler/README.md) for network XML commands, generated-source inspection and diagnostics as they land, and [guidelines/snex/runtime.md](../../snex/runtime.md) for wrapped network creation, callback binding and lifetime changes, not unrelated session behavior.
- Register references to [guidelines/snex/snob-format.md](../../snex/snob-format.md) for artifact compatibility, [guidelines/snex/graph-pipeline.md](../../snex/graph-pipeline.md) for tree semantics, [guidelines/snex/graph-dsl.md](../../snex/graph-dsl.md) for authored fixtures and [tools/snex_playground/README.md](../../../tools/snex_playground/README.md) for regression workflows.

## D0.1 - Establish inherited chains, constructor bindings and resolved callback discovery

- Distinguish the existing narrow checkpoint from outstanding verification: the wrapped CLI test validates only the final poly artifact after source deletion, compares callbacks and properties rather than audio, and does not establish the D0 deployment proof. Broader coverage remains in Phases 1-3.

## M1 - D: Harden simple public non-virtual inheritance

- Reproduce remaining gaps before editing `hi_snex/snex_parser/snex_jit_ClassParser.cpp`, `hi_snex/snex_jit/snex_jit_OperationsTemplates.*`, `hi_snex/snex_jit/snex_jit_OperationsFunction.cpp` and `hi_snex/snex_core/snex_jit_ComplexTypeLibrary.*`.
- Compare ordinary `ClassStatement` with `TemplateDefinition`. Check template argument visibility during base parsing, symbolic bases through declaration and resolution per concrete namespace without mutation of shared definitions.
- Check dependent base specialization, namespace isolation, overload and receiver resolution, inherited calls inside and outside the class, `this->`, overrides, constructor order and cleanup after compilation errors.

### Acceptance

- Verify alignment, reverse teardown, failed construction and independent state in interpreter and MIR.
- Isolate lookup with `math::add<1>` before checking fixed and propagated `NV` children. Exercise both voice modes of the stereo block shape without a derived `process`: `template <int NV> struct MyClass: public container::chain<parameter::empty, math::add<NV>, math::add<NV>> {}; MyClass<1> instance; void process(ProcessData<2>& data) { instance.process(data); }`.

- Sync progress: archive - [History](HISTORY.md#m1---d-harden-simple-public-non-virtual-inheritance)

## M2 - D: Verify effective wrapped callbacks and properties

- Open execution defect: `wrap::init<X, In>` compiles but `obj.getWrappedObject().value` returns 90 instead of 180 on both Debug interpreter and JIT. Adapt `tools/snex_playground/all/wrap/wrap_init1.h` with `#include <wrap>`, `SNEX_NODE` instead of `DECLARE_NODE`, and `test` instead of `main`. Run `snex_compiler run --input:Init.snex --function:test --args:12 --backend:debug` and repeat with `--backend:jit`. Control: replace the global wrapper with `X obj;` and use `In init(obj); return obj.value;` in `test` (180 on both). Add a regression for both paths and investigate initializer construction in `hi_snex/snex_library/snex_jit_WrapperTypeLibrary.cpp`. No evidence that `@internal` caused this; independent of C7.

- Reproduce remaining gaps in `ScriptnodeCallbacks` in `hi_snex/snex_library/snex_ExternalObjects.cpp`, `hi_snex/snex_public/snex_jit_FunctionData.*` and `hi_snex/snex_cpp_builder/snex_jit_SnexCppConverter.cpp`.
- Check `ScriptnodeCallbacks::createCodeTransformer()` against inherited native and generated methods on the resolved type. Cover mono, stereo and dynamic block/frame callbacks, prepare, reset, events, modulation, slots, parameter templates and static properties.

### Acceptance

- Test overrides, omissions, wrapped and raw inputs, `--wrap-node`, `--poly`, ABI and reload.
- Verify `process` / `processFrame` pairs, absence of phantom or duplicate callbacks, specialization interface invariance and realtime checks.

- Sync progress: archive - [History](HISTORY.md#m2---d-verify-effective-wrapped-callbacks-and-properties)

## M3 - D: Verify persistent parameter bindings and stereo automation

- Reproduce remaining gaps in `hi_snex/snex_library/snex_jit_{Parameter,Container,Wrapper}TypeLibrary.*`, `hi_snex/snex_library/snex_jit_NodeLibrary.cpp`, `hi_snex/snex_library/snex_ExternalObjects.cpp` and `hi_dsp_library/node_api/helpers/{NativeNodeFunctionMap,parameter}.*`.
- Check `ParameterLibraryBuilder` through normal includes and resolved libraries, including container/wrapper dependencies, `plain` and `list`. Cover nested paths, wrapper unwrapping, repeated types, fan-out and separate instances.
- Verify parameter chains, unscaled/normalized ranges, inversion, skew, step, expressions and bypass incrementally. Check `wrap::mod` conditional updates and callback order across events, reset, block and frame.
- Use supported equivalents of B fixtures before shared generation. Structural round trips of the 15 recipes are not DSP evidence. Feed scaling discrepancies back to B6.5.

### Acceptance

- Test sparse and reordered `createParameters()` indices. Resolve constant P by registered index, not vector position, and reject invalid indices and types.
- Reject unsupported conversions rather than defaulting to identity.
- D exit: handwritten nested access and real stereo automation survive source-free O3 reload.

## D.parity.1 - Prove handwritten xfader parity with native C++

- Resume here on `snex-exporter-refinements` with the architecture interview, not implementation. Use the [audit](../snex-scriptnode-metadata/reference/C4.1-audit.md) and its CSV at `5a9702a71`. L5.2 proved generated cable paths, not independently usable controls. Do not repeat the inventory.
- Decide how SNEX-owned parameter lists call native fader operations without precompiling every destination combination or copying the DSP. Inspect `routing::global_cable` in `snex_jit_NodeLibrary.cpp` as precedent, not a prescribed design. Resolve mode type registration, state lifetime, connections and dispatch against `CableNodes.h` and `logic_classes.h`. Keep `ValueTreeBuilder` out of this proof.

### Acceptance

- Instantiate handwritten `control::xfader<ParameterList, faders::linear>` and all other declared modes in native argument order without generated helpers. Compare actual ordered deliveries with native C++ for all nine modes, 2..8 slots, endpoints, intermediate and repeated values, empty slots and independently ranged fan-out. Reject invalid configurations.
- Use playground native-reference tests on interpreter, MIR and source-free SNOB reload. Verify preparation, reset and independent instances. Document the public binding and runnable example. This establishes handwritten parity only; generated parity follows in D.parity.2.

## D.parity.2 - Replace nine synthetic controls with reusable SNEX nodes

- Migrate `control.xfader`, `converter`, `pma`, `pma_unscaled`, `minmax`, `minmax2norm`, `normaliser`, `unscaler` and `cable_expr` in the control family. Reuse native operations. The generator may supply user-authored expressions, types, wiring and defaults, not implement node state, lifecycle or dispatch.
- Check converter preparation before any input and after rate changes, not just numeric mode indices 2..4. Compare PMA and range `multi_parameter` pending delivery and per-voice state against native C++. Preserve XML poly guards; reject unverified configurations. Do not widen unrelated factory eligibility.

### Acceptance

- For every supported configuration compare native C++, handwritten SNEX and generated SNEX independently. Check values, delivery count/order, scaling, initialization, prepare/reset and applicable voice and instance isolation on interpreter, MIR and source-free reload. Keep these tests for future nodes. Update examples and documentation.
- Delete `parseJitControl()`, `CableStage_*` generation and special `.targets` access. Inspect generated declarations and replay L5.2 cable fixtures. Preserve DLL goldens. Leave qualified eligibility and scaling queries to C4.1 and new modulation and table deployment cases to M4.1.

## M4.1 - Generate modulation connections and external table forwarding after R

- Deferred coverage, not an entry criterion for R. Start with the [research and proposed regressions](reference/m4-1-research.md). After `snex#R` and `snex-scriptnode-metadata#C4.1`, recheck changed facts and resolve fixture and signature choices in the interview. Do not repeat the entire survey.
- Coordinate with [snex-dsl-libraries L5.2](../snex-dsl-libraries/SPEC.md#l52-dsl-cable-test-decisions) before editing the shared JIT generator. Reuse the parity-tested control bindings and L5.2 offline/probe fixtures. Check `wrap.mod` polling after reset and events against native C++ as well as block/frame processing. [Metadata C4.1](../snex-scriptnode-metadata/FUTURE.md#c41---supply-qualified-headless-metadata-to-valuetreebuilder-after-r) owns replacing L5.2's temporary factory checks and legacy property lookups. Do not fork another eligibility list. L5.2 does not wait on this cleanup and its JIT tests do not replace M4.1 deployment proof.
- Retain M4 exporter safeguards. Cover single-output modulation, independently ranged fan-out, nested connections and multiple outputs with empty slots retaining their indices. Exercise linear xfader with multiple targets on one output. Keep the native xfader template order established in D.parity.1; reproduce compiler defects before fixes, never work around them.
- Expose one external Table to `math.table` as a waveshaper LUT. Preserve host ownership. Leave other data modes out of scope.

### Acceptance

- Compile generated cases, inspect dumps, check wiring, specialization and callback/slot identity, repeat DLL baselines and reject unsupported configurations without partial artifacts.
- Own the deferred standalone proof: use M5's CLI and differential harness for generated modulation fixtures and a known nonidentity LUT. Delete inputs, reload in a fresh process, supply assets only through declared slots and compare samples, timing, automation, reset and independent instances on MIR and interpreter against references. No handwritten substitute or compile-only sign-off.

## D.probes - D: Optional offline handwritten probe scenarios and CLI reports

- Use the existing input runner for numerical checks, not realtime benchmarks. Coordinate shared debugger behavior with `snex-interactive-graph`. This work is independent and not an export gate.
- Check `setResolvedBreakpoints()` and runtime filtering in `hi_snex/snex_interpreter/snex_Engine.cpp` for `breakOnHit` gates. `UriBreakpoint::Owner::sendUriBreakpointEvent()` in `hi_tools/hi_dev/UriLocation.cpp` needs a matching registered breakpoint for `Blink`. Check repeated delivery to a CLI listener.
- Exercise interpreter-only opt-in probe sites at `ContainerNodeBuilder::Helpers::defaultForwardInliner()` and `TemplateClassBuilder::VariadicHelpers::callEachMember()` immediately after each expanded child `process`, using the already evaluated argument. Distinguish shared locations by child index path and type; retain locations for display.
- Check site, sequence, dimensions and sample copies in `UriError` metadata before the next mutation, reusing typed inspection behind `Engine::dumpAtDebugLocation()` without a stop. For selected HSC traces, see `tools/api generator/scriptnode_enrichment/hsc/phase3/`.

### Acceptance

- Verify repeated `blinkOnHit` without suspension or stepping changes, ordinary breaks and combined hits.
- Two silent stereo blocks through add(0.25), multiply(2), clear must report 0.25, 0.5, 0 in order twice, with identical final audio when disabled.

## D.library-parity - Independently verify and extend DSP library parity

- After M4.1, continue wider parity under this existing ID. Refresh the [inventory](../snex-scriptnode-metadata/reference/C4.1-catalogue.csv) as needed, distinguishing registered types, working callbacks and verified composition. Apply the D.parity.2 three-way checks before admitting new generated cases. Wide coverage is not a prerequisite for D0 or the nine-control repair.
- Repair split with independent branch inputs, summed outputs and prepare-time scratch. Verify block and frame semantics before allowing generation.
- Expand wrappers, routing, data and modulation in tested increments. In `tools/snex_compiler/examples/scriptnode_reimpl/`, compare suitable nodes such as `core::gain` for smoothing, automation, prepare/reset and voice behavior.

### Acceptance

- Check split with variable block lengths, resets, events and no rendering allocations. Verify parallel summation against the Phase 5 regression oracle.

## Follow-ups - Unapproved

### Template alias proposal history

- Promoted to M4.alias before M4.1 to avoid inlining increasingly large types.
- Reproduced on MIR and the interpreter: with `#include <core>`, `template <int X> using Y = core::gain<X>; Y<1> gain;` fails with `X can't be resolved`. The concrete `using Y = core::gain<1>; Y gain;` succeeds. The equivalent DriveVolume base alias fails to resolve `NV`.
- Start with integer template parameters used by the generator. Inspect `ClassParser::parseStatement` and `BlockParser::parseUsingAlias`; defer dependent type resolution until specialization and preserve the underlying type's identity. No general C++ template expansion project or textual substitution.
- Acceptance: preserve the concrete control, exercise distinct specializations and invalid arguments, and compile the original idiom on both backends. Generate a named `DriveVolume` chain base using `UsingTemplate` where possible. Retain `wrap::fix`, parameter wiring, callback and smoothing checks, refresh the inspection dump and verify byte-identical DLL baselines. Discuss any unguarded C++ exporter impact first.

- D0: The maintainer saved the sample-accurate offline hise-cli sequence extension as a separate proposal.
