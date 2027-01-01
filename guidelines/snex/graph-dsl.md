# SNEX graph DSL

Developer-internal. A `#graph` block describes a scriptnode network, not a SNEX function.
The preprocessor selects active code
(including `#if` branches). The graph ID defaults to the filename stem; `#graph <Name>` overrides it.
Use exactly one `export` per block. Names are case sensitive. End declarations, body properties and rows
with `;`. Separate bracket attributes with commas. See the [parser](../../hi_dsp_library/dsl/dsl_Parser.cpp)
and [source fixtures](../../tools/snex_compiler/graph_tests/). Examples below include fragments.

On the empty Script FX landing page, **Create new DspNetwork (.xml)** starts a visual network.
**Create new SNEX graph (.snex)** starts a graph with `export core.gain;` and opens its source.
Both use `DspNetworks/Networks`. **Create library (.snexlib)** opens a standalone library under
`DspNetworks/Libraries` without attaching it to the processor. Enter `tone` or a release such as
`tone.1.0.0` without the extension. To use its starter export in a graph, write `import tone;` followed
by `export tone::Gain;` between `#graph` and `#endgraph`.

The dropdown lists one item per network ID: `Drive (DspNetwork)` for XML, `Drive (SNEX graph)` for
SNEX, or `Drive (detached DspNetwork)` when both exist and XML takes precedence.

To inspect a network in the experimental backend, right-click its root and choose
**Export Node > Compile to DSL**. This also works on networks loaded from DSL. It saves the current
visual graph, including unsaved graph edits, to
`DspNetworks/Networks/<root_id>.snex` and copies a call such as
`const var d = Engine.createDspNetwork("Drive");`. Choose `Drive` from the network dropdown and press F5.
The script call is optional; use it in `onInit` to select a network explicitly or get a script reference.
If `Drive.xml` also exists, XML still owns the network. To use the DSL instead, back up the XML outside
`DspNetworks/Networks`, remove the override and press F5. Confirm before replacing a file; export does
not update an open editor buffer. For inspection without writing a file, use `snex_compiler convert --input:Drive.xml --stdout`.
To inspect the network XML of a single active graph, use `snex_compiler convert --input:Drive.snex --stdout`.
The snapshot describes instances and connections, not the original templates or source expressions.
It omits known defaults: for example, `control.xfader[Mode:Linear]` becomes `control.xfader`, but
`control.xfader[Mode:RMS]` keeps its mode. Explicit `AllowPolyphonic` stays because omission inherits
the host's polyphony.

```cpp
#graph <Drive>
.level { NodeColour:0xFFB1B259; };
@drive { Gain:6; Smoothing:10; };
using Gain = core.gain[.level];
using HQ = oversample<4>;
define @drive = Gain;
export
{
    Graph:@drive -> HQ:math.tanh -> Gain[@output, Gain:-6];
    Parameters:{ Volume <=> @output.Gain; };
};
#endgraph
```

## Composition and identity

Audio operators, tightest first:

- `A -> B`: serial chain. `A + B`: process in parallel and sum.
- `A | B`: partition channels between children. `A ? B`: select one branch by zero-based `Index`.
- Group and configure a result: `(empty ? math.mul ? math.add)[@choice, Index:1]`.
  `empty` is a zero-child passthrough chain, not silence.

`wrapper:term` binds before audio operators and nests right to left. Use `HQ:(A -> B)` to wrap both.
- `chain`, `modchain`, `offline`, `soft_bypass[SmoothingTime:15]`, `sidechain`, `repitch` and
  `dynamic_blocksize` use the corresponding physical container.
- `midi:core.gain` uses `container.midichain`. `no_midi` suppresses MIDI throughout its subtree;
  nesting `midi` inside it cannot restore delivery.
- `framex_block` uses the surrounding channel count. `fix_blockx[BlockSize:128]` uses a property
  (powers of two from 8 through 512). Both retain their physical identity on XML import.
- Dedicated fixed forms: `frame<2>` (`Channels`: 1 or 2),
`fix_block<32>` (`BlockSize`: 8, 16, 32, 64, 128 or 256) and `oversample<4>` (`Factor`: 2, 4, 8 or 16).
`oversample[Factor:4, Dynamic:true]:math.tanh` forces dynamic operation. Wiring `@os.Factor` also selects
it; wiring `FilterType` alone does not. Factor 1 requires dynamic mode. The runtime control uses exponents
0..4, not literal factors. See [Oversampling](../../tools/snex_compiler/graph_tests/Oversampling.snex)
and [all ordinary container mappings](../../tools/snex_compiler/graph_tests/GraphWrappers.snex).

- `using` names a reusable expression, wrapper or pipeline. Each use creates fresh nodes, not a shared endpoint.
- `define @id` creates one instance. Place a processing instance exactly once as `@id` in the audio graph.
  Cable references do not place copies. `core.gain[@level]` assigns an ID at the point of use.
- IDs inside reusable expressions are local. Name occurrences to disambiguate `@left.level.Gain` and
  `@right.level.Gain`. Forward endpoint references work. Do not rely on generated XML IDs.
- `using`, `define` and `template` accept `= expression;` or `{ Graph:...; ... };` with an owned interface.
  `export Voice;` or `export @voice;` promotes that interface. `export { Graph:Voice; };` adds an outer one.

```cpp
template Twice<T> = T -> T;
template FourPole<T> = Twice<Twice<T>>;
template Ratio<Target> = control.pma => Target.FreqRatio;
using Voice
{
    Graph:core.file_player[@player] -> FourPole<filters.svf>;
    Parameters:{ RatioControl <=> @player.FreqRatio; };
};
```

Graph template arguments bind in the caller: audio expressions, endpoints and cable groups such as
`(@a, @b)`. Pass a node (`Ratio<@first>`) for member selection, not an already selected parameter.
Formals can also source `Connections` rows. See
[TemplateEndpoints](../../tools/snex_compiler/graph_tests/TemplateEndpoints.snex)
and [component recipes](../../tools/snex_compiler/graph_tests/templates/).

## Properties, classes and parameters

Use `.level` to import a property class in brackets or `.level;` in a body. `@drive { ... };` configures
an authored ID; it does not create it. Precedence, low to high: catalogue defaults, inherited settings,
classes left to right, ID selector, inline settings. Parameter fields merge individually. Duplicate direct
keys fail; collection rows concatenate and are checked together.

- Use catalogue names. `Gain:-6` means `Gain[Value:-6]`. Choices accept exact strings (`Mode:"Cosine Half"`),
  unambiguous symbols (`Mode:CosineHalf`) and verified indices (`Type:LP` or `Type:0`). Quote free text.
- Node fields include `Name`, `Comment`, `NodeColour`, `ShowParameters`, `Folded`, `IsVertical`, `Bypassed`
  and `Locked` (hide children). Only a leading `/** ... */` can supply an automatic `Comment`.
  An explicit `Comment` wins. `//` and `/* ... */` stay private. `AllowCompilation` is a network setting.
- `Parameters:{ Level[Range:-18 .. 0, DefaultValue:-6] => @gain.Gain; };` declares a public control.
  Wiring is optional. `Band1[ID:"Band 1"]` preserves spaces; the whitespace-free spelling must match.
- `Frequency[Range:120 .. 1000 .. 12000, Interval:0.5, Value:440]` customizes an existing input.
  On nodes with `Value`, range fields can be given directly unless a real member takes precedence.
- Two distinct bounds give a linear range. An interior third point (the middle number) sets the value at
  normalized 0.5, not the default. Use `Range:0 .. -18` or `Range:-18 .. 0, Inverted:true`, not both.
  `Interval` is a positive step; omit to keep the factory step or use `Interval:0` to clear it on a target.
- Unmatched graph controls default to `0 .. 1`, `DefaultValue` to the minimum and current `Value` to the
  default. See [ParameterRecords](../../tools/snex_compiler/graph_tests/ParameterRecords.snex).

## Standalone library tests

Use `snex_compiler test-library --input:MyLibrary.snexlib` to validate a library without a consumer.
A library without runs only needs to compile. In `#lib`, interleave parameterless `void` calls with cable
checks. Use `run` in both `#lib` and `#graph` for cables; the previous `test` statement is no longer accepted.
Only `#lib` accepts method calls.

```cpp
int count = 0;
void setup() { count++; }

#test
enum unit_tests
{
    /** Setup ran exactly once. */
    setupCount
};
/** Check the state shared by the declared methods. */
void verify() { Console.expect(count == 1, unit_tests::setupCount); }
#endtest

#lib
run setup();
run 0.0 => { 1.0 - input } => 1.0?;
run verify();
#endlib
```

`run` selects what to execute: any root `void name()` function, including production functions such as
`setup` above. Calls share one fresh instance per invocation, in declaration order, even across cable runs.

`#test` selects what to compile. It behaves like `#if 1` during the library's test pass and `#if 0` during
production validation and imports. It introduces no scope. Put test-only helpers, includes and `unit_tests`
inside it. You can also use it inside a struct to expose an inspection method only during testing.
Tests can use private code. Imported libraries never have their tests enabled.

Use a separate enum index for each assertion. Hover and failure reports use Javadoc on `run`, then on the
method or single referenced `using`, then the method name or cable expression. An enum member's Javadoc
supplements its name. Bare `?` observations get distinct probe numbers within the block. See the
[complete example](../../tools/snex_compiler/fixtures/LibraryTests.snexlib).

### F5 in a library editor

F5 saves external files, validates the library in isolation and runs its declared tests. A private file
uses its owning release; choose one if several releases share that file. No consumer is required.

- Success rebuilds **one** processor that actually uses the release: the navigation source, otherwise the
  current workspace consumer, otherwise the first matching watcher. A tab's UI connection is not enough.
- A compilation error fails that processor like a root script error and stops the old DSP. The previous
  dependency chain and graph selection remain available for retry. Fix the source and press F5 again.
- If compilation succeeded but an assertion failed, the consumer is not rebuilt or stopped.
- An external save refreshes editor information, not tests or live DSP. Save changes in other tabs before
  relying on them for completion. Explicit F5 is required to apply the new library to the processor.

To check recovery, load the [two-release example](#try-library-navigation-in-hise) in two processors.
Follow `Saturator` from the first to `Drive` and break its declaration. F5 should fail only the first
processor. Repair it and press F5 in the same tab. Then add `run 0.0 => { 1.0 - input } => 0.0?;` before
`#endlib` in that release. F5 should report the failed assertion without stopping playback. Change the
expected value to `1.0?` and retry.

## Live cable values in HISE

Put a bare `?` in a cable, compile the graph and open the file containing the marker. Live values are
available with or without the interpreter. The number is the latest value emitted at that point, before
mapping to the destination. It is not a trace or a test assertion.

For example, save `DspNetworks/Libraries/wire.snexlib`:

```snex
#lib
using Level {
    Graph:math.mul[@m];
    Parameters:{ Mix => { *= 0.5 } => ? => @m; };
};
export Level;
#endlib
```

Use it in `DspNetworks/Networks/Wire.snex`:

```snex
#graph <Wire>
import wire;
export {
    Graph:wire::Level[@left] -> wire::Level[@right];
    Parameters:{ Left => @left.Mix; Right => @right.Mix; };
};
#endgraph
```

Move `Left` to `0.5` and `Right` to `1.0`. In `wire.snexlib`, look for `@left: 0.250` and
`@right: 0.500` on the `Mix` line. The header selector appears for multiple instances. Choose one to
isolate its values, or `All instances` to compare them. `+N` counts additional readings on a busy line.
Recompile after editing a probe. A standalone library without a running consumer has no live values.

## Cable tests and observations

Use `snex_compiler test-cables --input:MyNetwork.snex` or pass a `.snexlib` file. Each active cable `run` in
`#graph` or `#lib` runs in a disposable JIT network, not an interpreter. The runner prepares once per
statement and injects each input in order. Only the requested file's tests run, not those of imported
libraries. Normal graph conversion does not execute tests. `?` in an ordinary cable marks an observation
point; the compiler adds a passive unscaled `analyse.cable_probe` target after scaling and unit inference
only when `enableCableProbes` is set. Production conversion omits these taps.

```cpp
const sweep normal { 0.0, 0.5, 1.0 };
const sweep inv { 1.0, 0.5, 0.0 };
using Inverter = { 1.0 - input };

run normal => Inverter => inv?;
run normal => control.xfader[Mode:Linear] => (inv? | normal?);
run 0.5 => Inverter => ? => { $gain -> $db } => -6.02 ~0.01?;
run {0.0, 0.5, 1.0}[sampleRate:48000] => { *= 0.5 } => {0.0, 0.25, 0.5}?;
```

Inputs use the same cable operators and parameter properties as `Parameters:`. `sampleRate` is a test
setting in Hz (default 48000), not a parameter field. Non-empty input and expected sweeps must match in
length. Each asserted output has its own expected values and absolute tolerance (default `0.001`). Only
`run` permits an expected value before `?`. Bare `?` prints an `[INFO]` value or sweep without adding
an assertion. Javadoc may label the test or an individual measurement. Missing delivery and failures
report the `?` location, branch, input and sweep index. A failure does not stop the rest of the sweep.

This targets parameter-driven scalar cables, not arbitrary audio nodes. The current JIT profile covers
formulas, arithmetic, converters, minmax scaling, normaliser/unscaler and linear xfader (2 to 8 outputs).
Unsupported node types or modes are errors, not a fallback to simulated results.

## Cables

```cpp
Graph:control.xfader[@xf] -> math.add[@a] -> math.add[@b] -> math.add[@c];
Parameters:{ Mix => @xf; };
Connections:{ @xf |=> (@a | _ | @b, @c); };
```

Cables bind to a term before audio composition: `core.peak => @level -> math.mul[@level]`.
All arrows carry values left to right. Only one source may drive an input.

- `=>` keeps the source range. `@level` as an input means `@level.Value`. A pipeline continues from the
  receiving node's output. Bare stages instantiate fresh controls; only auto-placeable stages can run
  inline offline. Place processing stages such as smoothers and `control.delay_cable` explicitly in `Graph`.
  For example, `core.peak => @delay.Value -> control.delay_cable[@delay, DelayTimeSamples:128] => @level.Value -> math.mul[@level]`
  lets the countdown advance with the audio. Each new value restarts the wait, so updates arriving faster
  than the delay can prevent output. The delay stores one pending value, not a queue.
- `<=>` matches the immediate input's range, step, labels, default and unit, never current `Value`.
  Matching propagates right to left through consecutive matches, stopping at `=>`. Explicit ranges must
  agree. Matched targets must agree on ranges and labels. Resolve differing fan-out defaults or units with
  `DefaultValue` or `Unit`. Matching cycles and outgoing matches from a normaliser fail.
- `|=>` inserts `control.unscaler` for raw values, one per occupied output shared by its fan-out.
- `(@a, @b)` fans out one output. `(@a | _ | @b, @c)` routes three ordered outputs, skipping the second.
  Slots, not targets, determine configurable `NumParameters`. Each target can continue a pipeline.
- `@env.Gate` can be a named output or an input depending on direction. `@sb.Bypassed` is a special target.
  Connect a routing send to a receiver directly: `@A.out => @B.in;`
  (see [ScopedFeedback](../../tools/snex_compiler/graph_tests/ScopedFeedback.snex)).

## Constants, expressions and units

```cpp
const value BASE = 4;
using FACTOR = BASE;
const range Bipolar<N> = -N .. N;
const range Frequency { 30 .. 500 .. 18000 $hz };
const operator Offset<X> { += X };
const expr Sat<G> { Math.tanh(input * G) };
const range Time { 0 .. 2000 $ms };
const convert Period { Frequency -> Time };
const convert Hz2Ms<E> { $hz -> E -> $ms };
```

Declare constants before use. `using` aliases any kind. `value` takes one literal (signed number, hex,
string or boolean). Only `value` and `range` allow either `=` or braces. Other kinds require braces.
Scalar arguments are literals or earlier values (`Bipolar<BASE>`). Conversions also accept named or
specialized expressions. A range can include a step: `const range MIDI { 0 .. 127, Interval:1 };`.

- `Offset<0.25> -> { /= 2 } -> Sat<BASE>` operates on audio. `A => { *= 0.5 } => @a;` operates on a cable.
  `+=`, `-=`, `*=`, `/=` lower to math nodes or cable PMA stages. Zero divisors fail. Formulas use `input`
  and lower to `math.expr` or `control.cable_expr`. A cable range (`=> MIDI =>`) normalizes via `control.minmax2norm`.
  Anonymous operators such as `{ += 0.2 }` appear folded with a compact label (`+0.2`) unless styled explicitly.
- `Rate[Frequency]`, `Rate[30 .. 500 .. 18000 $hz]`, `Rate[{ 30 .. 500 .. 18000 }, $hz]` and explicit
  `Range:` / `Unit:hz` fields describe controls. Units do not themselves convert values or change bounds.
- Units: `norm`, `hz`, `ms`, `seconds`, `samples`, `db`, `gain`, `percent`, `pitch`, `st`, `cents`, `midi`,
  `midiNorm`, `bpm`, `pan`, `tempo`. Native units take precedence over display overrides for checking.
- `Rate <=> Period => @delay.DelayTime;` selects a native conversion. Explicit bounds to `$norm` or
  `$midiNorm` normalize; the inverse expands to the given range. For native unit conversion the source
  bounds configure the input; destination bounds supply only the unit. Raw MIDI notes need normalization before
  MIDI-to-frequency: `=> { 0 .. 127 $midi -> $midiNorm } => { $midiNorm -> $hz } => @note`.
  Custom contracts (`{ $any -> input * 0.1 -> $midiNorm }`) trust annotations. `$any` is custom-only.
  Normalized modulation can drive any slider. `norm` and `midiNorm` interoperate. `percent` is compatible
  with `gain` and `pitch` separately, not transitively. Known mismatches warn; unsupported conversions fail.
  A compatible unit assertion adds no processing. Raw typed conversions producing `$norm` or `$midiNorm`
  append a normaliser; writing an explicit converter node does not. Warnings include conflicting inferred units,
  raw physical quantities entering normalized processors and double normalization beyond `0 .. 1`.
  Suggestions never edit the graph. See [Conversions](../../tools/snex_compiler/graph_tests/Conversions.snex).

## Imports and external data

`import Trimmer;` makes a wrapped `SNEX_NODE(Trimmer)` from the same source available in this block as
`Trimmer[@left]`. Declare its interface separately, not inside `#graph`:

```cpp
#parameters <Trimmer>
export { Level[0 .. 2 $gain, DefaultValue:1]; };
#endparameters
```

Declaration order sets `Parameters::Level` etc. Only value/range constants, aliases and one parameter
export are allowed. No wiring or current `Value`. Missing defaults warn and use the snapped midpoint.
See [Imports](../../tools/snex_compiler/graph_tests/Imports.snex) for the wrapped setter and slot declaration.

```cpp
NumAudioFiles:1;
NumFilters:1;
ExternalData:{ AudioFiles[0] => @player[0]; Filters[0] => (@hp, @lp); };
```

Declare public counts explicitly: `Num` plus `Tables`, `SliderPacks`, `AudioFiles`, `Filters` or `DisplayBuffers`.
Indices are zero-based. The public index is mandatory; omit the local index only for one known slot of that
kind. Fan-out and scoped targets work; each local slot has one owner.
See [ExternalSlots](../../tools/snex_compiler/graph_tests/ExternalSlots.snex).

## Source libraries

Project graphs can use expressions, components and templates from `DspNetworks/Libraries/`.
The [graph compiler](graph-pipeline.md#source-library-binding) expands them into the consumer's
network. No separate processor or SNOB is needed. In `analog.snexlib`:

```snex
#lib <filters>
using Drive = math.tanh;
export Drive;
#endlib

#lib
import filters as impl;
export impl as shaping;
export impl::Drive as Saturator;
#endlib
```

The unnamed block takes the file ID, `analog`. With `import analog;`, `Saturator`, `analog::Saturator`
and `analog::shaping::Drive` name the same declaration. `import analog as a;` exposes only `a`;
`import analog::Saturator as Sat;` exposes only `Sat`. A local declaration wins over an imported name.
Ambiguity between distinct imports is diagnosed at the use, not resolved by import order.

For example, save this as `Main.snex` and run `snex_compiler convert --input:Main.snex --stdout`
from the project root (with `project_info.xml`):

```snex
#graph <Main>
import analog;
template Pair<T> = T -> T;
export Pair<Saturator>;
#endgraph
```

Both placements get fresh nodes. To split the library, move the entry to `analog/analog.snexlib`
and the helper to `analog/filters.snexlib`. The helper can now use an unnamed `#lib`. Leave the
consumer unchanged. For a private helper, omit `export impl as shaping;` from the entry.

Keep top-level `define @id` instances in the consumer. IDs inside reusable components are local
per placement. Template arguments bind in the caller, while the body uses the defining library's
names. Syntax and name errors in imported blocks are reported even for unused declarations.
Unused templates are not instantiated; their node properties are checked on use.

With a project selected, complete `import ana` in `#graph` or `#lib` to discover `analog`, or type
`import analog:` to list exact pins. Completion help shows the selected release and the Javadoc immediately
before its entry `#lib`. Handwritten `#include <ana` offers library names, never pins.

### Try library navigation in HISE

Save these two files in `DspNetworks/Libraries` before opening the consumer:

```cpp
// tone.1.0.0.snexlib
#lib
/** Original drive. */
using Drive = math.tanh;
export Drive;
#endlib
```

```cpp
// tone.2.0.0.snexlib
/** Tone controls. */
#lib
import :1.0.0 as prev;
/** Public saturation stage. */
export prev::Drive as Saturator;
#endlib
```

In a graph consumer, complete `t::` below. Only the public alias should appear. Hover `Saturator` to
see the public help and forwarding path. F12 should open `Drive` in `tone.1.0.0.snexlib`, not the
forwarding statement. Use `import tone:1.0.0 as t;` instead and the available name changes to `Drive`.

```cpp
#graph
import tone as t;
export t::Saturator;
#endgraph
```

Use the HISE File Browser to edit a `.snexlib` or its private `.snex` file. Opening a shared private
file directly offers an owner selector when several releases include it. Navigating to the file from a
resolved use carries that release context. Completion in `#test` includes test helpers; production
consumers do not see them. Save dependencies before opening consumers. No automatic import is inserted.

For example, if `template Level<T> = T[Gain:-3];` is exported by `analog.snexlib`, then
`using Left = Level<core.gain>; using Right = Level<math.clear>; export Left -> Right;` after
`import analog;` fails because `math.clear` has no `Gain`. The error points to `Gain` in the library,
with `Right` and its consumer invocation in the callstack. Use `snex_compiler expand` to inspect the trace.

Imports are not re-exported automatically. `export *;` publishes local declarations only.
`export impl::*;` forwards public members, with explicit exports taking precedence. A bare same-source
wrapped node import still takes priority over a supplied library of the same name.

### Composing releases

`import tone;` selects the highest numeric release or the sole unversioned entry. A pin such as
`import tone:1.0.0 as old;` requires that exact release. Do not mix numbered and unnumbered entries.
For example, `tone.1.0.0.snexlib` can keep a helper private:

```snex
#lib
using Helper = math.tanh;
using Stage = Helper;
using Chain = Stage;
export Stage;
export Chain;
#endlib
```

In `tone.1.1.0.snexlib`, reuse the public interface and replace one declaration:

```snex
#lib
import :1.0.0 as previous;
export previous::*;
export previous::Helper as Drive;
using Stage = core.gain;
export Stage;
#endlib
```

`Chain` still refers to the earlier `Stage`. Only an exact pin to another release of the same
family and block grants private access. Inside `#lib <detail>`, `:1.0.0` must find `detail` in
that release. A named export can publish `Drive`, but neither `previous::*` nor exporting the
namespace grants consumers access to `Helper`. Circular imports are errors.

### Wrapped SNEX nodes in source libraries

A library entry can include private `.snex` implementations. Put `template <int NV> struct N1`
with `SNEX_NODE(N1);` and its `#parameters <N1>` block in `nlib/N1.snex`, and similarly for `N2`.
For a complete node implementation see [Imports.snex](../../tools/snex_compiler/graph_tests/Imports.snex).
The entry at `DspNetworks/Libraries/nlib/nlib.snexlib` controls visibility:

```snex
#include "N1.snex"
#include "N2.snex"

#lib
import N1;
import N2;
using Both = N1 -> N2;
export N1;
export Both;
#endlib
```

A graph can use either public name. It cannot import `N2` from `nlib` separately.

```snex
#graph <Main>
import nlib;
export nlib::Both -> nlib::N1;
#endgraph
```

To debug two placements, replace the export above with `export nlib::N1[@left] -> nlib::N1[@right];`.
Enable interpreter debugging on `Main`, then open the original `N1.snex` and set a gutter breakpoint
on an executable statement in the process callback. With `All instances`, the header identifies the
placement that stopped. Step or resume there. Choose `@right` to skip `@left` on subsequent hits.
The selector filters both breakpoints and live cable values in the open document. Keep the library tab
open while debugging. Native calls still cannot be interrupted mid-call.

Handwritten SNEX can include the same library and use exported wrapped types by qualified name:

```cpp
#include <nlib>

template <int NV> struct Voice
{
    nlib::N1<NV> left;
    nlib::N1<NV> right;
};
```

Neither bare `N1` nor `nlib::N2` is exposed. `nlib::Both` is a graph expression, not a SNEX type.
Choose a library name that does not collide with a builtin include. For a pinned handwritten type,
use a DSL entry such as `compat.snexlib` with `import nlib:1.5.0 as old; export old::N1 as Legacy;`
inside `#lib`. Then `#include <compat>` exposes `compat::Legacy<NV>`. Do not put pins or aliases
in `#include` itself.

Quoted paths resolve relative to each including file. Shared helpers are included once per release;
cycles are errors. An unnamed `#parameters` block in `N1.snex` targets `N1`. Keep implementation
files private and use separate files for releases whose implementations differ.

### Native SNEX namespace exports

Use `export namespace` in the public entry block to share SNEX code without a node interface.
For example, save this as `DspNetworks/Libraries/containers.snexlib`:

```cpp
namespace storage
{
    template <typename T> struct midi_stack
    {
        span<T, 128> data;
        int size = 0;
        void push(const T& v)
        {
            if (size < 128)
            {
                data[size] = v;
                size++;
            }
        }
    };
}
namespace midi { struct EventIndex { int value = 0; }; }

#lib
export namespace storage;
export namespace midi;
#endlib
```

A raw `Test.snex` can use both names directly, without `#pragma snexclusive`. The C++ exporter
places linked namespaces outside `RawProgram` but inside the processor's namespace. Declaring a
namespace in the raw consumer itself still requires the pragma and opts out of C++ export.

```cpp
#include <containers>

storage::midi_stack<int> stack;
midi::EventIndex eventIndex;
int test()
{
    eventIndex.value = 3;
    stack.push(eventIndex.value);
    return stack.data[0];
}
```

- Publish one top-level block per name, in source order. Names need not match the filename.
  Put quoted `.snex` includes inside the block to split it across files. Nested names are public;
  surrounding private declarations are not injected. Keep each block self-contained. Put mutable
  state in struct instances, not at namespace scope, to avoid shared C++ storage.
- Angle includes use the latest release and make dependencies visible transitively. One compilation
  can include the same provider repeatedly but cannot combine different providers of the same name.
- Graph imports cannot instantiate or forward native namespaces. A mixed library can also export
  wrapped nodes. A pinned node uses its own release's local namespace definitions; its angle includes
  still select the latest release. Namespace exports themselves have no pins or aliases.

### Qualification and reserved names

Use `core.gain` for factories and `analog::Saturator` for library declarations in examples. Both
`.` and `::` qualify either kind: `core::gain` means `core.gain`, and `analog.Saturator` means
`analog::Saturator`. The same rule applies to selective imports and exports. Instance and template
member selection remains dot-only: `@output.Gain` and `Target.FreqRatio`.

A library cannot occupy a registered factory root such as `core`, `fx` or `filters`. If an existing
package is named `core`, use `import core as vendorCore;` and `vendorCore::gain`. Both `core.gain`
and `core::gain` still refer to the native factory. `project` is reserved for project nodes and
`hise` for future builtin source libraries.

## Limits and proposals

- Current limits: catalogue-backed factories and properties only. No graph-to-graph imports, recursive
  expansion, scalar graph formals, computed constants or arbitrary string choice ranges. Interpreted loading
  and editor write-back are experimental, not language guarantees.
- Proposals only: inline namespace declarations, clone banks and clone distribution. `clone.snex` is a scratchpad, not syntax.
