# History - snex-graph-dsl

### Source-reported history

The controlling local roadmap in `hi_snex/development_plans/migration/drafts/snex-graph-dsl.md` owns M0/M1, B, deferred C4.5 and optional offline B:X. M0/M1 and B2 through B6.6 have implementation evidence, not blanket language coverage or DSP acceptance. B6 scaling verification is the current starting point.

Source references: [B](../../../hi_snex/development_plans/migration_payload/GRAPH_DSL_PLAN.md), [M](../../../hi_snex/development_plans/migration_payload/SNEX_META_PLAN.md), [architecture](../../../hi_snex/development_plans/migration/ARCHITECTURE.md), [inventory](../../../hi_snex/development_plans/migration/INVENTORY.md), [Q1](../../../hi_snex/development_plans/migration/CLAIM_RESEARCH.md).

## M0 - Shared vocabulary-driven token cursor

Implementation evidence covers `hi_tools/hi_dev/TokenIterator.h`, `hise::TokenIterator<Vocabulary>` and the SNEX `ParserHelpers::TokenIterator` adapter. The reported Debug check excluded CDB.

## M1 - Graph embedding, preprocessing and source-preserving expansion

Implementation evidence covers SNEX graph preprocessing, source mapping and expansion. Graph generation can still stop at `SNEX generation not implemented`.

## B2 - Declarations, audio composition and identity-preserving expansion

Implementation evidence includes declaration and contextual-property parsing in `dsl_Parser.cpp:196-198,276`. `tools/snex_compiler/test_cli_additions.py:120-137` covers rejection of `network Old`.

## B3 - Scoped cables, public parameters and external data

Implementation evidence covers the source-owned edge model, scoped linking, parameter records and external-data mapping.

## B4 - Components, graph templates and nested parameter interfaces

The 28 containers were an inventory snapshot. The 15 `graph_tests/templates/` comparisons against `StaticNodeWrappers.cpp` cover mid_side, dry_wet, feedback_delay, bipolar_mod, freq_split2-5 and softbypass_switch2-8. See `graph_tests/check_templates.py:177,209`. `NodeContainer.cpp` registers factories; `NodeContainerTypes.h` distinguishes the three `ParallelNode` types.

## B5 - Incomplete-source completion and hover

Implementation evidence is reported for B5 without blanket language coverage.

## B6.1 - Graph-local immediate constants

Implementation evidence is reported for the B6 scaling sequence. Starting points are `tools/snex_compiler/graph_tests/` and `hi_snex/unit_test/snex_GraphFoundationTests.cpp`.

## B6.2 - Parameterized range constants and shorthand

Implementation evidence is reported for range constants and shorthand.

## B6.3 - Inline expressions and endpoint-driven operator scaling

Implementation evidence is reported for occurrence-specific expression lowering and operator scaling.

## B6.4 - Range matching and connected oversampling specialization

Implementation evidence includes matching and connectivity-dependent specialization. Oversampling references are `dsl_Linker.cpp:109-133` and `dsl_NetworkReader.cpp:16-18,125`.

## B6.5 - Raw cables, typed conversions, unit diagnostics and scaling proof

The maintainer confirmed the `control.minmax2norm` editor behaves as expected. macOS Debug: 21 `graph_foundation` cases and 12 graph LSP tests passed. The structural checker was run in memory with direct Debug CLI output instead of Windows CDB. All 15 recipes and 20 graph fixtures including `RawCables` and `Conversions` passed round trips, along with warning and rejection checks, after excluding `clone.snex` (unexpected `@` at 248:23 in the unfiltered run). This checks graph structure, not DSP equivalence. Interpreted versus exported DLL sweeps remain outstanding.

- accepted: Maintainer signed off after 21/21 scaling fixtures passed on ScriptFX and the matching rebuilt DemoProject_debug.dylib via HardcodedMasterFX. All 42 native renders were byte-identical to their interpreted counterparts, repeatable and exact against independent expected values (max absolute and RMS error 0). Verified XML hashes, DLL identity and 48 kHz stereo replay with 512-sample blocks, raster 8 and 2065 samples. Used Half<20000.0>; the mixed numeric promotion defect in Half<20000> was reproduced independently in SNEX JIT and interpreter and is tracked separately, not fixed here.

- Start with the outstanding B6 scaling checks. Keep the four `RawCables.snex` and `Conversions.snex` checks distinct: catalogue contracts, raw normalization, typed conversion lowering and post-scaling unit diagnostics.
- Verify catalogue pilots and v2 rejection at `hi_dsp_library/node_docs/CatalogueJSON.cpp:215-221` and foundation tests `1110-1153,1308-1319`.
- Check `dsl_Evaluator.cpp:196` and shared structured findings at `dsl_Compiler.cpp:168-185`.
- Obtain maintainer comparison of inverse editor behavior and interpreted versus exported DSP for the scaling cases. Record input sweeps, expected and observed values, endpoints and tolerances.

### Acceptance

- Use catalogue v3, not v2. Require native units for registered nodes only.
- Bare ranges configure `control.minmax2norm` parameters, not legacy normaliser input ranges. Mirror minmax's six controls and editor; only Value is raw. Sort crossed bounds and toggle inversion. Clamp before and after `convertTo0to1`, including polarity. Equal bounds give 1 at or above and 0 below. Legacy normaliser forwards numeric position as normalized modulation, not raw-domain conversion.
- `@xf |=> (@c | _ | @d, @e)` requires two `control.unscaler` nodes, one shared by d/e. Reverse only when identity, order, configuration and wiring survive.
- Explicit ranges to `$norm` or `$midiNorm` use minmax2norm; inverse uses minmax before unit lookup. Otherwise select one native mode. Source bounds configure Value; destination bounds supply unit only. Preserve Freq2Norm. `$midi` is raw notes; Midi2Freq consumes `$midiNorm`.
- Append normaliser only to raw typed conversions producing `$norm` or `$midiNorm`; never rewrite explicit nodes. Compatible assertions emit no DSP. Custom contracts lower to `control.cable_expr`; trust annotations and allow `$any` only here. Check `Hz2Ms<Limit<0.5>>` for inferred expression formals, aliases and specialization alongside scalar arguments. No domain arguments.
- Check units after scaling without changing runtime conversion. Native beats display. Check type-only units, resume after unknowns and preserve units through plain formulas. Normalized modulation can drive any slider, including raw. Norm and midiNorm interoperate; percent matches gain and pitch independently, not transitively.
- Warn on known mismatches, conflicting inferred units, physical raw into normalized processors and repeated normalization with static bounds outside 0..1. Unsupported conversions fail.
- Autofixer suggests only before NetworkWriter, including provably missing MIDI parent and both AllowCompilation cases. No source or graph edits. Retain all diagnostics; deduplicate warnings and show unambiguous hints in CLI/LSP at presentation.
- Maintainer-recorded editor and DSP comparisons are required; structural and LSP checks alone do not close scaling proof.

### B6.5 offline scaling evidence

Use the deterministic replay workflow from `hise-cli-sample-accurate-sequence#M5`. Editor and structural checks have passed; B6.5 owns the DSP comparisons and maintainer review before C4.5.

- Verify backend identity in the external test runner, not the renderer. Establish the active processor and network, saved fixture revision and matching loaded project DLL build. Reject missing or stale exports and silent fallback. Use a known nonzero probe to detect skipped processing.
- Trace the interpreted path from `DspNetwork::Holder::getActiveNetwork()` and `DspNetwork::processBlock()` in `hi_scripting/scripting/scriptnode/api/DspNetwork.cpp`. Separately trace the loaded project DLL's actual processing and parameter dispatch; calling `processBlock()` twice does not prove native execution.
- Build independently observable probes of the authored graph and its actual lowering from `tools/snex_compiler/graph_tests/RawCables.snex` and `Conversions.snex`, rather than using composite-chain output. Feed silence into `math.add` with the observed value as the addend, or DC 1 into `math.mul`. Use an identity sink without smoothing, remapping or clipping unless mapping is under test; isolate branches in separate renders as needed. Declare an input range wide enough for clamp tests.
- Build a small external runner to replay each fixture against both backends. Save the fixture revision, sequence, render settings, backend evidence, expected and observed endpoints, maximum absolute and RMS error, failure count, and first failing channel/sample with values. Report results to the maintainer for `snex-graph-dsl#B6.5` review.

Verify the sink first with a known nonzero constant above unity. The linear probe uses Script FX `ProbeFX`, network `RangeProbe`, and unsmoothed public parameter `Value`. For an illustrative queried block size of 64, render 273 frames of silence with requested offsets `[0, 64, 81, 128, 192, 240, 256]` and values `[0, 20, 65, 110, 155, 200, 250]`. Replay the same resolved metadata for interpreted and DLL runs. Adapt boundary probes and duration to the actual block size.

- Linear `20 .. 200` normalization yields `0, 0, 0.25, 0.5, 0.75, 1, 1` from each event until the next. Frame 81 tests off-grid scheduling. With the standard 8-sample raster and HISE's nearest-grid alignment, the effective offset is 80: in `[64,128)`, expect 16 frames at `Value` 20, then 48 at 65. The final block contributes 17 output frames.
- Inverse and skew: inversion gives `1 - y`; crossed bounds toggle direction; a non-central declared midpoint maps to 0.5. Check endpoints and clipping in both directions. Equal bounds give 0 below the bound and 1 at and above it; repeat inverted.
- Raw `|=>` versus scaled `=>`: drive 0, 0.5 and 1 into a non-identity target range. Raw preserves the numbers; scaled uses the declared mapping. Compare bare range normalization with explicit `control.minmax2norm` and legacy `control.normaliser` passthrough.
- Xfader sparse fan-out: retain the empty middle output and sweep all three slots. Observe `c`, `d`, and `e` separately; the last two follow the third output, not the second. Retain the structural check for two xfader unscalers.
- Native typed conversions: 100/1000 Hz yield 10/1 ms; `Freq2Norm` maps 10000 Hz to 0.5. Raw notes 69/81 through `0 .. 127` to `$midiNorm` and then `Midi2Freq` yield 440/880 Hz.
- Reverse and custom conversions: normalized 0/0.5/1 to `30 .. 500 .. 18000 $hz` yields 30/500/18000. Test `Half<20000>` at 10000 and the specialized `Limit<0.5>` expression. Compatible assertions add no extra scaling.
- Check every channel against independent expected values and compare interpreted and DLL renders sample by sample. Start with `abs(actual - expected) <= 1e-6 + 1e-6 * abs(expected)` and record justified fixture-specific exceptions. No time alignment or discarded transition samples.
- Include a same-sample double write, a block boundary, an off-grid event and a short final block. Repeat a render to detect retained state and exercise both backend orders. Missing DLL and unknown parameter must fail, not produce plausible audio.

## B6.6 - Template endpoint bindings and editor scaling intelligence

Implementation evidence includes local C++-derived Tree-sitter parses and capture queries. These do not verify external grammar publication, Zed revision pin, reinstall or live behavior.


## B.offline - B:X - Inspect a visual network as graph DSL

- accepted: Maintainer signed off the UI and CLI snapshot converter with metadata-driven default omission. Structural reconstruction remains the scope. Defer control relocation, idiomatic cable reconstruction and abstraction discovery to separate refactoring work with DSP equivalence as the priority.

- Prioritize a small read-only snapshot before R. Build a network in the UI, emit readable DSL on demand and inspect how its constructs translate. Record awkward syntax and unsupported cases for review rather than expanding the language in this milestone.
- Share one headless conversion function in `hi_dsp_library` between the backend and `snex_compiler`. Take a network ValueTree snapshot through `NetworkReader -> Simplifier -> dsl::Emitter`, wrap in `#graph` / `#endgraph` and validate before publication. Return complete editable source or actionable diagnostics. Reject unsupported behavior rather than silently dropping it. Keep file I/O, clipboard, UI and CLI reporting outside the converter.
- Prefer explicit structure. Do not store authoring metadata in XML or reconstruct aliases, classes, templates, expressions or grouping from provenance. A snapshot does not change source ownership.
- Compilation and interactive editing do not depend on migration coverage. New DSL features need no reverse mapping by default.

### Backend - Compile to DSL

- In the right-click property popup's Export Node menu (`hi_scripting/scripting/scriptnode/ui/PropertyEditor.cpp`), remove Export as custom CPP class and Export as project CPP class. Keep Base64 snippet, template and screenshot. Add `Compile to DSL` on the network root only. No subtree export. See `NodeComponent.cpp` for dispatch.
- Snapshot the current network including unsaved edits, not the XML on disk. Save to `DspNetworks/Networks/<root_id>.snex` alongside the XML. Confirm before replacing any existing `.snex`. Do not modify the XML, live tree or open editor buffer.
- Only after a successful write, copy `const var d = Engine.createDspNetwork("<root_id>");` to the clipboard using the actual filename stem without extension. Show a short success notification. On cancellation or failure preserve the previous file and clipboard; report errors.

### CLI - XML to graph DSL

```text
snex_compiler convert --input:MyNetwork.xml
snex_compiler convert --input:MyNetwork.xml --output:Test.snex
snex_compiler convert --input:MyNetwork.xml --stdout
snex_compiler convert --input:MyNetwork.xml --output:Test.snex --agent
```

- Default to a sibling `.snex` with the input stem. `--output:path` overrides it. Require `--force` to replace an existing output. `--stdout` emits only DSL without writing a file; keep diagnostics off that stream. Support `--agent` for machine-readable diagnostics and return nonzero on failure.
- One conversion direction only. Keep `compile`, `--dump-source` (generated templates) and `expand` distinct. Document examples in `tools/snex_compiler/README.md` alongside implementation.

### Acceptance

- Verify the root-only menu and paste the copied statement into the script editor, then recompile. Confirm the generated `.snex` actually loads despite the same-ID XML and cached network. Check `DspNetwork::Holder::getOrCreate()` in `hi_scripting/scripting/scriptnode/api/DspNetwork.cpp`: it checks existing instances before file lookup. Do not count reuse of the original network as success.
- Exercise default and explicit CLI output, clean stdout, agent diagnostics, overwrite refusal and force, invalid input and UI cancellation. Compare UI and CLI results for the same network. Verify failures do not clobber existing files.

- Check that repeated inspection after a UI edit reflects the change without modifying the network. For supported inputs, compile the emitted DSL and compare the public interface, parameter wiring, external data slots and DSP behavior with the original network. Use `script_fx` to exercise wet/dry routing and xfader connections. No byte-identical round trip or source reconstruction is required.


## B.roundtrip - Convert graph DSL to network XML and test both directions

- accepted: Maintainer verified the bidirectional CLI conversion and explicitly signed off.

- Follow up accepted B.offline before R without adding a review gate. Extend `snex_compiler convert`, not `expand` or `compile`. Infer direction from the input extension and require the opposite extension for an explicit output. No direction flags, new command or UI changes.

```sh
snex_compiler convert --input:Original.xml --output:Snapshot.snex
snex_compiler convert --input:Snapshot.snex --output:Reconstructed.xml
snex_compiler convert --input:Snapshot.snex --stdout
```

- Preserve XML-to-DSL behavior. For `.snex`, reuse existing preprocessing and graph resolution, compile the active graph in `networkOnly` mode and serialize its network ValueTree to XML. Preserve explicit graph IDs and use the input stem for anonymous graphs, never the output stem. For the initial single-network command, diagnose missing or ambiguous active graphs rather than silently selecting one.
- Default to a sibling with the opposite extension. Preserve `--force` protection, JUCE temporary-file replacement, `--agent` diagnostics and nonzero failure exits. `--stdout` produces only the converted document, with diagnostics on stderr and no file writes; reject `--output` with `--stdout`. Never overwrite the input or clobber an existing output on failure.
- Keep `expand` for preprocessing and `compile` for deployment. No debug-log scraping, template generation, XML authoring provenance or requirement to recover original DSL abstractions. Update CLI help and `tools/snex_compiler/README.md` examples with implementation.

### Acceptance

- Extend `tools/snex_compiler/test_cli_additions.py` with both directions, default and explicit paths, graph identity, clean stdout, overwrite protection, invalid extension pairs, malformed input and missing/ambiguous graphs.
- Add a reusable cross-platform XML -> DSL -> XML helper using temporary paths and real CLI outputs. Exercise representative supported fixtures, including metadata-driven default omission and parameter fan-out. Compare parsed network structure, public parameters, ranges, ordered connections and external slots. Normalize only known equivalent defaults and numeric representations; demonstrate a meaningful wiring change fails comparison.
- Use this path for applicable graph fixture checks instead of extracting XML from debugger logs. Keep preprocessing-specific tests separate. No byte-identical source requirement. Structural agreement is not DSP proof; offline audio replay remains optional and separate.
