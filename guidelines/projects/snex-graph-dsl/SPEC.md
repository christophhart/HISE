# Standing requirements - snex-graph-dsl

## Established requirements

- The DSL is an authoring option layered on the existing ValueTree model, not a runtime, deployment format or prerequisite for XML compilation. Preserve visual programming, cable dragging and editable trees. Never substitute canonical DSL for executable source. A `.snexpanded` file is not a SNOB; keep deferred runtime definitions separate.
- Forward pipeline: resolved source -> Parser -> authored AST -> Validator -> Normalizer -> explicit AST -> NetworkWriter -> ValueTree. Reverse pipeline: ValueTree -> NetworkReader -> explicit AST -> Simplifier -> simplified AST -> Emitter -> canonical DSL.
- In `hi_dsp_library/dsl/dsl.cpp` keep passes private to the unity build except `scriptnode::dsl::Compiler` and `PassBase`. Use JUCE, hi_tools and structural metadata under `HISE_INCLUDE_GRAPH_PREPROCESSOR`. Include implementations at global scope and declare both namespaces per file. No hi_snex dependency, live DspNetwork, MainController, UI, documentation requirement or audio-thread work.
- Retain expressions, ordered properties, literal kinds and offsets. Validate declarations and catalogue contracts before expansion. Instantiate without mutating prototypes, resolve scoped links after placement and specialize logical nodes after connectivity. Diagnose unsupported states rather than silently dropping them.
- Reader and writer own XML conventions. Simplify only when the editable tree survives. Emitter formats; optimization is separate. XML serializes the same ValueTree consumed by `cppgen::ValueTreeBuilder`. Read supported editor trees, not just writer output; no SNEX binding is required to read XML. The reverse path may emit physical IDs and source-owned cables without reconstructing prototypes. Do not serialize DSL authoring provenance in XML. Migration coverage is not a condition for new language features.
- Keep native C++ DLL export independent. Specialize voices and check polyphonic legality downstream in deployment context. Do not generalize oversampling specialization to block-size indices yet or expose synthetic metadata fixture `test.colour`.
- Maintain syntax and examples together whenever the language changes in [guidelines/snex/graph-dsl.md](../../snex/graph-dsl.md), and maintain compiler sections in [guidelines/snex/graph-pipeline.md](../../snex/graph-pipeline.md). Reference [guidelines/snex/snob-format.md](../../snex/snob-format.md) for the artifact boundary.

- B:X (`B.offline`) shares one headless converter between the root-only `Compile to DSL` action and `snex_compiler convert`. Emit a network snapshot as validated editable DSL for inspection or one-time migration. Never rewrite live documents, invent common subgraphs or classes, embed source in XML or introduce a runtime dependency.

## Proposed requirements (not approved)

- Deferred C4.5 is authoring-only, with no runtime change.


## Refinements - Contract updates

- B.offline: Keep same-stem .snex export and F5 reload while caching is temporarily disabled. Leave production caching and network resolution to milestone R; this supersedes the assumption that cached instances currently prevent reload.

- B.offline: Use JUCE file APIs for conversion output, including temporary-file replacement, instead of std::filesystem.

- B.offline: Offer Compile to DSL on every network root, including networks loaded from DSL. This supersedes the visual-source-only safeguard during inspection; retain overwrite confirmation.

- B.offline: Omit reproducible network, node and parameter defaults using available metadata and tolerant numeric comparisons instead of emitting redundant overrides. Extend coverage as metadata becomes available without waiting for C5.

- B.roundtrip: Extend snex_compiler convert to support graph DSL to network XML as well as XML to DSL, inferring direction from the input extension. This supersedes B.offline's one-way CLI restriction; reverse conversion remains CLI-only.
