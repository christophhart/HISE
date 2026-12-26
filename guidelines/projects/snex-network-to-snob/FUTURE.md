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

## M2 - D: Verify effective wrapped callbacks and properties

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

## M4 - E: Validate network eligibility and generate wrapped SNEX

### Interview progress
- Review: Guard JIT emission explicitly; preserve non-JIT behavior, with no legacy JIT compatibility obligation. Discuss unguarded C++ exporter impacts first. Capture permanent byte-exact DLL baselines and rejection behavior before edits. M4 uses an explicit allowlist, DriveVolume, nested chains, range conversions and public fan-out. M4.1 adds single and multiple modulation outputs, xfader template parsing and one external math.table LUT before M5.
<!-- end interview progress -->


- Start in `hi_snex/snex_cpp_builder/snex_jit_ValueTreeBuilder.cpp` (`rebuild`, `getGlueCode`), alongside `snex_jit_CppBuilder.*` and `snex_jit_SnexCppConverter.*`. Audit `CustomNodeProperties`, backend-only providers and headless availability of node properties, channels, voices and ranges. Account for builder use in `hi_snex/snex_components/snex_WorkbenchData.cpp` before cleanup.
- Validate schema, root, IDs, paths and connections. Preflight every node, wrapper and connection against bindings and verified semantics. Collect network path, node ID, factory ID and reason per failure.
- Share traversal, type declarations, connection paths, ranges, defaults, channel calculations and slots with C++ export. Emit deterministic includes, nested types and legal SNEX methods in child order, constructor wiring and only necessary overrides.
- Carry the D0 fixture into generation. The illustrative target uses `<container>`, `<parameter>`, `<wrap>` and `<math>` with `template <int NV> struct MyNetwork: public container::chain<parameter::plain<math::add<NV>, 0>, wrap::fix<2, math::add<NV>>, math::mul<NV>>`. In `MyNetwork()`, obtain `auto& add = this->get<0>();` and `auto& multiply = this->get<1>();`, then emit `this->getParameter<0>().connect<0>(add);` and `multiply.setParameter<0>(0.5);`. This is not a passing fixture.
- Pass parameter PODs and node properties directly, preserving order, IDs, ranges, defaults, channels, tail, events, modulation and slots.

### Acceptance

- Check callback ABI and compare representative DLL output before and after the shared builder change without changing DLL eligibility.
- Reject unverified semantics and unsupported embedded resources with actionable diagnostics; never silently skip, reorder or publish partial output.

- Before builder edits retain byte-exact DLL headers for DriveVolume and a nested ranged chain, plus a stable rejection case. Backend verification stays with the maintainer. Only opt in for `Format::JitCompiledInstance`; no legacy JIT compatibility required. Discuss any unguarded C++ exporter impact before implementation.
- Use an explicit allowlist until the metadata scheme matures. Cover nested chains, independent target ranges and public fan-out. Reject split, modulation and data modes not yet verified.

- Sync progress: archive - [History](HISTORY.md#m4---e-validate-network-eligibility-and-generate-wrapped-snex)

- Sync progress: Maintainer confirmed the inherited setter diagnostic fix works in Zed.

- Sync progress: DriveVolume parity pass is complete. NestedRanges JIT generation, range conversions, public fan-out and remaining eligibility coverage are outstanding. Generated standalone deployment and reload remain M5 checks.

- Sync progress: Headless voice specialization remains a concern: eligible leaves currently receive NV unconditionally, and the playground DLL baseline lacks the fully initialized production node property registry.

- Sync progress: Maintainer saved the templated using declarations follow-up as a separate proposal. It remains proposed, not an approved milestone.

## M4.1 - E: Generate modulation connections and external table forwarding

- Retain M4 exporter safeguards. Cover single-output modulation, independently ranged fan-out, nested connections and multiple outputs with empty slots retaining their indices.
- Exercise `control::xfader<fader_logic::linear, parameter::list<...>>` with multiple targets on one output. Reproduce parser defects with the idiomatic template and fix them at source.
- Expose and forward one external Table to `math.table` as a waveshaper LUT. Leave full data coverage to production work.

### Acceptance

- Compile generated cases and check wiring, template specialization and table callback/slot identity. Repeat DLL baselines. M5 verifies generated standalone behavior with a known LUT and modulation fixtures.

## M5 - E: Deliver network CLI commands and generated differential proof

- Implement network handling in `hi_snex/snex_cli/snex_CommandLineRunner.cpp` and `hi_snex/snex_cli/snex_CommandLineHelpers.cpp`, not the old tool source path. Support normal and explicit output names, O3, structured diagnostics, eligibility/compile validation, fixture rendering and an opt-in generated-source dump.
- Distinguish network XML from sibling parameter XML. Preserve ordinary source, sidecar and SNOB handling; never consume the network as its own parameter sidecar. Inspection must not require original XML.
- Exercise `compile`, `validate` for eligibility and compiler diagnostics, and `process` for rendering in `tools/snex_compiler/test_cli_additions.py`.
- Repeat D0 with generated output and record it as a separate result. Include equivalent DSL trees where supported, nested chains, repeated types, fan-out, mixed native/handwritten cases and negative fixtures.
- Investigation idea for mixed sources, not an XML acceptance requirement: when the original source is available, replace only the selected `#graph` block with generated wrapped SNEX and its resolved network `#parameters`. Preserve custom nodes, their own `#parameters`, helpers, includes and comments verbatim where safe. Check preprocessing, owner IDs, ordering and closed dependencies before relying on this. Compare `snex-graph-dsl#M1` and `#B.offline` for source preservation.
- Record ordinary project SNOB use, Debug/Release and platform exchange separately from CLI checks. Hand the generated comparison and residual risks to `snex` for R.

### Acceptance

- CLI preparation can overlap generation. M5 acceptance requires M4 generated output for the D0 fixture and M4.1 modulation and table cases, not handwritten substitutes.
- Include a negative fixture for each rejected feature and each interface mismatch. Assert an actionable diagnostic and no partial artifact for every case.
- Compare samples, not peaks, using the same D0 block partitions, events, automation, external data, defaults, timing, modulation, state and reset.
- Regression oracle: 513 stereo samples of silence, Amount event at sample 128. At `v = 0.25`, serial add(v) then multiply(2*v) yields 0.125; parallel branches should sum to 0.25. Assert the transition sample. Reject split until block and frame semantics are verified.
- Delete temporary input files, reload in a fresh process and verify independent instances and voice isolation. Sequential scenario restoration in `hi_snex/snex_cli/snex_Scenarios.cpp` is neither DSP reset nor proof of simultaneous isolation.

## D.probes - D: Optional offline handwritten probe scenarios and CLI reports

- Use the existing input runner for numerical checks, not realtime benchmarks. Coordinate shared debugger behavior with `snex-interactive-graph`. This work is independent and not an export gate.
- Check `setResolvedBreakpoints()` and runtime filtering in `hi_snex/snex_interpreter/snex_Engine.cpp` for `breakOnHit` gates. `UriBreakpoint::Owner::sendUriBreakpointEvent()` in `hi_tools/hi_dev/UriLocation.cpp` needs a matching registered breakpoint for `Blink`. Check repeated delivery to a CLI listener.
- Exercise interpreter-only opt-in probe sites at `ContainerNodeBuilder::Helpers::defaultForwardInliner()` and `TemplateClassBuilder::VariadicHelpers::callEachMember()` immediately after each expanded child `process`, using the already evaluated argument. Distinguish shared locations by child index path and type; retain locations for display.
- Check site, sequence, dimensions and sample copies in `UriError` metadata before the next mutation, reusing typed inspection behind `Engine::dumpAtDebugLocation()` without a stop. For selected HSC traces, see `tools/api generator/scriptnode_enrichment/hsc/phase3/`.

### Acceptance

- Verify repeated `blinkOnHit` without suspension or stepping changes, ordinary breaks and combined hits.
- Two silent stereo blocks through add(0.25), multiply(2), clear must report 0.25, 0.5, 0 in order twice, with identical final audio when disabled.

## D.library-parity - Independently verify and extend DSP library parity

- Inventory nodes, wrappers and exclusions, distinguishing registered types, working callbacks and verified composition. Wide coverage is not a prerequisite for D0.
- Repair split with independent branch inputs, summed outputs and prepare-time scratch. Verify block and frame semantics before allowing generation.
- Expand wrappers, routing, data and modulation in tested increments. In `tools/snex_compiler/examples/scriptnode_reimpl/`, compare suitable nodes such as `core::gain` for smoothing, automation, prepare/reset and voice behavior.

### Acceptance

- Check split with variable block lengths, resets, events and no rendering allocations. Verify parallel summation against the Phase 5 regression oracle.

## F - Compare direct template generation with a DSL target

- Use the measured E comparison from M5 as the baseline. Compare direct templates and a DSL target on readability, diagnostics, semantic parity and maintenance.
- Supply evidence to `snex` for the decision. Retaining templates is valid; F does not block R.


## Follow-ups - Unapproved

### Proposed M4.alias - Support templated using declarations before M4.1

- Proposed order: M4 -> M4.alias -> M4.1. Keep M4 on its current path. Before adding multi-output wiring, let SNEX reuse the named template structure of the C++ generator instead of inlining increasingly large base types because of a parser limitation.
- Reproduced on MIR and the interpreter: with `#include <core>`, `template <int X> using Y = core::gain<X>; Y<1> gain;` fails with `X can't be resolved`. The concrete `using Y = core::gain<1>; Y gain;` succeeds. The equivalent DriveVolume base alias fails to resolve `NV`.
- Start with integer template parameters used by the generator. Inspect `ClassParser::parseStatement` and `BlockParser::parseUsingAlias`; defer dependent type resolution until specialization and preserve the underlying type's identity. No general C++ template expansion project or textual substitution.
- Acceptance: preserve the concrete control, exercise distinct specializations and invalid arguments, and compile the original idiom on both backends. Generate a named `DriveVolume` chain base using `UsingTemplate` where possible. Retain `wrap::fix`, parameter wiring, callback and smoothing checks, refresh the inspection dump and verify byte-identical DLL baselines. Discuss any unguarded C++ exporter impact first.

- D0: The maintainer saved the sample-accurate offline hise-cli sequence extension as a separate proposal.
