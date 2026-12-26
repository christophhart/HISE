# History - snex-network-to-snob

### Source-reported history

- Portable MIR transport retirement is implemented, not a D prerequisite to schedule. Historical portable and v8 tests do not establish v9 interchange.
- D and E are umbrella labels. D0 is the current priority; numbered D phases are coverage groups rather than a sequence of unchecked work to replay. E carries the handwritten fixture into a separate generated proof.
- Migration evidence, not execution dependencies: [network plan](../../../hi_snex/development_plans/migration_payload/SCRIPTNODE_NETWORK_TO_SNOB_PLAN.md), [roadmap](../../../hi_snex/development_plans/migration_payload/SNEX_META_PLAN.md), [architecture](../../../hi_snex/development_plans/migration/ARCHITECTURE.md), [inventory](../../../hi_snex/development_plans/migration/INVENTORY.md) and [claim checks](../../../hi_snex/development_plans/migration/CLAIM_RESEARCH.md), especially Q2, Q3 and Q7.

## D0 - Prove handwritten network execution and standalone deployment

D0.1 established narrower compiler and wrapper behavior, not a matched gain/tanh/gain deployment result.

- archive: Created tools/snex_compiler/graph_tests/DriveVolume.snex and handwritten/DriveVolume.snex using native core::gain, math::tanh and core::gain with constructor-bound controls. Drive ranges from -24 to +24 dB (default +6), Volume from -24 to 0 dB (default -6), with 10 ms smoothing. Reference XML structure and connections were verified.

- archive: Fixed CLI application of declared parameter defaults before preparation and compiler scope leakage after failed declaration parsing. Both JIT and SNOB initially produced identical but incorrect unity-gain startup audio. All 11 focused CLI regressions passed.

- archive: Handwritten DriveVolume passed O3 JIT, SNEX interpreter and fresh-process source-free SNOB rendering for mono and stereo at block sizes 1, 64 and 128. Independent automation, defaults, smoothing, initial reset, listener order and mathematical reference checks passed. The comparison schedule is documented in tools/snex_compiler/README.md.

- archive: Interpreted HISE DriveVolume matched standalone O3 SNOB within tolerance across 2049 mono and 4098 stereo samples. Maximum errors were 1.04e-7 and 1.15e-7 respectively. Used DspNetwork.processBlock() with sample-accurate splitting because createTest() returned empty buffers. This comparison did not verify MIDI delivery.

- implemented: Handwritten proof delivered for maintainer review. Mid-stream reset and smoothing, MIDI forwarding with nonzero release velocity, generic mono/stereo callbacks and source-free O3 reload passed. Reported 993 playground and 8 focused CLI passes. Maintainer acceptance remains pending.

- accepted: Maintainer signed off handwritten standalone network execution and deployment. Generated network proof remains M5.

- Start with one controlled experiment. Capture the reference network ValueTree and render, preferably serial gain -> tanh -> gain with independent Drive and Volume. Confirm actual support and document any equivalent substitute. `tools/snex_compiler/graph_tests/GraphDemo.snex` has fixed gains in its non-HQ branch and is not a complete fixture.
- Obtain an interpreted HISE render from the maintainer or a captured reference. Keep the interpreted runner out of the SNOB consumer.
- Write equivalent wrapped SNEX with real constructor-bound parameters. Use only the D fixes needed for this fixture; no dummy parameter namespace or simulated setter path. Compile at O3, reload one artifact in a fresh process without the originals, and render.
- Record the handwritten result, exact comparison schedule, failures and tolerances separately from the later generated result. Hand off this proof for editor UX reassessment.
- Use Phases 1-3 for fixes throughout the experiment. Do not wait for the full D matrix, optional probes, wide library coverage or E.

### Acceptance

- Match inputs, channel layout, initial state and block partitions between reference and handwritten renders.
- Compare public interface, mono/stereo samples, defaults, independent controls, automation across block boundaries, events, callback order, state and reset. Require exact results where appropriate and document other tolerances.
- Establish the handwritten source-free O3 proof independently of generation.


- Sync progress: Handwritten DriveVolume O3 compilation passed in both voice modes and exported Drive and Volume correctly. 21 playground graph tests and 5 focused CLI tests passed. Reference audio comparison, automation, reset and fresh-process source-free SNOB reload remain unverified.

## D0.1 - Establish inherited chains, constructor bindings and resolved callback discovery

- Earlier Windows x64 Debug CLI O3 probes ran serial/nested chains, `get<I>()`, named setters, mixed native/SNEX children and basic `wrap::fix` and `wrap::frame` with a temporary `parameter::empty` stub. Ordinary derived lookup worked; template lookup failed even with a plain base, and `NV` failed in bases but worked in members. D0.1 superseded those failures, missing registration and text-based discovery.
- Under `tools/snex_playground/test_files/inheritance/`, `template_base_methods.h` covers two specializations; `template_native_chain.h` and `template_native_chain_block.h` use real `<parameter>` and `parameter::empty` with add/mul children. `template_plain_parameter.h` binds a native child in a template constructor and keeps two instances' targets separate across frames. `template_root_constructor.h` covers stack construction and distinct specializations.
- The suite covers ordinary, fixed and dependent bases, inherited `get<I>()` and `setParameter<P>()`, implicit/explicit receivers and named writes via child references. `template_parameter_list.h` exercises two controls on distinct add children in add/mul/add frames. Direct `list.call<P>()`, invalid indices and the frame fixture reportedly passed on both backends.
- `native-root-lifetime` covers partial failure, shared roots and replay. `Channel wrappers: inherited native chain` in `hi_snex/unit_test/snex_jit_SnexComplexTests.cpp` exercises a bound setter and stereo frames on MIR and interpreter. Reset override coverage was also reported.
- `test_wrapped_inherited_chain` in `tools/snex_compiler/test_cli_additions.py` uses O3 `--wrap-node` with and without `--poly`. Its empty derived body inherits one `math::add<NV>` child with `parameter::empty`.
- The checkpoint reports macOS Debug 989 playground, 9 focused CLI and 50 LSP passes. These are historical reports, not migration reruns.

## M4 - E: Validate network eligibility and generate wrapped SNEX

The existing JIT `wrap::node` alias is not the desired implementation. `hi_dsp_library/dsl/dsl_Compiler.cpp` can yield a network, but its longer path still reports missing SNEX generation. Neither establishes a completed exporter.

- archive: Captured permanent DriveVolume and NestedRanges DLL headers and MissingClass rejection fixtures in tools/snex_playground/network_fixtures/.

- archive: Added checked NamespacedIdentifier leaf and parent comparisons, migrated ValueTreeBuilder component comparisons and corrected routing::public_mod_target construction with fromString(). Direct id access elsewhere remains unchecked.

- archive: Removed FactoryIds::matches() and restored full-name and structural comparisons. All 995 playground tests passed, including byte-exact DLL regressions.

- archive: Implemented guarded JitCompiledInstance generation for DriveVolume with eligibility diagnostics, parameter wiring, child defaults, channel metadata and inherited callbacks. MIR and interpreter execution, stereo smoothing, invalid network rejection and DLL regressions passed.

- archive: Restored shared parseFixChannel() generation and wrap::fix for DriveVolume. Mono and stereo regressions cover channel specialization and parameter access through the wrapper. Documented the invariant in runtime.md.

- archive: Restored automatic DriveVolume.snex inspection dumps when generated output changes.

- archive: Shared parameter construction, root and constructor emission, named child references, explicit this-> access, connection resolution, defaults, comments and static properties with C++ generation. Non-default tail and silence properties passed on both backends using production transformers.

- archive: Replaced separate parameter POD handoff with generated #parameters and symbolic connections and constructor defaults. Both backends passed without host setters. Reordered parameters, fractional defaults and invalid or reserved identifiers were checked.

- archive: Added C++ Parameters constants and shared qualified root parameter expressions. Child setters and nested connections retain numeric indices. Updated DLL golden headers; 998 playground tests passed including collisions and nested index isolation. Production DLL compilation remains unverified.

- archive: Fixed LSP inherited setter discovery by supplying standard compiler preprocessor definitions. Generated and handwritten DriveVolume reported no diagnostics; missing setters remain rejected. 51 LSP tests, 998 playground tests and the inherited parameter CLI regression passed.

- accepted: Maintainer signed off M4. Generated alias adoption next; standalone reload proof remains M5.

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


- Sync progress: Maintainer confirmed the inherited setter diagnostic fix works in Zed.

- Signed off: DriveVolume and NestedRanges pass on both backends, including five fan-out positions with normalised and non-normalised sources. Fixed chain dispatch and dependent type identity. Added inverted range macros. 1002 playground tests passed; both fixtures clean in LSP, NestedRanges compiled at O3. XML supports linear ranges only. Standalone deployment and reload remain M5 checks.

- Sync progress: Headless voice specialization remains a concern: eligible leaves currently receive NV unconditionally, and the playground DLL baseline lacks the fully initialized production node property registry.

## D.library-parity - Independently verify and extend DSP library parity

The old split probe used the same serial inliner as chain and returned 0.125 instead of the expected parallel 0.25. This discrepancy is independent of inheritance progress.


## M2 - D: Verify effective wrapped callbacks and properties

- archive: Fixed parameter validation in snex_jit_SourceAnalysis.cpp to discover inherited setters through declaration-only specialization. Added regression/inherited_parameter_callback.h; reproduced the missing setter on the interpreter before the fix and passed on interpreter and MIR afterward. Invalid setter signatures remain rejected. Updated compiler README and runtime documentation.

- archive: Unified SNEX_NODE and DECLARE_NODE with compatibility retained, removed mandatory setters for parameterless nodes, and fixed generic child channel handling and callback template deduction and instantiation. Generic mono/stereo callbacks passed without explicit overloads.

- archive: Registered native isNoteOff(), added 31 event-local methods and event constants, and fixed MIR sign extension for negative native integer returns exposed by getGain(). Host-dependent HiseScript operations remain excluded from standalone bindings.


## M4.alias - Support templated using declarations and adopt generated aliases

- accepted: Support templated using declarations and adopt generated aliases

### Interview progress
- Review: Maintainer answers 1B, 2A, 3B (conditional), 4A. Support fixed-arity int and typename lists with mixed, repeated and reordered forwarding. Parse scoped dependent targets and substitute structurally into normal target instantiation, preserving canonical identity. Support global and nested namespace declarations and qualified references. Include struct-local template aliases capturing enclosing parameters if manageable using the same machinery; flag substantial extra scope before proceeding. Function-block template declarations were not part of Q3. Restore shared UsingTemplate emission, formatting, deduplication and helper namespaces while keeping the public wrapped SNEX root and byte-exact DLL output. No defaults, packs or dependent arithmetic required. Start with failing regressions, then verify both backends, diagnostics, fixture dumps and DLL baselines.
<!-- end interview progress -->


- Use the [maintainer proposal](reference/template-using-alias.md) for coverage and open questions. Audit actual C++ generator uses before deciding the supported subset.
- Reproduce `template <int X> using Y = core::gain<X>; Y<1> gain;` on both backends. Inspect ClassParser and BlockParser. Preserve the underlying type's identity and defer dependent resolution until specialization, without textual substitution.

### Acceptance

- Verify concrete aliases, distinct specializations, composition, inheritance and invalid arguments. Reuse UsingTemplate for DriveVolume and NestedRanges. Preserve channel constraints, wiring, callback and audio checks, refresh inspection dumps and compare byte-exact DLL baselines. Discuss unguarded C++ exporter impacts first.

- Sync progress: Templated aliases are the last identified language limitation preventing structural parity for DriveVolume and NestedRanges. Investigate removing JIT-specific flushIfNot() exceptions and restoring shared type declaration and deduplication.


## M5 - E: Deliver network CLI commands and generated differential proof

- accepted: Maintainer signed off the generated XML-to-SNOB deployment proof. See reference/m5-review.md for results, limitations and the handover to R.

- Implement network handling in `hi_snex/snex_cli/snex_CommandLineRunner.cpp` and `hi_snex/snex_cli/snex_CommandLineHelpers.cpp`, not the old tool source path. Support normal and explicit output names, O3, structured diagnostics, eligibility/compile validation, fixture rendering and an opt-in generated-source dump.
- Distinguish network XML from sibling parameter XML. Preserve ordinary source, sidecar and SNOB handling; never consume the network as its own parameter sidecar. Inspection must not require original XML.
- Exercise `compile`, `validate` for eligibility and compiler diagnostics, and `process` for rendering in `tools/snex_compiler/test_cli_additions.py`.
- Repeat D0 with generated output and record it as a separate result. Cover NestedRanges, repeated types, public fan-out, equivalent DSL trees where supported and negative fixtures. Mixed native/handwritten sources are exploratory, not a reason to expand M4 eligibility.
- Investigation idea for mixed sources, not an XML acceptance requirement: when the original source is available, replace only the selected `#graph` block with generated wrapped SNEX and its resolved network `#parameters`. Preserve custom nodes, their own `#parameters`, helpers, includes and comments verbatim where safe. Check preprocessing, owner IDs, ordering and closed dependencies before relying on this. Compare `snex-graph-dsl#M1` and `#B.offline` for source preservation.
- Record ordinary project SNOB use, Debug/Release and platform exchange separately from CLI checks. Hand the generated comparison and residual risks to `snex` for R.

### Acceptance

- M5 is the next prototype step after M4.alias. Require generated DriveVolume and NestedRanges, not handwritten substitutes. Check public metadata, O3 MIR and interpreter execution and unchanged DLL baselines. Reject modulation and external Table networks until M4.1; their positive standalone proofs move with them.
- Include a negative fixture for each rejected feature and each interface mismatch. Assert an actionable diagnostic and no partial artifact for every case.
- Compare samples, not peaks, using the same D0 mono/stereo partitions, automation events, defaults, timing, smoothing, state and reset. Do not infer MIDI or host-asset coverage.
- Separate regression oracle, not an expansion of accepted XML factories: 513 stereo samples of silence, Amount event at sample 128. At `v = 0.25`, serial add(v) then multiply(2*v) yields 0.125; parallel branches should sum to 0.25. Assert the transition sample. Reject split until block and frame semantics are verified.
- Delete original XML and sources, reload in a fresh process and verify independent simultaneous instances. Check voice isolation where supported; record unresolved headless voice specialization explicitly for R, not as proven polyphony. Sequential scenario restoration in `hi_snex/snex_cli/snex_Scenarios.cpp` is neither DSP reset nor proof of simultaneous isolation.


## M1 - D: Harden simple public non-virtual inheritance

- archive: Fixed base template arguments contaminating derived specialization identity and inherited template lookup taking precedence over a derived setParameter declaration. The previously failing serial processing regression passed.
