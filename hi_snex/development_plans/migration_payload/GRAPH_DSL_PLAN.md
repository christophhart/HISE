# Declarative scriptnode graph DSL

Milestones B and X of the [SNEX roadmap](SNEX_META_PLAN.md).
Input: [structural metadata, phase 1a](SCRIPTNODE_METADATA_PLAN.md).
Deployment: [network to SNOB](SCRIPTNODE_NETWORK_TO_SNOB_PLAN.md).

The DSL and the visual editor are complementary views of one scriptnode network. Switching views must
preserve DSP, editable hierarchy, public interface and intentional authoring abstractions where available.
Minimize unrelated changes. Exact source reproduction is not required. Unedited round trips should converge
to byte-stable DSL. Neither a new runtime nor an additional deployment format is needed.

## Prototype boundary

- M0 and M1 provide the shared cursor, SNEX embedding, origin maps, Debug CLI and catalogue pilot.
- B2: three keywords, property syntax, prototypes and singular instances, selectors, audio
  composition, scalar assignments, deterministic identity and a minimal in-memory reverse path. Establish
  Normalizer and Simplifier boundaries. Inspect the [Debug example](../../tools/snex_compiler/README.md#graph-compiler-handoff-development).
- B3 pilot: network-level collections, scoped links, source-owned cables, numeric public parameters,
  routing and indexed external data. The [manual fixtures](../../tools/snex_compiler/graph_tests/) exercise
  both reference networks, cross-instance feedback and shared resources. Link after node placement and ID
  allocation. The reverse path emits physical IDs and source-owned cables, not the original prototypes.
  Follow-ups: choice labels, semitone formatting, processing-context validation,
  embedded data, broader factory coverage and dynamic bindings. Unsupported features should report a
  diagnostic rather than vanish. The examples below specify the target language, not a claim that the
  prototype can compile them all. Do not freeze the syntax in a comprehensive suite yet.
- B4 pilot: braced components, nested parameters and connections, `template` arguments and 15 builtin
  recipe checks. See [B4](#b4---reusable-network-components).
- B5: original-source cursor context for hover and basic completions in unfinished graph blocks. The
  Zed extension has a separate C++-derived Tree-sitter grammar. Neither path invokes SNEX generation.
- X0/X1: experimental incremental write-back against the original DSL. X2: configuration-aware insertion.
  Full XML file conversion is separate and deferred. Downstream SNEX generation and execution remain
  D/E milestones. Do not require a SNEX binding merely to read XML.

## Pass boundaries

```text
resolved DSL -> Parser -> authored AST -> Validator -> Normalizer -> explicit AST -> NetworkWriter
                                                                                        |
                                                                                 network ValueTree
                                                                                        |
canonical DSL <- Emitter <- simplified AST <- Simplifier <- explicit AST <- NetworkReader
```

The ValueTree is the instantiated network. XML serializes it. Both visual and textual networks feed the
same downstream `cppgen::ValueTreeBuilder` (existing C++ DLL export, wrapped SNEX later). Do not inject C++
implementation details into the grammar. Voice template arguments belong to the generator, not the DSL;
validate illegal polyphonic use separately when the deployment context is known.

`hi_dsp_library/dsl/dsl.cpp` only includes implementation files at global scope. Declare both namespaces
in every file. Expose only `scriptnode::dsl::Compiler` and `PassBase` via the module header. Keep the AST,
vocabulary and other passes private to the unity build. Use JUCE, `hi_tools` and the catalogue, never
`hi_snex`, a live `DspNetwork`, `MainController` or backend UI. Guard with `HISE_INCLUDE_GRAPH_PREPROCESSOR`;
structural metadata can be enabled independently of documentation. Run on authoring/compilation threads only.

- Parser: retain expressions, source offsets, property order, literal kinds, declarations and references.
  Do not instantiate prototypes or allocate final IDs during parsing.
- Validator: check declaration kinds, references, catalogue paths, eligibility and property contracts. Keep
  unresolved endpoint paths until the owning instance and its scope exist. Avoid dependent diagnostics.
- Normalizer: create fresh instances, resolve overrides and placement, link endpoints, specialize logical
  nodes, allocate unique IDs and lower conveniences into ordinary structures. Never mutate the prototype.
- NetworkWriter / NetworkReader: own serialization conventions and catalogue projections. The reader must
  ultimately handle arbitrary supported editor trees, not just output produced by this writer.
- Simplifier: recover idiomatic source without altering the editable network. Styling belongs here or in
  a later style pass. Emitter: format DSL only. Optimization that changes the network is a separate opt-in.

## M0 - Extract the shared token iterator

`hi_tools/hi_dev/TokenIterator.h` supplies `hise::TokenIterator<Vocabulary>` and canonical token addresses,
longest operator matching, literals, comments, lookahead and lazy character locations. Keep the SNEX
`ParserHelpers::TokenIterator` adapter compatible. Language-specific keywords/operators belong in the DSL
vocabulary; `#` remains exclusively preprocessor syntax. Do not change ordinary SNEX numeric scanning to
support `..` in the DSL. Handle compact `0..5` before advertising it (greedy decimal scanning).

Use `getOffset()` for character offsets, not UTF-8 bytes. `skipToStatementBoundary()` consumes a stray
closing brace at top level; use `BracePolicy::Keep` if the enclosing parser owns it. Parameter recovery and
custom `skipToBoundary()` must respect nested delimiters. Ensure progress after invalid input, including
lexer errors. Retain leading comments without reusing stale `lastComment` state. Store supported comments
as `Comment`; the full formatter should handle adjacent comment blocks and placement separately.

## M1 - SNEX embedding and CLI

```cpp
#include <math>
#graph
#if HI_QUALITY
using Shape = oversample<4>:math.tanh;
#else
using Shape = math.tanh;
#endif
export
{
    CompileChannelAmount:2;
    Graph:Shape;
};
#endgraph
```

- SNEX owns standalone `#graph` / `#endgraph`, macros, includes and conditional preprocessing. Ignore markers
  in comments and strings. Reject nested/unbalanced delimiters and conditions crossing a boundary. Skip
  inactive blocks entirely. Provide one resolved body per active block, never parse inactive branches.
- `Compiler::Input::locationAt` maps offsets through skipped lines and length-changing macro substitution.
  A replacement maps to the invocation, later tokens to their original columns. Use `hise::UriError`,
  `sn_graph error:` for DSL errors only, preserving URI, processor, severity and character index. Resolve
  line/column lazily at presentation. Carry spans through alias definitions and uses and later generated code.
- Exactly one `export` per active block. Use the originating filename stem or `#graph <Name>`.
  Resolve graph-local imports from the diagnostic declaration tree after preprocessing. An imported
  wrapped SNEX_NODE may precede or follow the graph. Never publish private IDs or import another graph.
  `--wrap-node` selects the filename stem, not the last block.
- `snex_compiler expand --input:tools/snex_compiler/graph_tests/GraphDemo.snex -DHI_QUALITY=1` enters
  `scriptnode::dsl::Compiler::compile`. Inspect `network` and `code` in Debug; repeat with 0. Active valid
  prototypes intentionally end at `SNEX generation not implemented`, never substitute reconstructed DSL.
- `expand-graph` / `expand` preserve surrounding SNEX, numeric `-D`, imports and original source locations.
  Default output is a sibling `.snexpanded`, accepted as ordinary source by CLI, exporter and SNOB factory.
  Honor `--output`, protect input and existing output on failure. No wrapping, compilation, optimization,
  identifier shortening or SNOB emission during expansion. Keep deferred runtime definitions separate.
  Eventually compare reviewed expansions for both branches and standalone reload without the original source.

## Grammar and identity

Reserved words: `const`, `using`, `define`, `template`, `import`, `export`. No `graph`, `node`, `metadata`, `properties`,
`parameters`, `connections`, `connection` or `external_data` declaration keywords. Capitalized collection
keys are contextual properties. Use exact scriptnode names, including `NodeColour`, `IsVertical`, `Folded`,
`Locked`, `ShowParameters`, `Name`, `CompileChannelAmount` and `AllowCompilation`. Keep real IDs case sensitive.
`Locked:true` hides a container's children behind its public interface. Anonymous arithmetic shorthand
such as `{ += 0.2 }` defaults to `Folded:true` and `Name:"+0.2"`; explicit presentation takes precedence.

```text
block       := declaration*                         // exactly one export
binding     := '=' expression | body
declaration := 'const' ('value' | 'range' | 'operator' | 'expr') id formals? constantBody ';'
              | 'using' id binding ';'
              | 'define' '@' id binding ';'
              | 'template' id '<' id (',' id)* '>' binding ';'
              | 'import' id ';'
              | 'export' (body | expression | '@' id) ';'
              | ('.' id | '@' id) body ';'
body        := '{' (property ';')* '}'
property    := '.' id | id ':' value | id '[' field (',' field)* ']'
field       := id ':' value
attributes  := '[' item (',' item)* ']'
item        := '@' id | property
expression  := multi ('?' multi)*
multi       := split ('|' split)*
split       := chain ('+' chain)*
chain       := term ('->' term)*
term        := '(' expression ')' attributes? | path positional? attributes? (':' term)?
path        := id ('.' id)*
positional  := '<' argument (',' argument)* '>'
argument    := literal | expression | cable
```

`Graph:` takes an expression. `Parameters:`, `Connections:` and `ExternalData:` take their own braced
collections, terminated like any other property. Scalar values include signed numbers, hex integers,
strings, booleans and symbols. Use unquoted `Mode:Linear` but quote arbitrary strings such as `Code`.
C4 implemented: `oversample<4>` and `oversample[Factor:4]` use `container.oversample4x` unless
`Dynamic:true` or a cable to `Factor` selects `container.oversample`. Only the latter has the physical
`Oversampling` parameter (exponent 0..4, default 1). Factor 1 is dynamic only. `FilterType` automation
alone does not require the dynamic factory. `<=>` matches the native range, default and step and stores
the option labels using the existing hi_zstd-backed converter. `=>` retains the source range.

C3 implemented: `@env.Gate` as a target selects the input; as a source it selects the second output
of `envelope.ahdsr`. Named connections always use catalogue order, independent of declaration order.
Control status alone does not permit offline placement. Both normalization and reverse simplification
require `canAutoPlace()`; the envelope processes audio and events and must stay explicitly placed.

C2 implemented: accept `Mode:CosineHalf` and `Mode:"Cosine Half"`, retaining the exact XML string.
For verified numeric choices accept `Type:LP` and `Type:0`, retaining numeric XML. Emit a compact
symbol only if unambiguous. Resolve exact names before aliases. Indexed labels require a verified
zero-based unit-stepped native range. Configurable switch output counts use the catalogue property
bounds (`NumParameters:2..8` for `control.xfader`); disconnected slots count, comma fan-out does not.
No ID shorthand `[gain]`, no named arguments in parentheses, no root assignment syntax. `@` avoids the
preprocessor collision. `oversample<4>` and `oversample[Factor:4]` mean the same thing. Allow `<4>[@os]`,
reject two assignments of the same slot at the same specialization level.

```cpp
.compact { Folded:true; ShowParameters:false; };
@drive { Gain:12; Smoothing:10; };
using Gain = core.gain[.compact];
using HQ = oversample<4>;
define @drive = Gain;
define @output = Gain[Gain:-12];
export
{
    AllowCompilation:true;
    Graph:@drive -> HQ:math.tanh -> @output;
};
```

- `using` describes a reusable, unplaced expression: leaf, wrapper awaiting a child, composition or control
  pipeline. Repeated references instantiate independently. A later specialization can override inherited
  properties. A prototype name is not an endpoint. Reject cycles and ambiguous names.
- `define @id` creates one addressable instance, not a template. A processing node requires exactly one
  placement written `@id`; references in cables do not place additional copies. Reject unapplied wrappers and abstract
  pipelines as singular instances. Eligible control instances can later be placed automatically.
- In decreasing precedence: `->` chains, `+` splits and sums, `|` partitions channels, `?` selects one
  branch. `empty` creates a real zero-child passthrough chain, not silence. Stack prefix wrappers right to
  left; `A -> oversample<4>:B -> C` wraps B only. Flatten runs of equal operators, not explicitly named
  subgraphs. `define @dry = core.gain[@gain];` materializes a chain for `dry` containing `gain`. An existing
  anonymous chain can take the outer identity. Preserve single-child containers during ordinary conversion.
- Identity: explicit `@id` before anonymous allocation. Reserve explicit IDs first, reject duplicates in
  scope, then assign `gain`, `gain1`, `gain2` in deterministic order. Retain provenance, not just the final
  spelling. Display name: explicit `Name` > prototype name > resolved ID. An alias never reserves an ID.
  Resolve selectors against authored identities only. For nested reusable scopes, link paths such as
  `left.filter.Frequency` locally, then generate unique serialized IDs and remap endpoint references.
- Cascade: catalogue defaults, inherited specialization, explicitly imported classes left to right, `@id`
  declarations, inline assignments. Reject duplicate direct keys. No automatic type selectors. Preserve
  existing class and selector definitions when possible. Collections from property imports concatenate in
  order; validate conflicts across the combined collection rather than silently replacing cable assignments.
  A preset such as `.quiet { Gain:-6; };` needs no separate parameter declaration type.

## B3 - Cable expressions, instance scopes and collections

```text
arrow     := '=>' | '<=>'
audioTerm := term (arrow cable)?
cable     := stage (arrow cable)? | '(' slot ('|' slot)* ')'
slot      := '_' | cable (',' cable)*
stage     := '@' path | path attributes?
parameter := id attributes? (arrow cable)? ';'
wire      := '@' path arrow cable ';'
resource  := type '[' index ']' '=>' (target | '(' target (',' target)* ')') ';'
target    := '@' path ('[' index ']')?
```

A cable is an optional suffix, not an audio stage or property. It binds before `->`, `+` and audio `|`.
Follow a stage's output to continue a pipeline. Use `@` for existing endpoints, including qualified
parameters. A bare prototype or factory within a cable instantiates a fresh inline stage. No `[=>...]`.
`Connections` remains useful for routing between separately instantiated components; it shares the suffix
parser and lowered edge model. Never interpret a routing feedback loop as recursive ownership.

```cpp
using PeakAdd = core.peak => @add.Value -> math.add[@add];
using DelayLine = routing.receive[@in] -> core.fix_delay -> routing.send[@out];
define @A = DelayLine;
define @B = DelayLine;
export
{
    Graph:frame<2>:(@A + @B);
    Connections:{ @A.out => @B.in; @B.out => @A.in; };
};
```

- IDs authored inside `using` are lexical, not global. Copy and resolve local edges per occurrence.
  `PeakAdd[@l] | PeakAdd[@r]` exposes `@l.add` and `@r.add`. Anonymous occurrences expose unambiguous
  local names; ambiguous external references require named instances. No `@::` escape. Keep prototypes
  closed over endpoint identities. Collect targets before resolving forward references. Reserve explicit
  global IDs first; generated underscore prefixes and suffixes are storage details, never lookup keys.
- Routing send destinations are receive nodes, not `.Value` parameters. Preserve ordered fan-out in the
  singular `Properties/Property ID="Connection"` as semicolon-separated receiver IDs. Verify feedback in
  `frame<2>:(routing.receive[@receive, Feedback:0.268] -> core.fix_delay[DelayTime:21.8, FadeTime:512]
  -> routing.send => @receive)`. Keep cable types and processing contexts compatible.

```cpp
using Curve = control.cable_table => control.bang;
.controls
{
    Parameters:
    {
        Volume <=> (@left.Gain, @right.Gain);
        Mix[Range:0 .. 1, DefaultValue:0.5] => control.xfader[Mode:Linear] => (@a | _ | @b);
        Trigger => Curve => @trigger.Value;
    };
};
export
{
    .controls;
    Graph:Signal;
    Connections:{ @peak => control.cable_table => @smooth => (@mul, @gain.ResetValue); };
    NumAudioFiles:1;
    NumFilters:1;
    ExternalData:
    {
        AudioFiles[0] => @player[0];
        Filters[0] => (@hp, @lp);
    };
};
```

- Collections are properties, including on eligible fragments. `Parameters` entries declare public
  parameters with optional attributes and wiring. `Range:-100 .. -12 .. 0` uses the middle value at
  normalized 0.5, not a default. Require finite distinct bounds, strictly interior midpoint, positive
  `Interval` and valid defaults. `Range:"Off" .. "Auto" .. "On"` means distinct ordered choices indexed
  from 0, step 1. Do not mix strings and numbers. Preserve literal kinds; support `Unit` via existing text
  converters (`db`, `hz`, `ms`, `tempo`, `pan`, `percent`, `st`). Keep
  formatting independent of range. Distinguish current `Value` from `DefaultValue` and absent defaults.
- Default range is 0..1. Default value is the resolved minimum unless explicitly set or copied. `<=>`
  matches the immediate input, including unscaled inputs. See B6.4 for inheritance and conflict rules.
  Ordinary runtime flow is one-way.
- `Connections` contains source => pipeline statements. Omitted input means exactly `Value`, never another
  parameter. `@peak => @toggle.Value1 => @gain.Gain` drives Value1 and continues from the output of toggle.
  Resolve dotted factory, endpoint, prototype and instance paths at validation; reject genuine ambiguity.
  Enforce one source per parameter, including after merges. Resolve scoped references after instantiation.
- Require parentheses for both branches: `p => (@a, @b)` fans out, `xf => (@a | _ | (@b, @c))` routes three
  outputs. Branches may contain pipelines. Preserve output order, empty slots and target order; infer
  `NumParameters` from immediate slots only for configurable nodes. Check explicit and fixed counts. Use
  ordered `SwitchTargets` / `Connections` or `ModulationTargets` as appropriate; never collapse empty slots.
- Only pure `no_processing` stages may be instantiated inline. Verify `OutsideSignalPath` independently of
  `IsControlNode`, including clone and lifecycle constraints. Collect fresh instances in declaration order
  in `container.offline` within their owning serial scope. Never add a parallel audio branch. Processing
  controls such as smoothers require explicit graph placement. Preserve manually placed controls. Lower
  pipelines to ordinary connections. Preserve explicit offline containers if reconstruction would move them.
- Select logical bindings only after connectivity is known. Unconnected dual-mode properties prefer static,
  incoming connections require dynamic. Dynamic-only fields get initial values; static-only fields reject
  cables. Map oversampling factors to exponents, block sizes to indices. Consider clone count later. Provide
  `oversample[Factor:4, Dynamic:true]:T` for unconnected dynamic XML. Omit `Dynamic` if a cable implies it.
  C4 keeps physical literal factors but matches the native stepped exponent range with verified display
  labels for `<=>`. No runtime scaling changes. Prove this case before generalizing to block sizes. Do not
  force static selection via angle brackets. The metadata pilot's `test.colour` is a synthetic binding
  fixture (injected child, template and ordered BeforePrepare setters), not an authorable builtin.
- External resource counts are explicit, not inferred from child consumption. Use plural names from
  `ExternalData::getDataTypeName(t, true)` and `getNumIdentifier(t)`. Public indices map to local slots;
  the public index is mandatory. Allow omitted local indices only for one verified slot of that type.
  Store each binding in the consumer's `ComplexData/<plural>/<singular>` at the local child position,
  `Index` = public slot. Support scoped targets and fan-out. Reject unknown types, conflicting owners,
  invalid indices and count mismatches. Reverse group by type and public index. Distinguish embedded,
  unbound and public resources. Compare forwarding and disconnects against `ComplexDataBuilder`.

## B4 - Reusable network components

1. Normalize unique whitespace-free parameter spellings, keep exact IDs in XML. `empty` is an editable
   passthrough chain. `?` selects one branch (lowest audio precedence). Resolve named modulation sources
   by slot and special `Bypassed` targets without inventing parameter records.
2. Braced `using` and `define` attach collections and properties to the expression's root container.
   Materialize a chain for a leaf that needs its own interface. Keep nested parameter ownership and wiring.
3. `template Name<T, Target>` accepts both binding forms. Treat arguments as caller-scoped prototype
   bindings, not text substitution. Each occurrence expands independently; concrete instances retain
   placement checks. Accept audio and cable arguments, nested calls and forward references. Reject wrong
   arity, recursion and incompatible uses. No scalar formals, defaults, variadics or library imports yet.
4. Extend the pilot catalogue and container projections per the metadata plan. No runtime changes.
5. Compare the 15 builtin registrations in StaticNodeWrappers.cpp (mid_side, dry_wet, feedback_delay,
   bipolar_mod, freq_split2-5, softbypass_switch2-8) against DSL fixtures. Compare topology, parameters,
   ordered links and canonical round trips, ignoring random colours. Defer provenance and execution.

Implemented and checked against the builtin C++ recipes (not a live HISE run). See the
[fixtures](../../tools/snex_compiler/graph_tests/templates/) and
[Debug verification instructions](../../tools/snex_compiler/README.md#graph-compiler-handoff-development).
For the factory's unconnected bipolar output, the baseline recipe ends at `control.pma`. The additional
`TemplateComposition.snex` demonstrates the complete `BipolarMod<Generator, Target>` version.

```cpp
template Twice<T> = T -> T;
template Modulate<G, Target> = modchain:(G -> core.peak => Target);
using Filter
{
    Graph:Twice<filters.one_pole>;
};
export
{
    Graph:Modulate<core.ramp, (@a, @b)> -> (math.mul[@a] + math.mul[@b]) -> Filter;
};
```

`@env.Gate` on the source side resolves a named output, not the Gate input. The ordered XML switch slots
remain authoritative. For existing inputs use `@life.KillVoice` to address `Kill Voice`. New parameters
with spaces can preserve a literal XML ID via `Band1[ID:"Band 1", Range:20 .. 1000 .. 20000]`; the ID
must normalize to the declaration spelling. This is not a display name or arbitrary alias.

### Parameter records and container inventory

Implemented pilot: `Frequency[Range:120 .. 1000 .. 12000, Interval:0.5, Value:440]` customizes an
existing node parameter, including via `.class` and `@id`. `Gain:-6` is shorthand for `Gain[Value:-6]`.
Cascade individual fields. Resolve instance ranges and defaults before linking `<=>`, including fan-out.
Two bounds request a linear range. Omitted interval retains the factory step; `Interval:0` clears it on a
target. Use `Range:0 .. -18` for descending bounds or `Range:-18 .. 0, Inverted:true`, not both.
Use sorted bounds and the inversion flag internally, then the existing swapped scriptnode XML bounds.
Do not change runtime range handling. Test [ParameterRecords](../../tools/snex_compiler/graph_tests/ParameterRecords.snex).

Inventory: `NodeContainer.cpp` registers 28 `container.*` factories. `NodeContainerTypes.h` distinguishes
three `ParallelNode` types from the serial implementations. Group by authored child relationship:

- Serial sequence: `chain`.
- Parallel children: `split` (sum), `multi` (channel partition), `branch` (select by Index).
- Serial context: `modchain`, `midichain`, `no_midi`, `offline`, `soft_bypass`, `sidechain`, `repitch`.
- Frame: `frame1_block`, `frame2_block`, `framex_block`.
- Block: `fix8_block`, `fix16_block`, `fix32_block`, `fix64_block`, `fix128_block`, `fix256_block`,
  `fix_blockx`, `dynamic_blocksize`.
- Oversampling: `oversample2x`, `oversample4x`, `oversample8x`, `oversample16x`, `oversample`.
- Special case: `clone` authors one prototype, then replicates it in serial, parallel or copy mode.

Preserve the empty chain in XML;
`ValueTreeBuilder` supplies `core::empty` at export. Named source outputs should use ordered catalogue
labels (`CustomNodeProperties::addModOutput`), not input parameter names. Envelope output 1 is Gate even
though the node can also have a Gate input. Keep template operand insertion separate from prototype reuse.
Use the HSC examples as topology references, not a requirement for website-level cosmetics in normal DSL.

## B6 - Constants, expressions and cable semantics

B6.1-B6.6 implemented. See `Constants.snex`, `InlineExpressions.snex`, `Matching.snex`,
`RawCables.snex`, `Conversions.snex` and `TemplateEndpoints.snex` under
`tools/snex_compiler/graph_tests`.
The parser captures bodies. `dsl_Evaluator.cpp` checks typed declarations and lowers each occurrence in context.
`dsl_OperatorScaling.cpp` chooses PMA output scaling from linked endpoints before serialization. Negative
signal division uses reciprocal multiplication because math.div silences negative divisors. Maintainer check:
verify the inverse editor and interpreted/exported scaling. Structural round trips do not verify live DSP.

- B6.1: `const value N = 16;` or `const value N { 16 };` is a literal only (signed numeric, string,
  boolean, hex). Reject aliases here; `using Count = N;` aliases any constant kind. Declare before use,
  graph-local, case sensitive. Substitute compatible literal positions, not arbitrary source text.
  Capture balanced expression bodies and original locations without parsing a second math language.
- B6.2: `const range R = 0 .. N;`, `const range Midi { 0 .. 127, Interval:1 };` and
  `const range Bipolar<X> = -X .. X;`. Optional positive interval; explicit parameter interval wins.
  Bounds, midpoint and inversion use existing rules. Scalar formals on range, operator and expr only;
  literal arguments or earlier immediate constants, no computed constants or typed delegation.
  `Range:R` projects into parameter records. Only nodes with Value accept its fields directly;
  real node members take precedence. Merge fields before resolving effective parameters.
- B6.3: `const operator Half { *= 0.5 };`, `const expr Abs { Math.abs(input) };`. No assignment form.
  Per occurrence evaluate signal/cable context after expansion. Anonymous braces classify as range,
  compound operator or formula. Ranges in cables become control.minmax2norm, not audio nodes.
  Resolve +=, -=, *=, /= (reject zero divisor) to existing math primitives or PMA add/multiply;
  expand editable operand bounds minimally, preserve factory defaults. No folding. Infer a single
  scaling context across adjacent cable operators from actual endpoint contracts; prefer unscaled
  when required, diagnose unknown/incompatible cases. General formulas use math.expr/control.cable_expr;
  structural checks and token-aware substitutions only. Prefer compact reverse syntax only when lossless.
- B6.4: generalize `<=>` to consecutive edges, inherit right to left until `=>`; value flow
  stays left to right. Allow unscaled targets. Reject outgoing `<=>` on a normaliser even for equal ranges.
  Resolve inline and named edges identically across declarations. Reject matching cycles with a path.
  Inherit range, default and display unit, never current Value. Clamp inherited out-of-range factory defaults.
  Explicit range fields must agree. Explicit DefaultValue and Unit override inheritance and are required
  for fan-out disagreements in those fields. Require compatible ranges and labels on all matched targets.
  Share converter mode input ranges with the UI; use actual converter metadata, not parameter names.
  `Rate <=> control.converter[Mode:Freq2Ms] => @smoother.SmoothingTime;` inherits 20..20000 Hz,
  midpoint 1000, interval 0.1 and clamped default 20, not the final milliseconds range.
  XML does not store arrow provenance. Reverse only infer matches that reproduce the serialized fields.
- B6.5: four separately verified milestones before cloning. Preserve legacy runtime conversion. Structural
  tests are not live interpreted/exported parity tests; maintainer verifies HISE and exported DSP.
  1. Catalogue v3 (see SCRIPTNODE_METADATA_PLAN.md). Complete native units for registered nodes only.
  2. Add control.minmax2norm mirroring minmax's six parameters and editor. Only Value is unscaled.
     Sort crossed bounds and toggle inversion, threshold at equality (1 at or above), clamp before and
     after existing convertTo0to1 including polarity. Bare ranges lower to these actual parameter values,
     not legacy normaliser input ranges. Correct legacy docs: normaliser forwards a numeric position as
     normalised modulation, not raw-domain conversion. `|=>` inserts one unscaler per occupied switch
     slot, shared by its fan-out. Reverse only when identity, ordering, configuration and wiring survive.
  3. Unit literals and positional attributes `Rate[{ 20 .. 20000 }, $hz]`, unit-bearing named ranges,
     `const convert Period { Frequency -> $ms };` and anonymous conversions. One native mode per
     conversion; source bounds configure Value, destination bounds supply unit only. Explicit range to
     $norm/$midiNorm uses minmax2norm, inverse uses minmax, before unit lookup. $midi is raw notes;
     Midi2Freq consumes $midiNorm. Preserve native Freq2Norm. Append normaliser to raw typed conversions
     producing $norm/$midiNorm only, never rewrite explicit nodes. Custom `{ $hz -> input * 2 -> $ms }`
     lowers to cable_expr. Trust annotations; $any only in custom contracts. Infer expression formals in
     `const convert C<E> { $hz -> E -> $ms };`, accept named expr, aliases and specialised expr alongside
     scalar arguments. Defer domain arguments. Compatible assertions erase without emitting DSP nodes.
  4. Resolve linked cable types after operator inference. Normalised modulation can feed any slider,
     including raw inputs. Unknown units do not warn; resume checking when units become known. Preserve
     units through plain formulas. Percent is compatible with gain and pitch independently, not transitive.
     Norm and midiNorm interoperate. Native units outrank display overrides. Match type-only units too;
     conflicting inferred units warn once. Warn on known mismatches, physical raw into normalised processors
     and repeated normalisation with known static bounds outside 0..1. Unsupported conversions are errors.
     Share structured findings across passes. Diagnostic-only Autofixer before NetworkWriter: no source
     or graph mutations. Include statically provable missing MIDI parent and both AllowCompilation cases.
     Deduplicate repeated warnings at the consumer, not in the compiler. CLI and LSP show unambiguous hints;
     defer applying fixes. Keep domain checks independent of runtime scaling.
- B6.6: template endpoints and read-only editor integration. Verified with the Debug SNEX tools,
  graph round trips and local Tree-sitter parses and capture queries. Zed installation still needs
  the grammar revision pinned in the external extensions repository and a live editor check.
  1. `Target.FreqRatio` requires a caller node reference, not a selected endpoint. Allow bare uses
     alongside member selection, forwarding through nested calls and the same positions as concrete
     members. Carry declaration IDs and locations in UriError callstacks for errors and warnings from
     templates, using, define and constants. Keep all diagnostics until presentation.
  2. Share current-document symbol bindings and linked cable facts with editor tooling. Recover useful
     facts from incomplete input; no stale results, speculative template inference or interval arithmetic.
  3. Hover endpoints, conversions and arrows (units, runtime scaling, declared/inherited ranges,
     provenance, raw adapters, fan-out and warnings). Complete native conversions from signatures and
     custom outputs including $any. Navigate definitions and references, including formals. No rename.
  4. Refresh C++-derived Zed grammar and captures through B6.6. Test editor behaviour and regressions.
  Defer namespaces, general parenthesized wrappers, scalar graph arguments and compile-time arithmetic.

## C4.5 - Clone authoring before C5

Deferred until after [interactive graph development](INTERACTIVE_GRAPH_PLAN.md).
H0/H1 are implemented. H2/H4 and X0/X1 work experimentally. Next: X2 property placement.

1. Declare logical `clone.serial<N>(T)`, `clone.parallel<N>(T)`, `clone.copy<N>(T)` mapping to
   container.clone with fixed SplitSignal. Map clone.spread/scale/harmonics/random/triangle/fixed/nyquist/
   ducker/toggle to control.clone_cable modes; clone.pack and clone.forward use their native counterparts.
   Distinguish event, Gamma, external data and active-count capabilities (notably Toggle and Ducker).
2. Capacity N differs from NumClones. Always create a parameterless chain per clone. Preserve an authored
   module inside it. Forward a single child's public parameters, require explicit ID paths for multiple
   children. Apply assignments and ranges before replication. Remap IDs and internal wires per copy.
3. Inject implicit broadcast via clone.forward; explicit distribution/pack. Verify scaling, macro targets
   and cross-boundary rules. Synchronize dependent counts and ranges, respecting exporter target order.
4. Check count limits/defaults, nesting, shared external data, cross-bank fan-out and divergent XML before
   defining policy. Reverse only proven replicated structures. Preserve exporter and runtime behaviour.
   `tools/snex_compiler/graph_tests/clone.snex` is an exploratory scratchpad, not an acceptance fixture.

## X - Bidirectional network conversion (follow-up, not a parser prerequisite)

For a live source-backed network, use the [interactive X0-X2 plan](INTERACTIVE_GRAPH_PLAN.md).
Existing values follow effective definitions. Moves follow invocation spans. Missing annotations should
follow authored configuration by group, never changing another instance. Keep the source map transient.
Do not use the canonical emitter to rewrite the user's file after a visual edit.

The following is deferred offline conversion work, not the live editing architecture.
The first in-memory round trip belongs to B. Later add `snex_compiler convert` between DSL and XML.
Define root selection, preserve mixed files and reject unsupported states instead of silently dropping them.
Test the maintainer's `script_fx` fixture: offline xfader and cable expression, wet reverb/mul and dry
single-child gain chains named `wet` and `dry` with IDs `chain` and `chain1`, repeated colour `0xFFB1B259`,
current parameter value 0.64 and nested routing `Curve => (@mul, @gain.ResetValue) | @gain.Gain`.

- Preserve IDs, names, order, hierarchy, parameter state, comments, presentation, external slots and wiring.
  `Name != ID` suggests a meaningful decomposition, not proof of reuse. Use `define` for addressable
  instances. Simulate the allocator before suppressing IDs. Avoid inventing classes or common subgraphs.
- An optional versioned `<DSL>` child after the root `<Node>` may retain `using` expressions and
  instance mappings, explicitly applied `.class` definitions, `@id` property groupings, all structured
  constant declarations, use-site bindings with arguments and anonymous typed conversion annotations. Network values
  always win. Apply local overrides after edits, ignore stale references and fall back to explicit structure
  if the abstraction no longer fits. No embedded source or runtime dependency. Verify editor save, cleanup,
  rename, duplication and ID remapping; metadata must not affect export, runtime or DSP change detection.
- Preserve authored grouping first. Without provenance, consider extracting more than six non-default
  properties into an `@id` block. Use deterministic ordering. Match ranges, simplify defaults and inline
  offline stages only when the network can be reproduced. Do not remove intentional containers or change
  implementations as a formatting operation. Verify edits remain localized.
- Once syntax settles, test `XML A -> DSL B -> XML C -> DSL D -> XML E`: A, C and E must be equivalent
  editable networks; B and D must match byte for byte. Test editor reload, direct export without editor
  repair and DSP equivalence separately. Report missing facts back to the metadata plan.
