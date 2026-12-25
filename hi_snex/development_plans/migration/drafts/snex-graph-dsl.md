# snex-graph-dsl - Declarative scriptnode networks

North Star: Let developers and agents compose reusable graphs in text while keeping them visually editable.

A new language that allows text-based authoring of scriptnode networks. It sits on top of the existing ValueTree based data model
but allows a better UX with more complex patches that require reusable building block abstractions as well as improved UX in
agentic workflows. 

The original authoring UX (basically a visual programming environment with cable dragging etc) remains active and supported, 
it is just "prepended" with the new possibility of writing a concise declarative definition of a scriptnode network. 
It also tries to handle some quirks of the original authoring UX by silently performing transformations of the network 
to allow a unbloated syntax free of implementation details.

Own roadmap M0/M1, B, deferred C4.5 and optional offline B:X. Start with the outstanding B6 scaling checks.
M0/M1 and B2 through B6.6 have implementation evidence, not blanket language coverage or DSP acceptance.
The DSL is an authoring option, not a runtime, deployment format or prerequisite for XML compilation.

## Compiler boundaries

```text
resolved source -> Parser -> authored AST -> Validator -> Normalizer -> explicit AST -> NetworkWriter
                                                                                           |
                                                                                       ValueTree
                                                                                           |
canonical DSL <- Emitter <- simplified AST <- Simplifier <- explicit AST <- NetworkReader <-+
```

- In `hi_dsp_library/dsl/dsl.cpp` keep passes private to the unity build except `scriptnode::dsl::Compiler`
  and `PassBase`. Use JUCE, hi_tools and structural metadata under `HISE_INCLUDE_GRAPH_PREPROCESSOR`.
  Include implementations at global scope; declare both namespaces per file. No hi_snex dependency,
  live DspNetwork, MainController, UI, documentation requirement or audio-thread work.
- Retain expressions, ordered properties, literal kinds and offsets. Validate declarations and catalogue
  contracts before expansion. Instantiate without mutating prototypes. Resolve scoped links after placement,
  specialize logical nodes after connectivity. Diagnose unsupported states rather than silently dropping them.
- Reader and writer own XML conventions. Simplify only when the editable tree survives. Emitter formats;
  optimization is separate. XML serializes the same ValueTree consumed by `cppgen::ValueTreeBuilder`.
  Read supported editor trees, not just writer output; no SNEX binding required to read XML. B's in-memory
  reverse path can emit physical IDs and source-owned cables without reconstructing prototypes. Leave native
  C++ DLL export independent. Specialize voices and check polyphonic legality downstream in deployment context.

## M0/M1 - Shared cursor and embedding

- M0: `hi_tools/hi_dev/TokenIterator.h`, `hise::TokenIterator<Vocabulary>` and the SNEX
  `ParserHelpers::TokenIterator` adapter. Preserve longest match and ordinary numeric scanning. Check `0..5`
  separately. Use character `getOffset()`, not bytes. Recover through nested delimiters, retain comments,
  keep an enclosing brace with `BracePolicy::Keep` and guarantee progress on lexer errors. The reported
  Debug check excluded CDB; the original CDB template assertion baseline is unknown.
  Preserve canonical token addresses and lookahead. Keep `#` in the preprocessor and `..` in the DSL
  vocabulary. `skipToStatementBoundary()` consumes a stray top-level `}`; check `skipToBoundary()` inside
  parameters. Map leading comments to `Comment` without carrying `lastComment` to the next declaration.
- M1: SNEX preprocesses standalone `#graph` / `#endgraph`, macros, includes and conditions. Ignore comments,
  strings and inactive blocks. Reject nested markers and crossing conditions. `Compiler::Input::locationAt`
  maps replacements to invocations and later tokens to original columns. Keep URI, processor, severity,
  character index and expansion frames in `hise::UriError`; reserve `sn_graph error:` for DSL errors.
- Check both `HI_QUALITY` branches of `tools/snex_compiler/graph_tests/GraphDemo.snex`. `expand-graph` /
  `expand` preserve surrounding SNEX, imports and origins. Protect input and existing output on failure.
  A `.snexpanded` file is not a SNOB. The graph generation path can still stop at
  `SNEX generation not implemented`. Never substitute canonical DSL for executable source.
  - With numeric `-DHI_QUALITY=1` inspect `network` and `code` at `scriptnode::dsl::Compiler::compile`:
    `@shape` wraps tanh -> clear at 4x; with 0 expect tanh alone. Keep the surrounding reverb code intact.
  - Resolve active imports from the preprocessed diagnostic declaration tree, before or after the graph.
    No private ID leakage or graph imports. `--wrap-node` selects the filename stem, not the last block.
    Map skipped lines and alias use/definition spans; derive line/column lazily, retain origins for generation.
  - Default to a sibling `.snexpanded` or honor `--output`. No wrapping, compilation, optimization, name
    shortening or SNOB emission. Keep deferred runtime definitions separate. Once generation permits,
    compare reviewed expansions and reload without original source as ordinary CLI/exporter/SNOB factory input.

## B2-B5 - What must survive expansion

- B2: `const`, `using`, `define`, `template`, `import`, `export`; not `network`. Exactly one export per
  active block. Use the filename stem or `#graph <Name>`. H1 owns same-source wrapped imports and promotion.
  `using Gain = core.gain;` creates fresh occurrences; `define @drive = Gain;` needs one audio placement,
  not one per cable. Reject cycles, duplicate IDs and unapplied wrappers. Reserve explicit IDs first, then
  allocate `gain`, `gain1`, etc. Select authored identities only. Display `Name` before prototype before ID.
- `->`, `+`, `|`, `?` mean chain, sum, channel partition and selection in decreasing precedence. In
  `A -> oversample<4>:B -> C` only B is wrapped. Preserve named groups, single children and `empty` chains.
  Cascade defaults, inherited fields, explicit classes left to right, `@id` selectors, then inline fields.
  Reject duplicate direct keys. Concatenate imported collections in order and check combined conflicts.
- In `dsl_Parser.cpp:196-198,276` distinguish declarations from contextual properties (`Graph:`,
  `Parameters:`, `Connections:`, `ExternalData:`). See `tools/snex_compiler/test_cli_additions.py:120-137`
  for `network Old` rejection. Check semicolon-terminated rows vs comma attributes, case-sensitive names,
  signed/hex literals, quoted free text vs symbols. Reject `[gain]` as an ID, root assignment, parenthesized
  named arguments, implicit type selectors and repeated slots like `<4>[Factor:4]` at one level.
- Nest wrappers right to left. Flatten equal runs only across anonymous grouping. `define @dry = core.gain[@gain];`
  needs a chain owning `gain`; reuse an anonymous chain for an outer ID. `empty` stays a zero-child passthrough
  until `ValueTreeBuilder` supplies `core::empty`. Aliases reserve no ID and cannot be endpoints. Preserve
  identity provenance; reject abstract pipelines as singular instances. Keep `Locked` and presentation fields.
- B3: suffix cables bind before audio operators. `Connections` shares their source-owned edge model.
  Resolve lexical `@l.add` and `@r.add` independently before remapping physical IDs. Feedback between
  `@A.out => @B.in` and `@B.out => @A.in` is not recursive ownership. Routing sends store ordered receive
  IDs separated by semicolons in `Connection`. Omitted parameter means `Value` only. One source per input.
- `(@a, @b)` fans out; `(@a | _ | (@b, @c))` occupies three output slots. Preserve empty slots and order.
  Count immediate slots for configurable outputs, not targets. Require `canAutoPlace()` both ways; only
  eligible no-processing stages enter `container.offline` in the owning serial scope. Place smoothers and
  envelopes explicitly. `@env.Gate` selects input as target, second output as source.
  - `ScopedFeedback.snex`, `Feedback.snex`: collect forward targets per occurrence. Unqualified local names
    exposed by anonymous occurrences must be unambiguous. No `@::` escape or lookup by generated IDs.
    Check cable type/context; send to receiver nodes, not `.Value`, via `Properties/Property ID="Connection"`.
  - `WetDry.snex`: require parentheses for branches, not `[=>...]`. `@peak => @toggle.Value1 => @gain.Gain`
    continues from toggle's output. Bare stages instantiate anew in declaration order. Check `OutsideSignalPath`
    independently of `IsControlNode`, including lifecycle constraints. Never add a parallel branch, relocate
    manually placed controls or inline an offline container if that changes placement.
  - `ChoiceBindings.snex`, `EnvelopeEndpoints.snex`: use `CustomNodeProperties::addModOutput` order, not
    input names or wire declaration order. Retain `SwitchTargets` / `Connections` or `ModulationTargets`.
    Check fixed and explicit counts, including disconnected slots (`control.xfader` allows 2..8). Resolve
    exact names before aliases. Keep `Mode:CosineHalf` as XML string `Cosine Half`, `Type:LP` as numeric 0
    for verified zero-based unit-stepped choices. Emit symbols only when unique.
- `Parameters`: `Range:-100 .. -12 .. 0` puts -12 at normalized 0.5, not the default. Check finite bounds,
  interior midpoint, positive steps and valid defaults. Unmatched public range defaults to 0..1, default
  to minimum, current `Value` to default. Preserve distinct state and absent defaults; formatting is separate.
  Arbitrary string choice ranges are not supported. Do not infer them from indexed catalogue choices.
  `ExternalData`: explicit counts, `Filters[0] => (@hp, @lp)` needs verified single slots if local indices
  are omitted. Store public `Index` at each local `ComplexData` slot. Reject ownership and count conflicts.
  Compare forwarding and disconnects with `ComplexDataBuilder`; embedded and unbound are not public slots.
  Check `ExternalSlots.snex` against `ExternalData::getDataTypeName(t, true)` and `getNumIdentifier(t)`.
  Require public indices, reject unknown types and bad indices. Local child position in
  `ComplexData/<plural>/<singular>` selects the consumer slot. Reverse group scoped fan-out by type/public index.
- B4: braced components own nested interfaces, adding a chain for a leaf when necessary. `template Twice<T>
  = T -> T;` expands caller-scoped audio or cable prototypes, not text. Check arity, recursion, placement and
  nested forwarding. No general scalar graph arguments. Preserve `Band1[ID:"Band 1"]` and `Bypassed`.
  In `ParameterRecords.snex`, cascade individual fields before linking. `Interval:0` clears a target step;
  descending bounds or `Inverted:true`, not both. Serialize inversion with swapped bounds.
  Sort internally with an inversion flag; two bounds request linear, omitted step preserves the factory step.
  Merge `Gain:-6` as `Gain[Value:-6]` even through classes/selectors. `ComponentEndpoints.snex`: normalize
  whitespace only when unique (`@life.KillVoice`), require literal ID to normalize to the declaration, never
  synthesize a `Bypassed` parameter. Accept nested calls and forward references, reject incompatible formal
  uses. No graph defaults, variadics or library imports.
- The 28 containers were an inventory snapshot. The 15 `graph_tests/templates/` comparisons against
  `StaticNodeWrappers.cpp` cover mid_side, dry_wet, feedback_delay, bipolar_mod, freq_split2-5 and
  softbypass_switch2-8. Compare hierarchy, parameters, ordered edges and canonical structure, not random
  colours or sound. The bipolar recipe ends at `control.pma`; `TemplateComposition.snex` adds a target.
  See `graph_tests/check_templates.py:177,209`. `NodeContainer.cpp` registers factories; distinguish the
  three `ParallelNode` types in `NodeContainerTypes.h` (split, multi, branch) from serial contexts including
  MIDI, frame, fixed/dynamic block and oversampling wrappers. Clone replication is separate from both.
- B5: keep original cursor context for incomplete blocks. Completion and hover must not invoke generation.

## B6.1-B6.6 - Verify scaling before cloning

Use `tools/snex_compiler/graph_tests/` and `hi_snex/unit_test/snex_GraphFoundationTests.cpp` as starting points.
Keep `dsl_Evaluator.cpp`, `dsl_Linker.cpp` and `dsl_OperatorScaling.cpp` consistent with these cases:

1. `Constants.snex`: graph-local `const value` literals before use, aliases via `using`, no text substitution.
   Only value and range allow `=` or braces. Reject value-to-value aliases in `const value`. Capture balanced
   bodies and offsets. Substitute compatible literal positions or formula tokens only.
2. `const range Bipolar<X> = -X .. X;` takes literals or earlier immediate constants. Explicit interval wins.
   No compile-time arithmetic or typed delegation. Merge before parameter resolution. Project shorthand only
   onto nodes with `Value`; real members win. Keep scalar constant arguments distinct from graph formals.
3. `InlineExpressions.snex`: lower operators per occurrence to audio math or cable PMA after linking endpoints.
   Reject zero division; use reciprocal multiplication for negative divisors because math.div silences them.
   Classify anonymous braces as range (cable normalization, not audio), operator (`+=`, `-=`, `*=`, `/=`)
   or formula. Widen operand bounds minimally, preserve factory defaults, never fold. Default anonymous
   `{ += 0.2 }` to folded `+0.2` unless explicitly styled. Infer one scaling context across adjacent cable
   operators from linked endpoints; prefer unscaled where required, diagnose unknown/incompatible contexts.
   Formulas use `math.expr` or `control.cable_expr`, not a second math parser. Reverse shorthand only losslessly.
4. `Matching.snex`: `<=>` inherits right to left until `=>`; runtime flow stays forward. Inherit range, unit
   and clamped default, never current value. Reject cycles, outgoing matches on normalisers and incompatible
   ranges or labels. Resolve fan-out default/unit disagreements explicitly.
   `Rate <=> control.converter[Mode:Freq2Ms] => @smoother.SmoothingTime` inherits 20..20000 Hz,
   midpoint 1000, step 0.1, default 20.
   Match named and inline edges across declarations, including unscaled targets. Trace cycles by path.
   Even identical ranges cannot permit outgoing normaliser matches. Explicit range fields must agree;
   `DefaultValue` and `Unit` can override. Share UI converter mode metadata; never infer from parameter names.
   Infer arrows in reverse only if fields survive. XML has no arrow provenance.
5. `RawCables.snex` and `Conversions.snex`: keep four checks distinct. First use catalogue v3, not v2.
   - `hi_dsp_library/node_docs/CatalogueJSON.cpp:215-221`, foundation tests `1110-1153,1308-1319`:
     verify pilots and v2 rejection. Require native units for registered nodes only.
   - `dsl_Evaluator.cpp:196`: bare ranges configure `control.minmax2norm` parameters, not legacy normaliser
     input ranges. Mirror minmax's six controls and editor; only Value is raw. Sort crossed bounds and toggle
     inversion. Clamp before and after `convertTo0to1` including polarity. Equal bounds give 1 at or above,
     0 below. Legacy normaliser forwards numeric position as normalized modulation, not raw-domain conversion.
     `@xf |=> (@c | _ | @d, @e)` requires two `control.unscaler` nodes, one shared by d/e. Reverse only
     when identity, order, configuration and wiring survive.
   - Explicit ranges to `$norm` or `$midiNorm` use minmax2norm; inverse uses minmax before unit lookup.
     Otherwise select one native mode. Source bounds configure Value, destination bounds supply unit only.
     Preserve Freq2Norm. `$midi` is raw notes; Midi2Freq consumes `$midiNorm`. Append normaliser only to raw
     typed conversions producing `$norm` or `$midiNorm`; never rewrite explicit nodes. Compatible assertions
     emit no DSP. Custom contracts lower to `control.cable_expr`; trust annotations, allow `$any` only here.
     Check `Hz2Ms<Limit<0.5>>` for inferred expression formals, aliases and specialization alongside scalar
     arguments. No domain arguments.
   - Check units after scaling without changing runtime conversion. Native beats display. Check type-only
     units; resume after unknowns, preserve units through plain formulas. Normalized modulation can drive
     any slider, including raw. Norm and midiNorm interoperate; percent matches gain and pitch independently,
     not transitively. Warn on known mismatches, conflicting inferred units, physical raw into normalized
     processors and repeated normalization with static bounds outside 0..1. Unsupported conversions fail.
     `dsl_Compiler.cpp:168-185`: share structured findings. Autofixer suggests only before NetworkWriter,
     including provably missing MIDI parent and both AllowCompilation cases. No source or graph edits.
     Retain all diagnostics; deduplicate warnings and show unambiguous hints in CLI/LSP at presentation.
6. `TemplateEndpoints.snex`: `Target.FreqRatio` needs a node, not a selected member. Carry call sites and
   declaration IDs through forwarding. Share current bindings, arrow facts, warnings and navigation with
   editors. Mix bare and selected uses, including nested calls. Check `UriError` frames on warnings and
   errors from templates, using, define and constants. Recover incomplete input without stale results,
   speculative template inference or interval arithmetic. Hover units, scaling, declared vs inherited ranges,
   provenance, adapters and fan-out. Complete native signatures and custom outputs including `$any`.
   Navigate definitions and references including formals in-document; no rename. See `tools/snex_compiler/`
   `test_lsp.py:395,435,448` and `Source/snex_LspNavigation.cpp:8-15,38-65`. Local C++-derived Tree-sitter
   parses and capture queries do not verify external grammar publication, Zed revision pin, reinstall or
   live behavior (Q6). H5 owns embedded parity.

**Open proof:** have the maintainer compare inverse editor behavior and interpreted versus exported DSP for
these cases, recording input sweeps, expected and observed values, endpoints and tolerances. Structural and
LSP checks do not close this. Report missing native facts to `snex-scriptnode-metadata` (A/C1-C4 pilots).

`Oversampling.snex`, `dsl_Linker.cpp:109-133`, `dsl_NetworkReader.cpp:16-18,125`: select after wiring.
`oversample<4>` and `[Factor:4]` prefer `container.oversample4x`; Factor cable or `Dynamic:true` selects
`container.oversample`, not FilterType automation alone. Factor 1 is dynamic only. Preserve literal factor
vs physical `Oversampling` exponent 0..4 (default 1). `<=>` matches native step, default and option labels
(existing hi_zstd converter); `=>` retains source range. Reverse unconnected dynamic with `Dynamic:true`;
omit when implied. Reject cables to static-only fields. Do not generalize to block-size indices yet or
expose synthetic metadata fixture `test.colour`.

## C4.5 - Deferred clone authoring

After B6.5 verification and the interactive pass, agree and record the specific `snex-interactive-graph`
evidence needed here, not all H5 polish. C4.5 precedes metadata C5. `graph_tests/clone.snex` is scratch.

- Map `clone.serial<N>(T)`, parallel and copy to `container.clone` with fixed SplitSignal. Capacity N is not
  active NumClones. Apply fields before replication. Keep a parameterless chain per clone, preserve modules,
  forward one child's interface, require paths for several and remap internal IDs and wires per copy.
- Broadcast via implicit `clone.forward`; distribute or `clone.pack` explicitly. Map spread, scale, harmonics,
  random, triangle, fixed, nyquist, ducker and toggle to `control.clone_cable` modes. Distinguish event,
  Gamma, external data and active-count capabilities (especially Toggle and Ducker). Synchronize dependent
  counts and ranges. Check shared data, count limits/defaults, scaling, macro targets and exporter target order.
  Probe nested banks, cross-boundary fan-out and divergent XML. Reverse only proven replicas. No runtime change.

## B:X - Optional offline conversion

Future `snex_compiler convert` must select roots, preserve mixed files and reject lossy inputs. Never rewrite
live documents. H owns transient source edits. Check `script_fx`: offline xfader and cable expression,
`wet` reverb/mul and `dry` single-child gain chains with IDs `chain` and `chain1` respectively,
colour `0xFFB1B259`, value 0.64 and `Curve => (@mul, @gain.ResetValue) | @gain.Gain`. Preserve comments,
IDs, order and slots. Optional versioned `<DSL>` provenance follows root Node; network wins over stale mappings.
No embedded source or runtime dependency. Require equivalent editable A/C/E and byte-identical B/D in
XML A -> DSL B -> XML C -> DSL D -> XML E. Check reload, direct export and DSP separately. Not a C5 or E gate.

- Preserve public state, names, presentation and intentional hierarchy. `Name != ID` is not proof of reuse.
  Prefer authored grouping, `define` addressable instances, simulate allocation before suppressing IDs.
  Never invent common subgraphs or classes. Use deterministic order; simplify defaults, ranges and offline
  stages only when reproducible. Check localized edits rather than exact original source reproduction.
- If retaining provenance, cover `using` mappings, applied classes, `@id` groupings, structured constants,
  use-site arguments and anonymous conversion annotations. Apply local overrides, discard stale mappings,
  fall back to explicit structure. Check save, cleanup, rename, duplication and ID remapping; metadata must
  not affect export, runtime or DSP change detection. Verify direct export without editor repair.

## Future document relationships

- `maintains` [guidelines/snex/graph-dsl.md](../../../../guidelines/snex/graph-dsl.md): update syntax and examples
  together whenever the language changes.
- `maintains` [guidelines/snex/graph-pipeline.md](../../../../guidelines/snex/graph-pipeline.md): compiler sections.
- `references` [guidelines/snex/snob-format.md](../../../../guidelines/snex/snob-format.md): artifact boundary.

Sources: [B](../../migration_payload/GRAPH_DSL_PLAN.md), [M](../../migration_payload/SNEX_META_PLAN.md),
[architecture](../ARCHITECTURE.md), [inventory](../INVENTORY.md), [Q1](../CLAIM_RESEARCH.md).
