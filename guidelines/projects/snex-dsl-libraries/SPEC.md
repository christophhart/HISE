# Standing requirements - snex-dsl-libraries

## L0 selector and layout decisions

Bare imports select the highest numeric triple or the sole unsuffixed entry. Reject mixed numbered and unsuffixed entries for one ID in one scope. Pins require exact triples. Use relative quoted includes for private implementation trees, without special version directories. See the [resolution contract](reference/l0-resolution.md) for ownership, interfaces and fixtures. L1 implements these selection and layout rules.

## L1 discovery decisions

Match IDs and quoted paths exactly on all platforms. Reject case-only collisions. Report malformed filenames during discovery and reject the affected family without disabling unrelated packages. Diagnose and skip symbolic links rather than following them. See the [resolver example](reference/l0-resolution.md#l1-resolver-example).

## Builtin source library namespace

Use `hise::` for future builtin source library imports, for example `import hise::modulation;`.
Avoid `std::` to distinguish these libraries from the C++ standard library. This is a naming
decision only; L1 does not implement builtin imports or ship library content.

## L2 binding decisions

[Declaration binding](../../snex/graph-pipeline.md#source-library-binding) accepts supplied interfaces
or follows imports through a project snapshot. L4 consumes bound syntax to build network trees.

- Build nested namespaces by exporting imported blocks or aliases. No inline `namespace` syntax in L2.
  In `dsp.snexlib`, `import filters as impl; export impl as shaping;` exposes `dsp::shaping`.
- Allow `.` and `::` interchangeably for graph DSL qualification, not instance or formal member
  access. Prefer `.` for factories and `::` for libraries in documentation and generated suggestions.
- Reserve catalogue factory roots, `project` and `hise` as visible namespaces. An existing package
  colliding with a factory root can be imported under a different alias, e.g. `import core as vendorCore;`.
  The alias must not itself be reserved. The builtin `hise` domain is not a project package.
- `import modulation::Bipolar;` binds only `Bipolar`. It does not create a partial `modulation`
  namespace. Import the library separately to use the original qualified path.
- For a bare `import Trimmer;`, a same-source wrapped SNEX node wins over a project library of
  the same name. Installing a library must not change an existing node import.
- Deduplicate same-name candidates from imports and wildcard exports by original declaration
  identity, including defining scope and version. Retain each path's visibility and source ranges.
  Different declarations or versions remain distinct candidates; import order never breaks ties.

## L4 expansion decisions

- Keep top-level `define @id` instances in consuming graphs, not `#lib` blocks. Reusable library
  expressions and components may contain local IDs. Each placement owns independent nodes and endpoints.
- Check syntax, imports and names throughout reachable blocks. Check node properties and placement
  only when a body is used. An unused template with a bad property must not fail the consumer.
- Prove compatibility through playground graph compilation and CLI `convert`. Compare network XML
  structure, parameters, connections and placement identities, not rendered audio or SNOB generation.

### Compiler ownership review

The available `origin/snex-compile-performance` at `f4c24b47c` contains plans only. No registration,
unused-library or depth-scaling implementation needs merging. Keep the catalogue caller-owned. One
consumer compilation owns the L3 composition and parsed definitions, indexed once per resolved block.
L4 and L5 look up original declarations by defining document, version and block, not alias spelling.
Bind arguments in the caller and bodies in their defining scope. Specialize only on reachable uses;
do not register native nodes per import, flatten nested graphs or share mutable state across compilers.
Measure actual expansion counts separately from declaration binding and fresh placements. L5 retains
responsibility for handwritten SNEX type generation.

## L5 handwritten SNEX decisions

- Keep `#include <nlib>` unchanged. Resolve the public entry using the DSL's bare selection rule.
  Expose exported wrapped node types only under the library namespace, e.g. `nlib::N1<NV>`,
  never as bare names. A graph composition such as `Both` does not automatically become a SNEX type.
- Keep pins and aliases in the DSL. Do not extend handwritten include syntax. A compatibility
  entry can forward a pinned public interface or expose multiple releases under distinct names.
  Preserve each exported type's defining identity and version.
- Reject project library names that collide with builtin SNEX includes. Do not shadow builtins.
- Resolve quoted includes relative to the including document. Include each resolved file once
  per release, isolating different releases. Check active include cycles before deduplication.

```snex
// compatibility.snexlib
#lib
import analog:1.5.0 as previous;
import analog:2.0.0 as current;
export previous::Filter as LegacyFilter;
export current::Filter as ModernFilter;
#endlib
```

```cpp
#include <compatibility>

template <int NV> struct Voice
{
    compatibility::LegacyFilter<NV> a;
    compatibility::ModernFilter<NV> b;
};
```

### L5 exporter boundary

The [network exporter contract](../snex-network-to-snob/SPEC.md) already accepts eligible concrete
network trees through `ValueTreeBuilder` and `JitCompiledInstance`. A future type-generation proof
could start with a fully applied native chain with a closed parameter interface, no caller endpoints
and no host resources. Reuse exporter eligibility after graph expansion. Do not assume the `Both`
fixture qualifies: its network-local wrapped factories require source and parameter metadata absent
from XML. L5 exports the original wrapped type, not a generated type for a composition.

## L5.1 native namespace decisions

- `export namespace name;` in `#lib` publishes one local top-level SNEX namespace block.
  Allow multiple distinct names independent of the library ID. Reject missing or repeated blocks.
  The DSL need not enumerate members. No new SNEX keywords, graph nodes or DSL forwarding.
- Inject native source once per compilation, preserving names and type identity without `HiseLib_`
  remapping. Each block must be self-contained apart from includes and other available public
  declarations. Relative quoted content inside the block is part of it. Do not inject surrounding
  private helpers. Nested `detail` names are visible, not private.
- Angle includes use bare selection (highest numeric release or sole unversioned entry). Include
  dependencies first and expose their public namespaces transitively. Reject active cycles before
  deduplication. No namespace pins, aliases or side-by-side providers of the same namespace.
- Mixed libraries support both export kinds. Wrapped nodes compiled for graphs use their own
  release's local namespace source, even when pinned. Angle includes still select highest.
  Diagnose distinct providers of one namespace in the same compilation, not across independent
  compilations. Keep L5 wrapped type identity and graph visibility unchanged.
- C++ export refinement: preserve the linker's namespace prefix through preprocessing and emit it
  before `RawProgram` in the processor's namespace. Do not waive checks for user declarations.
  Keep state in owned struct instances, not namespace variables shared across C++ adapters.

```cpp
// data_containers.snexlib (illustrative storage fixture)
namespace containers
{
    template <typename T> struct midi_stack { span<T, 128> data; };
}
namespace midi { struct EventIndex { int value = 0; }; }

#lib
export namespace containers;
export namespace midi;
#endlib
```

```cpp
#include <data_containers>

template <int NV> struct myNode
{
    containers::midi_stack<span<float, 2>> updateTimeAndPosStack;
    midi::EventIndex index;
};
```

### Native parity gate

- Inventory native SNEX type registrations, including template families. Include types whose public behaviour can be implemented with ordinary SNEX state and operations. Record concrete reasons for exclusions such as borrowed host resources, required host identity or compiler-only semantics. Do not silently drop a candidate because a fixture fails.
- Load test-only implementations through `#include` and `export namespace` alongside the real native types. Do not call through to the native counterpart in the replica. Compare identical deterministic traces of public operations, including return values, reference outputs and observable state after each transition. Use exact comparisons for discrete results and documented precision-specific tolerances where needed for floating point.
- Cover at least `sfloat`, `sdouble` and `ModValue`, including ramp retargeting, reset, completion, repeated values and consumption of the change flag. Record any gaps separately from library linking failures. Production replacement, ABI and performance evaluation are separate follow-up work.

## L6 authoring and testing decisions

These decisions define the L6-L6.4 authoring contract. See HISTORY.md for implementation, acceptance and deferred live debugger verification.

### Implementation approach for L6-L6.4

The original implementation strategy was to start with real libraries before adding diagnostic or
navigation detail. Reuse compilation traces for errors. For runtime placement identity, first check whether
existing node identities distinguish repeated placements within the running network. Do not retain a second
DSL expansion hierarchy just to reconstruct a runtime callstack. Use concrete failures in authoring or
debugging to decide what additional information to retain.

### Language services and source locations

- Support consumers, `.snexlib` authors and private implementation files. Share resolved symbols, source ranges,
  documentation and invalidation across embedded and external services. Cover graph declarations, wrapped SNEX
  types and native namespaces and members. Coordinate graph completion and debugging with `snex-interactive-graph`
  H5.3. External editor presentation belongs to `snex-external-editor`.
- Discover libraries in DSL imports and SNEX angle includes. Offer pins only in DSL imports. Show the selected
  release and use Javadoc preceding `#lib` for release help. Otherwise suggest only visible symbols; no auto-imports.
- Navigate through aliases and forwarding to the original declaration in the resolved release. Hover shows the
  forwarding path and release, preferring public export Javadoc over the original declaration's documentation.
- For private files follow the navigation context. On direct open infer a unique owner or ask which library and
  release to use when ambiguous.
- Report errors in library code at the original failing library location. For placement-specific failures,
  include the consumer placement name and invocation location in `UriError::callstack`. No consumer argument
  highlighting is required. Preserve locations through includes, expansion and generation.
- For transformed handwritten SNEX, map generated lines to original URIs and line numbers using `SourceLines`.
  Exact columns are not required. Navigate via original declaration identity, not generated character offsets.
- Interpreter breakpoints stop on any placement by default, identify the active placement and allow filtering
  to one placement. Use one editor header selector for breakpoints and live probe readings, visible only with
  multiple placements. Default to `All instances`; label repeated readings by concrete ID and show `+N` for
  overflow. Do not retain an expansion hierarchy or require persistent selection across rebuilds.
- Refresh dependent diagnostics, completion and help on library F5 or external save, including same-version and
  transitive changes. Do not track unsaved buffers across documents. External saves do not execute tests.
  A project-wide snapshot refresh is sufficient. Use the existing ExternalScriptFile registry and processor
  watchers for resolved transitive library dependencies, not a second reverse index or polling system.
  External saves refresh editor state without automatically replacing running consumer DSP.

- Wire F5 and hover to the [DSL test results](#l52-dsl-cable-test-decisions) and [SNEX suites](#l53-snex-suite-decisions).

## L5.3 SNEX suite decisions

The standalone compiler owns execution and validation. L6 supplies the F5 trigger.

F5 compiles and validates the library independently of any consumer and runs explicitly declared tests in order.
Without tests the library pass only validates. Discovery and consumer imports do not run tests. Test-only
code stays out of consumers and exports.

For explicit library F5 in HISE, save external files first, as for HiseScript includes. From a private file,
validate its selected owning release. Only after successful validation and tests, call `compileFromF5()` on
one associated consuming processor. Prefer the navigation context, then the current workspace consumer,
then a matching watcher. A UI anchor alone is not a consumer. Never fan out to all processors. If there is
no consumer, stop after the standalone pass. On a library compilation failure, put the associated processor
in its normal root compilation failure state and stop stale DSP. Preserve the include chain, file watches
and retry target across failure so fixing the same file and pressing F5 recovers without reopening it.
A failed test assertion after successful compilation still blocks the rebuild without stopping running DSP.

```cpp
namespace mystuff
{
    struct SuperClass { int value = 42; };
}

#test
enum unit_tests { defaultValue = 0, assignment };

/** Checks default initialisation and assignment with one shared object. */
void testMyClass()
{
    mystuff::SuperClass obj;
    Console.expect(obj.value == 42, unit_tests::defaultValue);
    obj.value = 100;
    Console.expect(obj.value == 100, unit_tests::assignment);
}
#endtest

#lib
export namespace mystuff;
run testMyClass();
run 0.0 => { 1.0 - input } => 1.0?;
#endlib
```

- `run` replaces the L5.2 `test` statement in both `#graph` and `#lib`, without a compatibility alias.
  Cable runs work in both contexts. Handwritten suite calls are limited to `#lib` in L5.3.
- `#test` / `#endtest` is a compiler-controlled conditional, not a scope. Only the library under test enables
  it, equivalent to `#if 1` there and `#if 0` during discovery, imports, exports and production validation.
  Preserve ordinary name resolution, including within structs. Do not inject or reserve a namespace.
  Exclude test-only dependencies from consumers. Semantic errors in tests must not break imports.
- `run name();` invokes a root `void name()` function, whether production or test-only. It does not require
  a `#test` block. Tests may use private implementations. Do not automatically run helpers.
  Use directive Javadoc, then method Javadoc, then a generated suite description as host-side metadata.
  Retain `unit_tests` and indexed `Console.expect()` so one setup can serve multiple independently named assertions.
  Use Javadoc on each `unit_tests` member as its assertion description, falling back to the member name.
  Preserve the member identity and suite description separately.
- Use one fresh SNEX instance per standalone library run. Declared suites share mutable state in declaration
  order, like methods on one `juce::UnitTest` instance. Interleaved cable tests do not reset that state.
  A final suite may check an author-maintained call count with an indexed `Console.expect()`.

## L5.2 DSL cable test decisions

Test named and inline scalar cable expressions with `=>`, not audio chains with `->`. Use production transform
semantics for arithmetic, formulas, ranges and conversions. Leave full DSP graph testing to `snex_compiler`.
Implement both `#graph` and `#lib` here, building on `snex-graph-dsl` B6.5. Run tests on explicit authoring
compilation, not discovery or consumer imports. L5.3 extends the same reporting contract to SNEX suites.

```cpp
/** Inverts a normalised input and converts it to decibels. */
using Inverter = { 1.0 - input } => { $gain -> $db };

// Migrated to the L5.3 run keyword.
run 0.75 => Inverter => -12.0 ~0.1?;
/** Full input must produce silence. */
run 1.0 => Inverter => -100.0?;
run 0.2 => { += 0.3 } => { *= 2 } => 1.0?;

const sweep normal { 0.0, 0.5, 1.0 };
const sweep inv { 1.0, 0.5, 0.0 };
run normal => { 1.0 - input } => inv? => { $gain -> $db } => ?;
run normal => control.xfader[Mode:Linear] => (inv? | normal?);
run {0.0, 0.5, 1.0}[sampleRate:48000] => { *= 0.5 } => {0.0, 0.25, 0.5}?;
```

- Compile a disposable one-parameter network through the production graph-to-SNEX JIT, not an interpreter,
  a separate math evaluator or a full HISE network. Exercise the normal parameter setter, without audio processing.
  Preserve `Parameters:` semantics for input properties, `=>`, `<=>` and raw routing. Separate environment
  properties from parameter metadata: `sampleRate` defaults to 48000 Hz per statement, independent of the host.
- Prepare once per statement. Inject each input in order. A scalar is a one-element sweep. Use non-empty brace
  lists or immutable `const sweep` names on either side. Allow earlier numeric constants. Require equal lengths
  at each asserted endpoint. Support auto-placeable cable stages, `|` for output slots, `,` for fan-out and `_`
  for skipped slots. Expected sweeps are per output, not per input row.
- `<expected> [~<tolerance>]?` asserts at intermediate or terminal positions in tests only. Use inclusive absolute
  tolerance per probe, default `0.001`. Arm probes after preparation. Check delivery per injection and report
  independent failures with source location, branch, sweep index, input, expected and actual; continue the sweep.
  Reuse indexed `Console.expect()` reporting. No test nodes or test execution in production exports.
- Always parse bare `?`, including in non-test cables. After routing, matching, scaling and unit inference,
  attach `analyse.cable_probe` as a passive unscaled target on the source output. Observe the emitted value
  before destination mapping. Never change the original connection. Retain the `?` location and placement identity.
- Register `analyse.cable_probe` as a directly placeable, JIT-compilable node shared by mono and poly networks.
  Use this same node for observations and assertions, with no modulation output or audio processing. Only
  `setParameter<0>` (`Value`, unscaled) is public and triggers reporting. Hide the three harness-only setters
  from the HISE UI, public parameter list and DSL completion: `<1>` Tolerance (default `0.001`), `<2>` TestIndex
  (`-1` observes, non-negative indices select `unit_tests` assertions), `<3>` Expected (default `0.0`).
  Default to observation. Before each input injection set Expected on all assertion probes. Follow `analyse.specs` for
  the backend-only live numeric display, not its raw `NodeBase` or `UncompileableNode` compilation guard.
  Strip explicitly placed probes and their incoming connections from production exports without rejecting the
  network or removing other destinations on the same cable.
- Gate probe insertion on a compiler option, not `JUCE_DEBUG`. Enable it for ordinary live IDE graphs whenever
  `?` is present, independently of interpreter selection, as well as CLI debugging and explicit DSL tests.
  Skip insertion for ordinary offline conversion and production SNOB and C++ exports.
- Use `UriErrorLogger` with `UriError::SourceType::Log` (alias of `Debug`) and `UriError::Info`. L5.2 headless
  observations produce `[INFO]` with one scalar or brace-form sweep per probe. L6 routes live values to an
  `InplaceDebugValue` at the definition. Publish only the latest value through preallocated lock-free storage
  from audio callbacks; format and log off the audio thread. Strip authoring probes from production exports.
- For both forms use the same documentation for hover and failures: explicit Javadoc on `run` first, then the
  referenced SNEX method or DSL `using` declaration, then the test name or original cable expression. Do not
  arbitrarily inherit from multiple named transforms. Keep SNEX assertion names and source locations in failures.
- Associate each numeric assertion index with host-side metadata for the resolved test description and a separate
  assertion label. Prefer Javadoc immediately preceding the individual probe, otherwise use its source expression.
  Apply the same labeling to bare `?` observations by source identity, not the shared `-1` mode sentinel.
  Keep descriptions out of the JIT program and probe parameters.

## Proposed requirements (not approved)

### Compilation boundaries

- Discovery, version selection and import binding must not compile DSP. Parsing and indexing declarations for diagnostics, documentation and completion must not eagerly instantiate unused types or templates.
- Preserve the defining library's resolved identity and version through aliases, re-exports and friend imports. Make them available to specialization lookup, not just the visible import spelling. A cache is not required. If used, invalidate affected entries on source or dependency changes even when the version is unchanged.

### Source-level library model
- Libraries supply declarations rather than running processors or compiled modules. Consumers compile the definitions they use into their own programs. Imports must not instantiate DSP, publish nodes in the scriptnode factory, register libraries as project processors or require a separate runtime SNOB.
- Extend the existing templates, components and same-source node imports described in the [graph DSL reference](../../snex/graph-dsl.md). L2-L5 implement the core binding, expansion and wrapped-node model. Treat the examples below as illustrative; see the accepted milestone decisions for supported forms.

```snex
// DspNetworks/Libraries/modulation.snexlib
#lib
using Invert = { 1.0 - input };
using Bipolar = { input * 2.0 - 1.0 };
export Invert;
export Bipolar;
#endlib
```

```snex
// Inside a consuming #graph block
import modulation;
using A = Invert;
using B = modulation::Invert; // Same declaration as A.
```

### Discovery and encapsulation
- Resolve only within the current project's `DspNetworks/Libraries/`; no global search path. A standalone file and a directory with a matching public entry file are alternative layouts for the same import.
- Declarations are private to their `#lib` unless exported or accessible through version friendship. An implicit `#lib` derives its ID from the filename without extension or version. `#lib <id>` explicitly names a block, as with `#graph` and `#parameters`. The matching block is the file entry point; other blocks support same-file imports.
- A sibling such as `analog/filters.snexlib` exposes its entry block within `analog/`, not as a project-wide `filters` import. `analog/analog.snexlib` exposes `analog` to the project. Do not recursively publish implementation files. Resolve quoted implementation includes relative to the including file.

```snex
// Single-file analog.snexlib
#lib <filters>
using Drive = math.tanh;
export Drive;
#endlib

#lib
import filters as impl;
using Saturator = core.gain -> impl::Drive;
export Saturator;
#endlib
```

### Imports and binding
- The following alternatives use the canonical library spelling:

```snex
import modulation;                         // Bipolar or modulation::Bipolar
import modulation as mod;                  // mod::Bipolar only
import modulation::Bipolar;                // Select one declaration
import modulation::Bipolar as Bi;          // Bi only
import dsp::converters as cv;              // Select and alias a namespace
import modulation:1.5.0 as legacy;         // Pin a version and isolate its names
```

- Plain imports expose accessible declarations unqualified and via their original qualification without flattening nested namespaces. No `import lib::*` is needed. `as` binds only the chosen local name without changing declaration identity or access rights.
- Prefer local declarations over imported names. Diagnose ambiguous unqualified references at the use site, suggest qualified alternatives and never resolve ambiguity by import order. Fail missing imports at the import site.
- Bind references inside declarations in their defining scope. Replacing `A` locally must not rewrite an imported `B` that uses `A`. Bind template arguments in the caller.

### Exports
- Imports alone do not re-export dependencies. Explicit exports override wildcard re-exports of the same name. Report unresolved collisions rather than selecting the last export.

```snex
export Filter;                    // One declaration
export shaping;                   // Preserve a namespace boundary
export shaping::*;                // Forward the namespace's public members
export shaping::Ladder as Lead;    // Publish under a different name
export *;                         // Publish local declarations
```

### L3 friendship decisions

- Require an exact pin for private access. Both `import :1.5.0 as previous;` and
  `import mylib:1.5.0 as previous;` qualify when they resolve to another version of the same
  logical block in the same family. Bare imports grant public access only.
- Inside `#lib <detail>`, a relative pin selects `detail` in the requested release of the
  enclosing file family. Diagnose a missing block rather than falling back to the entry block.
- Allow `export previous::Helper as Drive;` even when `Helper` is private. Consumers get the
  explicitly published name, not friendship. Wildcards and exported namespace aliases expose
  only the earlier public interface.

### Filesystem versioning and dependency identity
- Versioning is optional and belongs to the filesystem, not block syntax. Use `<id>[.<major>.<minor>.<patch>].snexlib`; no inline `#version`. Strip the numeric suffix before matching the enclosing directory and deriving the implicit block ID, including for standalone files.
- Reject duplicate identities in the same scope, including a standalone file and directory providing the same ID and version. `import mylib:1.5.0;` requires that exact installed version; missing versions are errors, never grounds for fallback. Unversioned libraries require neither a suffix nor a version declaration.
- Different versions of the same logical library are friends. Explicitly pinning another version grants access to its private declarations. `import :1.5.0;` selects that version of the enclosing library. Friendship follows resolved identity, not spelling, alias or a matching filename in another scope. It does not extend to downstream consumers.
- Wildcard forwarding exposes only the earlier public interface, even with friend access. Incremental releases use ordinary composition, not inheritance or implicit patching of earlier declarations.
- Track dependencies by resolved identity including version. Importing an earlier version is not a self-cycle. Reject actual cycles and report the chain of files and versions.

### Compatibility and distribution
- Vendors may maintain independent historical implementations, incrementally import earlier versions or share private helpers. Refactoring a released implementation to extract private helpers is allowed. Vendors are responsible for preserving external behavior, sound, parameters and preset compatibility.
- A pin selects installed source, not an immutable snapshot. The compiler does not enforce historical consistency. Both compiler and editor must invalidate affected consumers when sources change, even if the version string is unchanged.
- Keep paths relocatable and package required sources together. The HISE Asset Manager transfers or updates files, overwriting them on update; it need not interpret DSL versions, negotiate dependencies or compare release hashes.

### Handwritten SNEX and graph composition
- Support wrapped SNEX nodes and compositions built from them. Private implementation files may contain `SNEX_NODE` types and their `#parameters` declarations.

```snex
// nlib/nlib.snexlib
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

- A graph should be able to use `nlib::Both` without exposing `N2` as a standalone public node. Handwritten SNEX should be able to use `#include <nlib>` and refer to an exported node as a type. Materializing concrete graph compositions as reusable SNEX types is not a prerequisite for DSL reuse.
- Encapsulation governs name lookup, not optimizer visibility. Preserve original files and source locations for diagnostics, navigation, breakpoints and stepping into library implementations. Keep instance state independent across placements. Do not assume a special MIR inliner or runtime dispatch boundary is required.

### Compiler and editor integration
- Reuse the [graph pipeline](../../snex/graph-pipeline.md) for declaration binding, template expansion and source mapping. Apply the same resolution and visibility rules in HISE, the standalone compiler and language services.
- Reuse Javadoc for public help. Native catalogue completion must not depend on this proposal.


## Refinements - Contract updates

- L1: Use JUCE ReferenceCountedObject ownership for SourceLibraries, its provider and ProjectContext. Initialize the shared snapshot lazily via getOrCreate() on the owning authoring thread. This replaces std::shared_ptr ownership and std::call_once initialization.

- L2: Compiler::bind() must use the caller-supplied metadata catalogue and shared factory resolution rules instead of a hardcoded builtin list. Declaration binding must not compile or instantiate DSP.

- L6.1: Replace the Script FX landing page wrapper and combined new-file action with separate creation actions for DspNetwork (.xml), SNEX graph (.snex) and library (.snexlib). Label dropdown entries DspNetwork for XML only, detached DspNetwork for XML plus SNEX, and SNEX graph for SNEX only.
