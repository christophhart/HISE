# snex-network-to-snob - one scriptnode network, one standalone processor

North Star: Compile visual or DSL-authored networks into standalone SNOBs that preserve the original DSP behavior.

Implement the full pipeline that allows a scriptnode network to be compiled as a JIT compiled SNOB.

`snex-network-to-snob` owns the handwritten execution proof, the compiler and library support it needs,
network-to-SNOB generation, differential verification and generator comparison. The current priority is D0,
not a general language rewrite.

## What the developer should be able to do

Target command (not an existing capability): `snex_compiler compile --input:MyNetwork.xml`. Produce
`MyNetwork.snob` with the network's real public interface. It must run after deleting the original XML and
source files, without a project DLL, live DspNetwork or duplicate external data holders. Host assets still
arrive through declared slots. Use the existing source-based SNOB format and runtime, not a frozen network,
second execution engine, new artifact format or live synchronization scheme.

```text
Network XML ------------------+
Graph DSL -> NetworkWriter ---+-> validated ValueTree -> ValueTreeBuilder
                                                         +-- CppDynamicLibrary -> existing DLL path
                                                         +-- JitCompiledInstance -> inherited wrapped SNEX + metadata
                                                                                 -> transformers -> SNOB exporter
```

A supported graph DSL input can supply the same tree. No DSL parser is required to deploy the result.
Handwritten SNEX must remain independently usable. Keep graph import debugging distinct from whole-network
compilation. The user should not have to request wrapping for network XML.

Portable MIR transport retirement is implemented, not a D prerequisite still to schedule. Keep native MIR
and the interpreter. Under `hi_snex/snex_snob/`, `SnobExporter.cpp` writes prepared source; `SnobArtifact.cpp`
enforces v9. `SnobRuntime.cpp` restores parameter enums, recompiles locally and compares interfaces. This
is not a replay of authoring context or pragma policy (open with `snex-snob-project-integration`, Q7).
Historical portable and v8 tests do not establish v9 interchange.

## Pick up at D0 - one controlled experiment

1. Capture the reference network ValueTree and render, preferably serial gain -> tanh -> gain with independent
   Drive and Volume. Confirm actual support first; document any equivalent substitute. The non-HQ branch in
   `tools/snex_compiler/graph_tests/GraphDemo.snex` has fixed gains, not a complete reference fixture.
   Have the maintainer render the interpreted network in HISE or supply a captured reference.
2. Write the equivalent wrapped SNEX with real constructor-bound parameters. Use the minimum D fixes needed
   for this fixture. Compile at O3, reload one artifact in a fresh process without the originals, and render.
   Record the handwritten result separately. No dummy parameter namespace or simulated setter path.
3. Compare the public interface, mono/stereo samples, defaults, control independence, automation across block
   boundaries, events, callback order, state and reset. Match inputs, channel layout, initial state and block
   partitions. Record the exact schedule and failures; use exact results where appropriate and document
   tolerances otherwise. Keep the interpreted runner out of the SNOB consumer. Hand off
   this proof for editor UX reassessment. D0 closes on the handwritten proof, not on completion of E.
4. Carry that same fixture into E. The generated proof is a separate result and the handover to R. Never
   make D0 depend on E while E waits for D0. D phases 1-3 can supply fixes throughout D0; the full D matrix,
   independent probes and wide library coverage are not prerequisites for starting it.

Optimize for one correct path. Real defects need a focused regression and a fix in the owning subsystem.
Reserve `HISE_DSL_EXPERIMENTAL` for exceptional temporary shortcuts only. Document the limitation and
replacement in a code comment, preserve a safe disabled path and real feature guards, and report each shortcut
and the unguarded baseline to R. Keep general fixes and tests outside that switch. No exceptions for incorrect
sound, realtime allocation, lifetime or ABI safety.

## D0.1 - what has already changed

Windows x64 Debug CLI O3 probes ran serial/nested chains, `get<I>()`, named setters, mixed native/SNEX
children and basic `wrap::fix` and `wrap::frame` with a temporary `parameter::empty` stub. Ordinary derived
lookup worked; template lookup failed even with a plain base, and `NV` failed in bases but worked in members.
D0.1 supersedes those failures, missing registration and text-based discovery, not all verification.

- Under `tools/snex_playground/test_files/inheritance/`, `template_base_methods.h` covers two specializations;
  `template_native_chain.h` and `template_native_chain_block.h` use real `<parameter>` and `parameter::empty`
  with add/mul children. `template_plain_parameter.h` binds a native child in a template constructor; two
  instances retain separate targets across frames. Indexed setters resolve by registered index.
  `template_root_constructor.h` covers stack construction and distinct specializations. The suite exercises
  ordinary, fixed and dependent bases, inherited `get<I>()` and `setParameter<P>()`,
  implicit/explicit receivers and named writes via child references. `template_parameter_list.h` exercises two
  controls on distinct add children in add/mul/add frames. List and container access share checked compile-time
  indexing. D0.1 reports direct `list.call<P>()`, invalid indices and the frame fixture passing on both backends.
- Default construction schedules bases, owned members and then handwritten bodies. Successful steps unwind
  in reverse. Native placements run in C++. `native-root-lifetime` covers partial failure, shared roots and
  replay. Each body resolves against its concrete receiver. This does not give arbitrary MIR exception
  unwinding or parameterized root constructors.
- Effective callback and static property discovery uses a declaration-only specialization. The test
  `Channel wrappers: inherited native chain` in `hi_snex/unit_test/snex_jit_SnexComplexTests.cpp` exercises
  a bound setter and stereo frames on MIR and interpreter. In `tools/snex_compiler/test_cli_additions.py`,
  `test_wrapped_inherited_chain` uses O3 `--wrap-node` with and without `--poly`. The empty derived body
  inherits one `math::add<NV>` child with `parameter::empty`. Only the last poly
  artifact is validated after source deletion, comparing callbacks and properties, not audio. The checkpoint
  also reports reset override coverage.
- The checkpoint reports macOS Debug 989 playground, 9 focused CLI and 50 LSP passes. These are historical
  reports, not a run in this migration. No matched gain/tanh/gain deployment result was established. The
  split discrepancy below is independent of inheritance progress.

## D - language and library hardening

Use the numbered phases as coverage groups, not a demand to replay unchecked boxes. Reproduce remaining gaps
before editing. Paths beginning `snex_` in this section are relative to `hi_snex/`.

**Phase 1: simple public non-virtual inheritance.** Check dependent base arguments through specialization,
namespace isolation, overload and receiver resolution, inherited calls inside and outside the class, `this->`,
overrides and constructor order. Verify alignment, reverse teardown, failed construction and independent
state in interpreter and MIR. Exercise a derived chain inheriting `process` without redeclaring it, first
with a fixed child then with `NV` propagated. No general C++ inheritance or vtables. Start at
`snex_parser/snex_jit_ClassParser.cpp`, `snex_jit/snex_jit_OperationsTemplates.*`,
`snex_jit/snex_jit_OperationsFunction.cpp` and `snex_core/snex_jit_ComplexTypeLibrary.*`.

Regression traps: template arguments must be visible when parsing bases. Compare ordinary `ClassStatement`
with `TemplateDefinition`: carry symbolic bases through declaration and resolve per concrete namespace,
never mutate shared definitions. Check cleanup after compilation errors too. Isolate lookup with `math::add<1>`
before testing both voice modes of this stereo block shape (no derived `process`):

```cpp
template <int NV> struct MyClass: public container::chain<
    parameter::empty, math::add<NV>, math::add<NV>> {};
MyClass<1> instance;
void process(ProcessData<2>& data) { instance.process(data); }
```

**Phase 2: effective wrapped callbacks.** Inspect `ScriptnodeCallbacks` in `snex_library/snex_ExternalObjects.cpp`,
`snex_public/snex_jit_FunctionData.*` and `snex_cpp_builder/snex_jit_SnexCppConverter.cpp`. Resolve mono,
stereo and dynamic block/frame callbacks, prepare, reset, events, modulation, slots, parameter templates and
static properties without a second executable instance. Test overrides, omissions, wrapped and raw inputs,
`--wrap-node`, `--poly`, ABI and reload. In `ScriptnodeCallbacks::createCodeTransformer()` include inherited
native and generated methods from the resolved type, not `code.contains()` or the IDE diagnostic tree.
Check `process` / `processFrame` pairs, no phantom or duplicate callbacks, specialization interface invariance
and realtime checks.

**Phase 3: persistent bindings.** Use `snex_library/snex_jit_{Parameter,Container,Wrapper}TypeLibrary.*`,
`snex_library/snex_jit_NodeLibrary.cpp`, `snex_library/snex_ExternalObjects.cpp` and
`hi_dsp_library/node_api/helpers/{NativeNodeFunctionMap,parameter}.*`. Check `ParameterLibraryBuilder`
through normal includes and resolved libraries, including container/wrapper dependencies, `plain` and `list`.
Keep named native setters alongside `setParameter<P>(double)`. Test sparse and reordered `createParameters()`
indices: resolve constant P by registered index, not vector position. Reject invalid indices and types.
Bind an instance-owned target pointer/reference after child construction, before defaults. Resolve type and
setter statically where possible; no graph analysis required. Never serialize addresses or reconnect on each
prepare/reset. Cover nested paths, wrapper unwrapping, repeated types, fan-out and separate instances.
Verify parameter chains, unscaled/normalized ranges, inversion, skew, step, expressions and bypass
incrementally. Reject unsupported conversions rather than defaulting to identity.
Check `wrap::mod` conditional updates and callback order across events, reset, block and frame.
Local send/receive is not a host runtime target. D exit: handwritten nested access and real stereo automation
survive source-free O3 reload. Use supported equivalents of B fixtures before shared generation; structural
round trips of the 15 recipes are not DSP evidence. Feed scaling discrepancies back to B6.5.

## E - from validated network to artifact

**Phase 4: eligibility and generation.** Start in `hi_snex/snex_cpp_builder/snex_jit_ValueTreeBuilder.cpp`
(`rebuild`, `getGlueCode`), alongside `snex_jit_CppBuilder.*` and `snex_jit_SnexCppConverter.*`. The existing
JIT `wrap::node` alias is not the desired implementation. `hi_dsp_library/dsl/dsl_Compiler.cpp` can yield a
network; its longer path still reports missing SNEX generation. Do not treat either as a completed exporter.
Use `hi_backend/snex_workbench/WorkbenchProcessor.cpp` as an export reference only, never a CLI dependency.
Audit `CustomNodeProperties` and backend-only providers. Do not route deployment through `JitCompiledNode`
or `ValueTreeCodeProvider`. Account for `hi_snex/snex_components/snex_WorkbenchData.cpp` builder use before
cleanup; preserve `TemplateClassBuilder`, high-level inliners, both builder formats and reusable DSP libraries.

- Validate network schema, root, IDs, paths and connections. Audit headless availability of node properties,
  channels, voices and ranges. Preflight every node, wrapper and connection against bindings and verified
  semantics. Collect network path, node ID, factory ID and reason per failure. Never silently
  skip, reorder or publish partial output. Do not change DLL eligibility.
- Reject unverified semantics: initially split, clone, Faust, embedded SNEX, unbound third-party nodes,
  global cables, host runtime targets and unsupported containers, routes, wrappers or data modes. Assume no
  host connection callback. Embedded SNEX would require closed source dependencies and safe namespacing.
  Reject unsupported embedded resources. Keep per-type slot indices and embedded vs external ownership;
  no hidden file dependencies or authoring data required at load time.
- Share traversal, type declarations, connection paths, ranges, defaults, channel calculations and slots
  with C++ export. Emit deterministic includes and `template <int NV> struct MyNetwork : public ...` with
  constructor wiring and only necessary overrides. Containers own processing. Transformers emit the root
  instance and free entry points. Do not generate a second callback traversal. Use `1` or
  `NUM_POLYPHONIC_VOICES` for voice specialization; forward NV only where appropriate. Preserve fixed mono
  children, per-voice state and independent wrapper channel counts. No runtime macro for the public interface.
- Emit nested types and legal SNEX methods in child order, not C++ helpers `getT`, `connectT`, `getParameterT`
  or `setParameterT`. Illustrative constructor target, not a passing fixture: with `<container>`, `<parameter>`,
  `<wrap>` and `<math>`, derive from the following chain and let the transformer emit the instance as above:

  ```cpp
  template <int NV> struct MyNetwork: public container::chain<
      parameter::plain<math::add<NV>, 0>, wrap::fix<2, math::add<NV>>, math::mul<NV>>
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

- Pass parameter PODs and node properties directly, preserving order, IDs, ranges, defaults, channels, tail,
  events, modulation and slots. Check callback ABI. No generated-text scraping, metadata struct round trip
  or additional XML sidecar. Compare representative DLL output before and after the shared builder change.

**Phase 5: CLI and differential proof.** Shared command handling now lives under `hi_snex/snex_cli/` in
`snex_CommandLineRunner.cpp` and `snex_CommandLineHelpers.cpp`, not the old tool source path. Support normal
and explicit output names, O3, structured diagnostics, eligibility/compile validation, fixture rendering and
an opt-in generated-source dump. Distinguish network XML from sibling parameter XML. Preserve ordinary source,
sidecar and SNOB handling; never consume the network as its own parameter sidecar. Inspection must not require
original XML. Exercise `compile`, `validate` (eligibility and compiler diagnostics) and `process` (rendering)
in `tools/snex_compiler/test_cli_additions.py`. Require negative fixtures for every rejected feature and
interface mismatch, with actionable diagnostics and no partial artifact.

- Repeat D0 with generated output. Compare the same block partitions, events, automation, external data,
  defaults, timing, modulation, state and reset. Compare samples, not peaks. Include equivalent DSL trees
  where supported. Add nested chains, repeated types, fan-out, mixed native/handwritten and negative cases.
- Regression oracle: 513 stereo samples of silence, Amount event at sample 128. At `v = 0.25`, serial
  add(v) then multiply(2*v) yields 0.125. Parallel branches should sum to 0.25. Assert the transition sample.
  The old split probe returned 0.125. Reject split until block and frame semantics are verified.
- Delete temporary input files, reload in a fresh process, check independent instances and voice isolation.
  Sequential scenario restoration in `hi_snex/snex_cli/snex_Scenarios.cpp` is neither DSP reset nor proof of
  simultaneous isolation. Record ordinary project SNOB use, Debug/Release and platform exchange separately.
  Do not infer them from CLI checks.
  Use only permitted Debug compiler and playground workflows. HISE builds/tests, Release builds and live
  host acceptance belong to the maintainer. Hand the generated comparison and residual risks to `snex` for R.

## Independent work and handovers

**D offline probes (optional):** own handwritten scenarios and CLI reports; `snex-interactive-graph` owns
shared debugger behavior. Use the existing input runner for numerical checks, not realtime benchmarks.
No probe nodes, DSL syntax, separate trace runtime, XML, MIR or SNOB changes. Not an export gate.

1. Check both `setResolvedBreakpoints()` and runtime filtering in `hi_snex/snex_interpreter/snex_Engine.cpp`
   for `breakOnHit` gates. Verify repeated `blinkOnHit` without suspension or stepping changes, ordinary
   breaks and combined hits. `UriBreakpoint::Owner::sendUriBreakpointEvent()` in `hi_tools/hi_dev/UriLocation.cpp`
   needs a matching registered breakpoint for `Blink`. Check repeated delivery to a CLI listener.
2. Opt in only at interpreter compilation. At `ContainerNodeBuilder::Helpers::defaultForwardInliner()` and
   `TemplateClassBuilder::VariadicHelpers::callEachMember()` probe immediately after each expanded child
   `process` using the already evaluated argument. No duplicate side effects, constructor or fan-out probes.
   Distinguish shared source locations by child index path and type; retain locations for display.
3. Attach site, sequence, dimensions and sample copies to `UriError` metadata before the next mutation.
   Offline allocation is fine. Reuse typed inspection behind `Engine::dumpAtDebugLocation()` without a stop.
   Two silent stereo blocks through add(0.25), multiply(2), clear must report 0.25, 0.5, 0 in order twice,
   with identical final audio when disabled. For selected HSC traces, see
   `tools/api generator/scriptnode_enrichment/hsc/phase3/`.

**Other handovers:**
- **Independent library parity:** inventory nodes, wrappers and exclusions. Distinguish registered types,
  working callbacks and verified composition. The old split probe used the same serial inliner as chain.
  Repair split with independent branch inputs, summed outputs and prepare-time scratch. Check variable block
  lengths, resets, events and no rendering allocations. Expand wrappers, routing, data and modulation in
  tested increments. In `tools/snex_compiler/examples/scriptnode_reimpl/`, compare suitable nodes such as
  `core::gain` for smoothing, automation, prepare/reset and voice behavior. Keep complex infrastructure such
  as convolution tail rendering in C++. Clone and host-specific integrations can remain unsupported.
- **F:** once E can be measured, compare direct templates and a DSL target on readability, diagnostics,
  semantic parity and maintenance. Supply evidence to `snex` for the decision. Retaining templates is valid.
  F does not block R. `snex` owns R and release review, not a second implementation of D/E.
- `related` -> `snex-graph-dsl` (project level, register once both projects exist). XML and DSL output
  converge on the same ValueTree. Compare equivalent fixtures in E, but do not require new DSL work to
  compile XML. This is not a `requires` edge. `snex-scriptnode-metadata` supplies structural facts.
  Neither full C5 nor J is required. `snex-snob-project-integration` owns host deployment and trust;
  `snex-mir-instance-pointers` owns reusable programs. Neither project must finish before this proof.
  Coordinate builder retention with `snex-workbench-retirement`; do not resurrect legacy freeze or UI paths.

## Document relationships to register after initialization

Project-level intentions, with paths relative to the repository. No relationship is registered by this file.

- `maintains` [tools/snex_compiler/README.md](../../../../tools/snex_compiler/README.md) for network XML commands,
  generated-source inspection and diagnostics as they land. Do not present the target command as implemented.
- `maintains` [guidelines/snex/runtime.md](../../../../guidelines/snex/runtime.md) for changes to wrapped network
  creation, callback binding and lifetime, not unrelated session behavior.
- `references` [guidelines/snex/snob-format.md](../../../../guidelines/snex/snob-format.md) for artifact compatibility.
- `references` [guidelines/snex/graph-pipeline.md](../../../../guidelines/snex/graph-pipeline.md) for tree semantics.
- `references` [guidelines/snex/graph-dsl.md](../../../../guidelines/snex/graph-dsl.md) for authored fixtures.
- `references` [tools/snex_playground/README.md](../../../../tools/snex_playground/README.md) for regression workflows.

Migration evidence, not execution dependencies:
[network plan](../../migration_payload/SCRIPTNODE_NETWORK_TO_SNOB_PLAN.md),
[roadmap](../../migration_payload/SNEX_META_PLAN.md), [architecture](../ARCHITECTURE.md),
[inventory](../INVENTORY.md) and [claim checks](../CLAIM_RESEARCH.md) (especially Q2, Q3 and Q7).
