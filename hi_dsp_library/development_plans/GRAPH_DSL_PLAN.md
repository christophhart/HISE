# Declarative scriptnode graph DSL

Status: M0 and M1 implemented. B and X share a minimal round-trip prototype. Milestone B of the
[SNEX roadmap](../../hi_snex/development_plans/SNEX_META_PLAN.md).
Input: the [metadata pilot, phase 1a](../../hi_snex/development_plans/SCRIPTNODE_METADATA_PLAN.md).
Output: a scriptnode network ValueTree or canonical DSL. SNEX generation is a later downstream step.

## M1 - Parser handoff

Use the [Debug CLI fixture](../../tools/snex_compiler/README.md#graph-compiler-handoff-development).
Start in `hi_dsp_library/dsl/dsl_Compiler.cpp`, `scriptnode::dsl::Compiler::compile`.
The parser derives from `hise::TokenIterator<GraphToken>`. `input.source` contains the resolved block body. Use
`input.locationAt(offset)` to map a body character offset to the original document. Uncaught lexical
`TokenLocation::Error` is mapped at the preprocessor boundary. The prototype prints network XML and
reconstructed DSL in Debug, then reports that SNEX generation is not implemented. Never substitute DSL
for SNEX. The eventual adapter returns executable source and a public node record for later blocks.
`hi_snex/unit_test/snex_GraphFoundationTests.cpp` exercises the adapter with a test callback.

## Goal and boundaries

Let authors describe topology, processing contexts and connections without positional access paths or
container boilerplate. Embed the DSL in explicit `#graph` blocks. Keep raw templates first-class.
The DSL describes scriptnode networks, not template instantiation. The AST represents authored intent;
the existing network ValueTree represents the instantiated graph. XML serializes that tree. No additional
runtime, graph IR or artifact format is needed.

```text
DSL -> Parser -> GraphAST -> Validator -> NetworkWriter -> network ValueTree
DSL <- Emitter <- GraphAST <- NetworkReader             <- network ValueTree
                                                            |
                                             cppgen::ValueTreeBuilder (downstream)
                                             C++ DLL today, wrapped SNEX later
```

The prototype handles a single named graph, simple nodes, grouped chains, oversampling and channel
metadata. The remainder is design intent, not a supported grammar. Revisit syntax before expanding the
fixture suite. Do not infer export compatibility from the editor loading a tree: it may supply defaults.

### Parser boundary: preserve intent before lowering

1. **Authored declarations:** retain source spans, leading comments, alias definitions and use sites,
   literal kinds, instance annotations and ordered connection groups. Do not expand aliases in the parser.
2. **Linking and network writing:** instantiate fragments and resolve scoped IDs, public configuration, ports, ranges,
   resources and presentation. Keep canonical factory paths and typed values, not generated type names,
   access expressions or injected wrappers. Retain the origin of each instance separately from its identity.
3. **Target lowering:** check eligibility for the selected target, then produce a concrete emission plan.
   XML conversion must not require a SNEX binding. Conversely, an XML-capable node is not necessarily
   compilable. Missing target support is an error only for a requested target.

Only `Compiler` and `PassBase` are public in `scriptnode::dsl` (`dsl_Compiler.h`, `dsl_Pass.h`).
`dsl.cpp` includes the implementation files at global scope. Each declares its own nested namespaces.
`GraphAST.cpp` defines `Base` and `GraphAST`. `dsl_Parser.cpp` owns the vocabulary. `NetworkHelpers.cpp`
precedes both network passes. `dsl_Compiler.cpp` contains the validator and orchestration.
Keep serialization mappings in the network passes and catalogue; the emitter only writes DSL.
Use JUCE and `hise::ValidatedJSON`. No dependency on `hi_snex`, `DspNetwork`, `MainController` or backend UI.
A future SNEX-side adapter can consume the network and reuse `PassBase`, not the private AST.

Add `HISE_INCLUDE_GRAPH_PREPROCESSOR`, independent of compiler and documentation flags. Default on for
backend, opt in explicitly for `snex_compiler` and `snex_playground`, optional for frontend, off for project
DLLs. Guard declarations, implementation and tests consistently. Allow structural metadata without full
documentation. A consumer of already expanded source or SNOB does not need the translator. Run only on
authoring or compilation threads.

## M0 - Extract the shared token iterator

Before implementing the graph parser, extract the reusable lexer and cursor from
`hi_snex/snex_parser/snex_jit_TokenIterator.h` into `hi_tools`. M0 is independent of the metadata pilot.
Share lexical infrastructure, not an AST, grammar or compiler state.

- Provide `TokenIterator<Vocabulary>` with `match`, `matchIf`, lookahead, `skip`, `seek`, source spans,
  whitespace and comment handling, identifiers, literals and parsing errors. Keep the existing recursive
  descent model. The vocabulary must be available when the constructor reads the first token; do not rely
  on virtual dispatch during construction.
- Compose each vocabulary from `BaseToken` plus language-specific keywords and operators. Define common
  spellings once, expose the combined vocabulary for matching and completion, and keep token names lexical
  (`arrow`, not `chainConnector`). Preserve canonical pointer identity across translation units, including
  compatibility aliases. Match the longest operator across both sets regardless of declaration order.
- Keep `snex::jit::ParserHelpers::TokenIterator` as a thin derived adapter. Preserve `JitTokens` access and
  existing SNEX location tracking, profiling and diagnostic behavior. Leave `TypeInfo`, `VariableStorage`,
  operator overloads, side effects, variadics and preprocessor argument parsing in `hi_snex`. Do not move
  SNEX build flags or compiler dependencies into `hi_tools`.
- Keep cursor locations lightweight. On a diagnostic only, `createUriLocation()` copies `uri` and
  `processorId` from the source context and supplies a zero-based character index, leaving `line` and `col`
  unresolved (`-1`). Translate fragment and macro offsets to the original document before resolving lines.
  No per-token URI strings, line scans or `CodeDocument` construction in the shared lexer.
- Verify existing SNEX token streams, lookahead and diagnostics before adding graph grammar. Test a minimal
  independent vocabulary, overlapping operators (`:`/`::`, `-`/`->`), keyword boundaries, comments,
  numeric literals, errors at index zero and stable token identity. Run documented Debug SNEX regressions.

**Exit:** existing SNEX parsers use the shared base without syntax changes. A second parser can inherit
`TokenIterator<GraphToken>` and dispatch declarations with `matchIf(GraphToken::graph)` without SNEX.

## SNEX embedding contract

Illustrative target syntax, not currently supported. The SNEX preprocessor owns the delimiters, directives
and macro expansion. The graph compiler receives one resolved string per active block plus source mapping.

```cpp
#graph
#if HI_QUALITY
    graph x = oversample<4>:math.tanh;
#else
    graph x = math.tanh;
#endif

node MyProcessor
{
    graph: x,
    metadata: { fixChannels: NUM_MAX_CHANNELS }
};
#endgraph
```

- Integrate in `hi_snex/snex_parser/snex_jit_PreProcessor.cpp`. Recognize standalone delimiters outside
  comments and literals. Reject nested, unmatched and unterminated blocks. Ordinary SNEX outside the block
  keeps its existing preprocessing behavior. No DSL declarations outside the delimiters.
- Allow normal SNEX directives **inside** a block. Use the existing conditional stack, definition environment
  and macro evaluation in source order, including extra definitions. Do not treat the raw body as one opaque
  `TextBlock` that hides directives. Accumulate active, expanded text across the constituent blocks. Do not
  parse each branch separately. At the matching end, pass the entire resolved body to `dsl::Compiler` once.
  Neither delimiters, directives nor inactive declarations reach it. Do not re-expand the emitted templates.
- Allow a conditional around the whole block and balanced conditionals within it. Reject conditionals that
  cross a delimiter. Skip inactive graph blocks entirely, including the root check. Preprocessor failures
  remain SNEX diagnostics. The graph vocabulary has no reserved voice symbol.
- Allow multiple active blocks per translation unit, each with exactly one `node` root. Only completed
  node types cross block boundaries, never fragments, internal IDs or wiring. The graph compiler has no
  preprocessor state or dependency on SNEX.
- Keep an origin map through inactive lines and length-changing macro substitutions. Map expanded values to
  the invocation and later tokens to their original columns. Use the same block ranges for editor context;
  offer graph completions inside the delimiters, using active declarations even before linking succeeds.

**Integration fixture:** run the example with `HI_QUALITY` set to 0 and 1 and `NUM_MAX_CHANNELS` set to 2.
Assert a single resolved `graph x` per run, the selected topology, numeric channel count and no duplicate ID.
Also test nested `#if`/`#elif`, a block-local `#define` before use, an invalid DSL expression in a skipped
branch, a wholly inactive block, unmatched boundaries and a diagnostic after a shortened macro expansion.

## Composition across blocks and entry point selection

```cpp
// test.snex
#graph
node someInternal { graph: math.tanh };
#endgraph

#graph
node test { graph: someInternal[stage] -> math.mul };
#endgraph
```

- Compile active blocks in source order. Each successful invocation returns ordinary template source, its
  source map and an owned public structural record. The caller publishes that record to a translation-unit
  catalogue overlay for subsequent blocks, not to the global builtin catalogue. Reject duplicate type names
  and forward references. Failed, inactive and previous compilations must not leak declarations.
- Resolve a published component like a registered leaf, including its voice signature, public parameters,
  callbacks and local external slots. Do not flatten its internals. Test separate instances of `Band[lo]`
  and `Band[mid]`: `mid.Gain` can address a public parameter, not `mid.filter.Gain` inside the implementation.
  Route outer resources to published slots; keep ownership and mappings local to each component.
- Emit `template <int NV> struct someInternal ...` and `template <int NV> struct test ...`. Neither block
  generates a global instance or free callbacks. Pass the expanded translation unit to the existing
  `--wrap-node` transformer with the original instance ID (file stem `test` for `test.snex`). No `export`
  keyword, last-block rule or graph-specific root selection. The matching class can also be handwritten.
  Test a helper declared after the matching class, and preserve the ordinary missing-class diagnostic.

## Graph language

Use seven declaration keywords: `using`, `graph`, `parameters`, `connections`, `metadata`, `external_data` and
`node`. `using` names a configured type, `graph` names a reusable topology and `node` defines the complete root.
Simple graph declarations use `graph name = expression;`. Structured declarations
use `keyword name { ... };`. Root fields accept named declarations or inline bodies; `graph:` also accepts
an expression. Example input and illustrative downstream type (not output of the DSL emitter):

```cpp
graph signal = math.mul[drive] -> oversample(factor:4):math.tanh;
node MyProcessor { graph: signal };
```

```cpp
container::chain<parameter::empty, math::mul<NV>, wrap::oversample<4, math::tanh<NV>>>
```

`oversample<4>:math.tanh` and `oversample(4):math.tanh` must give the same specialization. An annotation names an instance;
it adds no DSP storage. Target spelling is subject to verified bindings. Source expansion alone does not
establish that a target accepts or correctly executes a particular wrapper.

### Composition and scope

| Syntax, tightest first | Meaning |
|---|---|
| `(...)`, `[id]` | Explicit group, local instance name |
| `wrapper(args):term` | Apply a processing context to one term, stacking right to left |
| `A -> B` | `container::chain`, serial |
| `A + B` | `container::split`, copy input and sum outputs |
| `A \| B` | `container::multi`, partition channels |

Flatten consecutive identical operators into one variadic container. Preserve explicit nested groups and
subgraph boundaries. `A -> oversample<4>:B -> C` wraps only B. Use `oversample<4>:(B -> C)` to wrap both.
A single leaf is not an implicit one-element chain. `frame_x:A` needs no argument list. In
`oversample<4>[os]:math.tanh[shape]`, `os` names the wrapper and `shape` names its child.

```text
graphDeclaration := 'graph' identifier graphOptions? '=' expression ';'
graphOptions     := '(' graphOption (',' graphOption)* ')'
graphOption      := 'parameters' ':' references | presentationKey ':' value
references       := identifier ('|' identifier)*
usingDeclaration := 'using' identifier '=' specialization ';'
expression     := multi
multi          := split ('|' split)*
split          := chain ('+' chain)*
chain          := term ('->' term)*
term           := specialization annotation? (':' term)? | '(' expression ')' annotation?
specialization := qualifiedName arguments?
qualifiedName  := identifier ('.' identifier)*
arguments      := '<' positionalList '>' | '(' (namedList | positionalList) ')'
namedList      := identifier ':' value (',' identifier ':' value)*
annotation     := '[' identifier ']'
```

Use `.` for qualified DSL names, not blind text replacement. Keep `::` inside raw template arguments,
decimal points and connection paths distinct. Positional values may include balanced nested type expressions.
Keep the prototype grammar small: reject ambiguous or unsupported expressions with a source location rather
than attempting to parse all of C++. In parentheses a leading identifier followed by a single top-level
`:` selects named arguments. Otherwise use positional slots. Do not mix styles in a specialization.
Parameter declarations have their own grammar with a leading range and named options.

### Properties, presentation and comments

```cpp
// Rectify before applying the offset.
graph myChain(vertical:false, colour:0xFFFF8800) =
    math.expr(code:"Math.abs(input) * 2.0")[rect] -> math.add[offset];
```

- Use the existing argument syntax for known node properties. Strings and enums require quoted literals,
  e.g. `mode:"Linear"` or `mode:"Cosine Half"`. Keep case and spaces. Booleans are `true`/`false`;
  types remain unquoted. Preserve literal kind and span before `var`
  conversion so the linker can distinguish a bare identifier from a quoted value. Do not parse expression
  strings as graph syntax. Check their implementation separately per target.
- `graph name(...)` accepts fragment parameters and root presentation. Allow applicable named presentation keys
  on individual instances as well. Use `colour`, `vertical`, `folded` and `showParameters`. Never consume
  positional DSP slots for these or change the DSP type. Reject unknown or inapplicable keys. Instance-only
  annotations may accompany an alias use, e.g. `Gain(colour:0xFFFF0000)[input]`.
- Capture leading comments before consuming the declaration or term. Attach a graph comment to its root,
  a node or wrapper comment to that instance, and a `node` comment to the published root. Retain comments
  before wiring as authored text even if XML has no equivalent. Keep separate origins when roots coincide.
  The M0 iterator's `lastComment` retains just the latest comment and can be stale. Consume and clear it;
  use source gaps or graph-specific trivia collection for consecutive lines and comments before `->`.
  Test multiline comments, quoted `//`, inactive branches and no accidental reuse on later declarations.
  Do not change SNEX comment behavior. XML carries comment text, not the original delimiters or spacing.

### Configured type aliases

```cpp
#graph
using HQ = oversample(factor:4);
using Gain = core.gain;
graph x = HQ[first]:math.tanh;
graph y = HQ[second]:Gain[level];
node Example { graph: x -> y };
#endgraph
```

- `using` inside a graph block binds one immutable leaf or unary wrapper specialization. Register it in the
  block's declaration table only. Reject name collisions, cycles, instance annotations on the declaration,
  wiring, composed wrapper aliases and DSP argument overrides at use sites. Presentation-only arguments
  are the exception. Ordinary SNEX `using` is unchanged.
- Bind the public arguments once. A wrapper alias leaves exactly the injected
  child slot open. Require `:` and a child at each use; reject `:` on a leaf alias. Instance IDs on the
  wrapper and child remain distinct. No implicit root, emitted SNEX alias or cross-block alias publication.
- Expand each use into a fresh instance with its own access path, connections and configuration calls.
  Compare against inline specializations. Point invalid configuration at the declaration and incorrect
  application at the use site. Preserve both spans for diagnostics after expansion.

### Configuration resolution and emission

Resolve both argument spellings against the public configuration signature in the metadata plan. Positional
order is public argument order, not target template order. All values must be known at specialization; a
setter binding is not runtime automation. Apply explicit expansion defaults, otherwise preserve native omission.
Reject skipped interior template arguments without a known expansion. Never expose injected children as keys.

NetworkWriter maps authored configuration to network state. The following target binding rules apply
only downstream in code generation, not in the DSL emitter. Translate enum values,
place template arguments and children by target index, and collect setter calls by instance and phase. Use
binding order within a phase, not named argument order. Freeze these decisions before emission. A missing
binding, value mapping, safe access path or lifecycle hook is a link error. Never move a call to a different
phase or emit it twice because a parent container already forwards the callback.

**Prototype fixture, not a builtin:** define a synthetic wrapper with an injected child, a template argument
`quality`, and two `BeforePrepare` setters. Map public `Soft` to the fixture's `Mode::Soft` enum.

```cpp
using Colour = test.colour(amount:0.25, mode:"Soft", quality:2);
graph pair = Colour[a]:Gain -> Colour[b]:Gain;
```

Use the `Gain` alias above in the same fixture block. For each instance expect the equivalent of
`test::colour<2, core::gain<NV>>`, then `setMode(Mode::Soft)` and `setAmount(0.25)` in that order immediately
before each forwarded `prepare`. Check distinct targets, repeated preparation, omitted optional setters and
identical output after reordering named keys. Use a fixture with a verified forwarding point. Reject unsupported
nested hooks. Only template emission and this setter proof are required now. Reserve `Constructor` and
`BeforeSetExternalData` for later; diagnose unsupported layers explicitly.

**Future scope:** FFT contexts should use ordinary unary wrapper bindings, not new grammar. Verify child
processing domains and context callback forwarding before supporting spectral chains. Offline analysis passes
have their own lifecycle and result dependencies; do not lower them to audio chains. Leave scheduling, result
handling and custom computation in handwritten SNEX. No offline syntax or dependency inference in this pilot.

### Graph aliases, voices and connections

```cpp
graph detector = core.peak[peak] -> math.clear;
graph attenuator = math.mul[att];
connections wiring { peak -> att.Value };
node MyNode { graph: detector + attenuator, connections: wiring };
```

- Parse into an immutable declaration library with unresolved references and source spans. Check syntax
  and duplicate declaration names now, not target existence or parameter semantics. `node` invokes the
  linker, not another reusable fragment. Reject nested roots. Expand reachable graphs into fresh instances.
- Structured `graph` fragments can bind reusable local `parameters` and `connections` and expose namespaced
  parameters such as `low.Gain`. Resolve their internal wiring separately per instance. Resolve all wiring
  before final type emission: a connected instance may need a different type from an unwired alias.
- Voice template requirements are not arguments in the DSL or properties to recover from XML.
  `ValueTreeBuilder` chooses whether and where to inject `NV` using node capabilities and target context.
  Separately diagnose illegal polyphonic use when the deployment context is known.
- Unnamed references expose unambiguous IDs to the containing scope. Named references introduce a path:
  `band[low] + band[high]` permits `low.filter.Frequency` and `high.filter.Frequency`. Reject ambiguous
  names, duplicate local IDs, cycles and missing endpoints. Never identify an instance by type alone.
- Resolve target parameters using the rules below. Consult verified output, scaling, index and wrapper access
  facts. In the example the peak is at child path `[0, 0]`, not `[0, 1]`; the multiplier is at `[1]` before
  wrapper access adjustments. Preserve fan-out order. Reject unsupported conversions or unknown contracts.
- Emit connection-bearing types as required (including `wrap::mod` where appropriate), then bind after
  child construction and before applying defaults. Do not reconnect in `prepare()` or `reset()`. Keep
  connections instance-owned. No static connection optimization in the prototype.

### Fragment parameters and range notation

```cpp
parameters my_params
{
    Gain(-100 .. -12 .. 0, interval:0.1, unit:db);
    Frequency(20 .. 1000 .. 20000, default:440, unit:hz);
    Stepped(0 .. 5, interval:1);
    Values("Off" .. "On", default:"Off");
};

graph myGraph(parameters:my_params, vertical:false) = math.mul[a] -> math.mul[b];
```

- `graph name(parameters:my_params) = expression;` is shorthand for a structured fragment with the same
  `graph` and `parameters` fields. Accept `parameters:public_params | internal_params` using the merge rules
  below. Store references until linking; attach them independently to each instance. Declaring a range does
  not implicitly connect it to a child or publish it on the outer processor.
- Parse the range first, stopping at `,` or `)`. Omit the `range:` label in canonical output; accept it
  explicitly in the same first position. This is a parameter-specific production, not a general relaxation
  of specialization syntax. Keep `ID = range;` as shorthand and `node.Parameter: value` for local assignments.

```text
parameter    := ID '(' ('range' ':')? range (',' option)* ')' ';' | ID '=' range ';'
range        := signedNumber '..' signedNumber ('..' signedNumber)? | string ('..' string)+
option       := identifier ':' value
```

- Two numbers give linear bounds. Three give min, midpoint, max. Require strictly increasing finite values;
  reject a fourth number at its separator. Preserve the midpoint (value at normalized 0.5) until skew
  lowering. It is not the default. `interval:` is a separate positive step, never a bracket suffix.
- Quoted lists define ordered labels with indices 0 through N-1 and implicit step 1. Reject mixed label and
  numeric ranges, duplicate labels and explicit intervals on labels. Validate `default:` against the range
  or label set. Reject duplicate or unknown options. Unit symbols (`db`, `hz`, `ms`, `tempo`, `pan`,
  `percent`, `st`) select `parameter::pod::TextValueConverters`, not implicit range or value conversions.
  Verify the `Semitones` dispatch in `data::getValueToTextConverter()` before advertising `st` support.
- Recognize `..` in the graph vocabulary without changing ordinary SNEX numeric lexing. Use spaces around
  the separator in fixtures; account for greedy decimal scanning before accepting compact forms like `0..5`.

### Merging parameter and connection declarations

```cpp
node MyNode
{
    graph: signal,
    parameters: public_parameters | internal_params,
    connections: root_cables | internal_cables
};
```

- In the `parameters:` and `connections:` fields of a `node` or structured `graph`, accept a single inline
  body as before, or one or more named declarations of the matching kind separated by `|`. Keep both
  keywords plural. Do not extend merging to `metadata` or `external_data`.
- Parse an ordered list of references with individual spans. At link time concatenate the declarations
  left to right within the receiving instance's scope, exactly as if written in one body. Never mutate the
  originals. Preserve public parameter order, internal assignments, cable order and all output groups.
- Apply ordinary single-body validation across the merged contents. Reject unknown or wrong-kind references,
  duplicate public IDs and conflicting assignments with both locations, not silent last-wins overrides.
  Test equivalence to inline bodies, reuse in independent scopes and a merged cable containing `a -> b | c`.
  The field-level `|` merges declarations; inside a connection RHS it still separates source outputs.

### Connection expressions

```cpp
using Fader = control.xfader(mode:"Linear", outputs:2);
graph signal = Fader[fade] -> math.add[add1] -> math.add[add2] -> math.add[add3];
connections wiring { fade -> (add1 + add2) | add3; };
node Example { graph: signal, connections: wiring };
```

```text
connection := source '->' outputList ';'
outputList := group ('|' group)*
group      := '_' | fanOut
fanOut     := target ('+' target)*
target     := endpoint | '(' fanOut ')'
```

- Reuse the token vocabulary, not the audio precedence rules. Here `->` separates the source from the
  entire RHS, `+` fans one value out in order and `|` advances the output index. `_` reserves an entire
  disconnected output. Keep an ordered list of target lists, including empty groups. Do not flatten it.
- At link time check the source's actual output count. The example maps output 0 to `add1.Value` then
  `add2.Value`, and output 1 to `add3.Value`. A bare target is legal only with exactly one eligible public
  parameter. Otherwise require an explicit path and report the candidates. A source must be an instance,
  not its configured type alias. Test `a + b | c`, `a | _ | c`, invalid counts and ambiguous targets.
- For a multi-output source lower the groups to `parameter::list`, using `parameter::chain<InputRange, ...>`
  for fan-out and the verified range-aware binding for each target. Preserve empty outputs and singleton
  lists where required by the source. Compare `control::xfader::callFadeValue` and
  `ValueTreeBuilder::parseParameter`: changing output count changes fade values. XML uses ordered
  `SwitchTargets` with per-output `Connections` for this fixture. Do not require a working SNEX xfader
  binding to parse or round-trip this structure.

### Root contract and external data

```cpp
metadata properties { NumAudioFiles: 1, NumFilters: 1 };
external_data resources
{
    AudioFiles: 0 -> sample_player[0]
    Filters: 0 -> hp[0], 0 -> lp[0]
};
```

- Allow at most one `metadata` and one `external_data` configuration per block, attached to its root. Validate
  declared constraints against processing requirements. Emit the verified static constants, methods and
  wrappers for the target. Custom leaf types require a verified structural contract in strict mode; do not
  confuse the root contract with a declaration of every child type.
- Parse groups `Type: INT -> nodePath[INT], ...`. The next type starts a new group. Use plural names from
  `ExternalData::getDataTypeName(t, true)` and counts from `getNumIdentifier(t)`. The left index is public,
  the right index local, both per type. Permit fan-out, reject conflicting sources and invalid slots.
- Public counts are explicit, never inferred from child consumption. Keep embedded, unbound and external
  resources distinct. Unmapped internal meters do not create public slots. Check per-type ownership rules.
  Compare root forwarding, per-child remapping and disconnect behavior with `ValueTreeBuilder` and its
  `ComplexDataBuilder`. No dependency on that builder or second set of host data holders.

## Diagnostics contract (implement with the scanner)

Use `hise::UriLocation` and `hise::UriError` from `hi_tools/hi_dev/UriLocation.h` from the first fixture.
Return ordered diagnostics, not a single flattened `Result` string. Accept the source identity and origin
from the caller. Keep original character spans for tokens, argument names and values, operators, aliases
and endpoints through every pass. Return partially resolved locations as described in M0. `charIndex`
counts original document characters, not UTF-8 bytes or generated source positions.

Only consumers needing line and column resolve them. With an existing editor document, call
`UriLocation::fillLineAndCol(doc)`, which constructs a `CodeDocument::Position` from `charIndex` and calls
`fillLocation(position)`. The helper is GUI-guarded; headless formatting can resolve against the original
source on demand without introducing a GUI dependency. Test one-based line and column after resolution,
including a nonzero fragment origin, LF/CRLF, tabs and non-ASCII source.

For example, the following expression fragment starts at document origin and includes four leading spaces:

```text
    fix(3, 5): math.unknown
```

Expected compact SNEX presentation (both errors in one pass):

```text
Line 1(5): sn_graph error: fix: argument amount mismatch. required: 1 (channelCount)
Line 1(16): sn_graph error: Unknown node math.unknown
```

- Create `UriError::fail("sn_graph error: ...")`, call `fillLocation()` with the original location and set
  `sourceType` to `UriError::Compilation`. Do not put `Line ...` in `errorMessage`. Present compact locations
  at the SNEX boundary only. The shared `toMessageWithLocation()` uses `Line N, column C`; do not change it.
- Point arity and missing-slot errors at the qualified name. List exposed slots in signature order, never
  the injected child. Point unknown or duplicate names at the offending key, bad values at the value and
  unresolved connections at the failing endpoint. Render catalogue errors in DSL terms, not JSON paths,
  expanded template names or internal indices. Detect duplicates before converting to `var`.
- Separate structure parsing from argument validation. An invalid wrapper must not hide an independent
  error in its child. Recover at balanced term or declaration boundaries, suppress dependent cascades and
  report in original source order. No partial source or downstream compilation after any error.
- Keep an output-to-input span map for successful expansions, including unchanged text after multiline
  replacements. At integration, remap downstream compiler errors to the originating DSL token or enclosing
  declaration when generated glue has no exact token. Preserve compiler attribution; only translator errors
  get the `sn_graph error:` prefix. Keep alias use sites distinct from definitions.
- Pin message, severity, source, URI, processor ID, line, column and character index separately in tests.
  Repeat the fragment inside a multiline `#graph` declaration after an earlier macro expansion, and test
  the compact renderer independently. Never hardcode the example column for differently spaced inputs.

## Implementation order and checks

1. **Graph parser and declarations.** Accept resolved block text, origin mapping, target dialect and structural
   lookup. Subclass the M0 iterator and dispatch the seven keywords in a recursive descent statement loop.
   Test empty input, missing or duplicate roots, malformed delimiters and forward references. No partial
   output on failure. Test the graph compiler directly without SNEX preprocessing.
2. **Topology.** Parse expressions into ordered leaf, reference, wrapper and container nodes with source
   spans. Test operator precedence, explicit grouping, repeated identical types and variadic flattening.
3. **Link and specialize.** At the root, look up qualified identities using the shared catalogue. Map values to
   exposed slots in order. Detect duplicate names before building a `var`. Project a `ValidatedJSON` scheme
   per evaluation and validate public arguments before target lowering. Handle omitted
   defaults explicitly. Keep type text distinct from integer tokens; leave C++ type checking to the compiler.
   Require verified signatures in strict mode. Never guess a missing binding. Test reordered names,
   invalid symbols and arity.
4. **Wrappers.** Insert the child into its declared slot. Test child-only, child-first fixture, stacking,
   wrapper versus child identity and grouped operands. Verify both spellings in the golden pair. Test configured
   leaf and wrapper aliases, rejected overrides, diagnostic spans and the setter fixture above.
5. **Reuse.** Resolve aliases, hierarchical IDs and independent instances.
   Check that a second use with different wiring cannot mutate the first. Two fragments may both declare
   `[gain]`; merging them unnamed fails at link time, not declaration time. Suppress cascading `gain.Value`
   errors. Verify named instances resolve independently. Detect generated-name collisions.
6. **Connections.** Start with one verified binding, then repeated types and fan-out. Compare full expanded
   types, access paths and constructor statements, not only parsed trees. Add negative fixtures for unknown
   targets, unsupported outputs and parameter mapping errors. Test sparse declared indices.
7. **Interfaces and semantic checks.** Test `parameters` IDs, ranges, defaults, order, public mappings and
   `external_data` sharing. Propagate channel, voice and processing constraints. Resolve final wrappers and
   freeze a linked node containing only concrete bindings. The emitter should not resolve user names or
   discover user errors. Check accepted strict-mode fixtures against the actual compiler in milestone D.
8. **Export and review.** Keep SNEX and C++ differences in `ValueTreeBuilder`, including dependent template
   access. Pin input/output fixtures for both where bindings exist. Return missing structural facts to the
   metadata plan, not node-specific exceptions. Source comparison is not execution verification.

## CLI: expand-graph

Expose the shared SNEX preprocessing and graph expansion path as soon as the embedding adapter is ready.
This is the first integration test surface, not a second parser or a dump of wrapped/exported SNOB source.

```sh
snex_compiler expand-graph --input:test.snex
snex_compiler compile --input:test.snexpanded --wrap-node
snex_compiler expand-graph --input:test.snex --output:high/test.snexpanded -DHI_QUALITY=1
```

- Default to a sibling file with the extension replaced by `.snexpanded`: `test.snex` produces
  `test.snexpanded`. Honor explicit `--output` paths. Never rename generated classes to match an override.
  Keep the original stem for `--wrap-node` so the transformer still selects `test`.
- Register `.snexpanded` as ordinary SNEX source in CLI input handling, not a new artifact format.
  The file contains readable source, not a serialized graph. It must compile without the original `.snex`
  file or another graph expansion pass. Expansion alone does not require a matching entry class.
- Reuse the normal input and include context, repeatable numeric `-D` handling and diagnostics. Preprocess
  the complete translation unit and emit readable, deterministic SNEX including surrounding handwritten
  code and required imports. Replace each active block in place. No graph syntax, generated timestamps,
  machine-specific paths or dependency on the original DSL. Do not wrap the node, compile, optimize, run
  DSP or create a SNOB. Stop before export-only source transformations such as identifier shortening.
- Output is a snapshot of the selected definitions, not a promise of deferred graph specialization. Keep
  runtime-overridable SNOB preprocessing separate; do not silently freeze runtime choices during export.
- Protect the input from overwrite. On errors return failure with original source locations and leave any
  existing output unchanged. Document the command in `tools/snex_compiler/README.md` when implemented.
- In `tools/snex_compiler/test_cli_additions.py`, expand the same source with `-DHI_QUALITY=0` and `=1`.
  Compare against separate reviewed `.snexpanded` golden files, normalizing line endings only. Repeat a run to
  check determinism. Cover surrounding SNEX, no active block, invalid active versus inactive branches,
  original locations after macro substitution and failure without partial output.
- Test default sibling naming and explicit output paths. For a multi-block fixture, remove the temporary
  original after expansion, then compile `test.snexpanded` with `--wrap-node` and verify selection of `test`.
  Compare the public interface and DSP against direct compilation of each original configuration. Keep
  textual regressions usable even before the generated templates can execute.

## X - Bidirectional network conversion (follow-up, not a parser prerequisite)

```sh
snex_compiler convert --input:test.snex --output:MyNode.xml
snex_compiler convert --input:MyNode.xml --output:test.snex
```

- The minimal in-memory round trip is part of B. File conversion and full fidelity remain in X, separate
  from `expand-graph` and XML-to-SNOB deployment. Use the existing network ValueTree schema and catalogue
  bindings, not a new file format or a live `DspNetwork` in the CLI. Define explicit root selection and
  name mapping for differing file stems; never silently change component identity.
- First support one resolved root, known factories and representable features only. Preserve IDs, topology,
  parameters, current values, ranges, ordered wiring, slot ownership, comments and supported presentation.
  Preserve non-default UI settings by default. Omit a value only when its default is verified. Reject or
  report unrepresentable state rather than silently discarding it. Protect existing mixed source files.
- Once syntax settles, compare normalized ValueTrees after network -> AST -> DSL -> AST -> network.
  Separately compare ASTs after DSL -> AST -> DSL -> AST, ignoring source positions. Check presentation, then
  verify HISE can load, edit and save the XML. Include shared slots, grouped xfader connections, expression
  strings, colours and a leading comment. Verify equivalent DSP separately for executable bindings.
- Canonical conversion is not exact source recovery. XML need not encode aliases, macros, inactive branches,
  surrounding handwritten SNEX or formatting. Initially allow equivalent inline specializations. Investigate
  `TemplateNodeFactory` for reusable graph creation, not persistent alias identity: it clones and remaps IDs.
  Before promising lossless source updates, test provenance survival through HISE load/edit/save/duplicate.
  Later consider matching against the original source, retaining unchanged aliases, inlining divergent uses
  and updating just the selected block. Refuse ambiguous updates. Never hide authoring data in `Comment`.

## Handover

**B -> C:** review complete expansions for a wrapped chain, reusable aliases, the setter fixture and a wired graph.
Require deterministic output and actionable failures with no compiler or live graph. Keep the fixtures for
later execution. Do not wait for full library coverage. HISE unit tests remain maintainer-run.

**D:** integrate at the SNEX authoring boundary before ordinary compilation and artifact creation. Compare
expanded and handwritten templates using the [network plan](../../hi_snex/development_plans/SCRIPTNODE_NETWORK_TO_SNOB_PLAN.md).
Start with verified serial graphs. Split syntax can be tested now, but split execution remains ineligible
until parallel block and frame semantics are proven. Evaluate generator adoption only in milestone F.
