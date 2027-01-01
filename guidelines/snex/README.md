# SNEX developer reference

Developer-internal. Start here for implementation contracts and tool workflows. These pages describe the
current code, not a feature roadmap or a record of acceptance. No project management tools are required.

## Graph authoring and implementation

- [Graph DSL language reference](graph-dsl.md) - syntax, operators, composition and examples. Update this
  page with the corresponding fixtures when adding language features; keep proposed syntax out of examples.
- [Graph pipeline and scriptnode metadata](graph-pipeline.md) - what owns each fact, how source becomes a
  network, and where structural round trips differ from live editing.
- [Graph fixtures](../../tools/snex_compiler/graph_tests/) - the maintained
  [structural checker](../../tools/snex_compiler/graph_tests/check_templates.py) checks template recipes
  and top-level `.snex` fixtures, excluding `clone.snex`, a scratchpad pending clone authoring. Structural
  round trips do not establish audio equivalence.

## Compiler, runtime and deployment

- [Compilation and instance lifetime](runtime.md) - session ownership, execution contexts, native export,
  reset semantics and project node discovery.
- [SNOB v10 format](snob-format.md) - binary layout, validation levels, specialization and compatibility.
- [HiseScript callable boundary](callables.md) - binding order, buffer lifetime and consumer constraints.
- [Threading system](../development/threading-system.md) - host suspension and realtime rules.

## DSP libraries

- [Heap storage](../development/snex-heap.md) - persistent ownership, numerical elements and borrowed views.
- [FFT and time stretching](../development/snex-fft-timestretch.md) - processor contract, spectral callback,
  native and SNEX implementation notes.
- [Offline sample analysis](../development/sample-analysis.md) - analyser, cache, processor and reader usage.

Portable MIR results in older library notes are historical. Use the SNOB page for current artifact behavior.

## Tools, editor and API documentation

- [Compiler guide](../../tools/snex_compiler/README.md) - CLI, graph expansion, runner comparisons, source
  parameters, launch scenarios, [API export and optional library includes](../../tools/snex_compiler/README.md#export-the-api-catalogue-preview)
  and LSP setup. For structural catalogue versions use the pipeline
  page, not older v2 references. For the API writing guide use the direct link below.
- [Compiler examples](../../tools/snex_compiler/examples/Readme.md) - audio oracles, timelines and profiling.
- [Playground guide](../../tools/snex_playground/README.md) - backend comparisons, focused regressions and
  profiling. Its worker prototype and `nested_inline.h` failure example are historical observations, not
  current live editor verification.
- [Compiler system tests](../../tools/snex_playground/system_tests/README.md) - native C++ references,
  execution tiers and individual interpreter, MIR and reloaded SNOB replays.
- [Writing SNEX API documentation](../style/snex-api-documentation.md) - fluent registrations, overloads,
  hints, warnings and example review. The exported OpenAPI operations describe code, not HTTP endpoints.

## Limits of the evidence

Keep structural validation, actual rendering and live host checks separate. Protocol responses cannot prove
editor behavior. A standalone render cannot establish plugin delivery. A complete audit of legacy callback
consumers, cross-platform v9 interchange and interpreted versus exported graph scaling require separate
verification; none is implied by these references.
