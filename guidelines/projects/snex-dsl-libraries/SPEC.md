# Standing requirements - snex-dsl-libraries

## L0 selector and layout decisions

Bare imports select the highest numeric triple or the sole unsuffixed entry. Reject mixed numbered and unsuffixed entries for one ID in one scope. Pins require exact triples. Use relative quoted includes for private implementation trees, without special version directories. See the [resolution contract](reference/l0-resolution.md) for ownership, interfaces and fixtures. These decisions do not imply compiler support.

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

## Proposed requirements (not approved)

### Compilation boundaries

- Discovery, version selection and import binding must not compile DSP. Parsing and indexing declarations for diagnostics, documentation and completion must not eagerly instantiate unused types or templates.
- Preserve the defining library's resolved identity and version through aliases, re-exports and friend imports. Make them available to specialization lookup, not just the visible import spelling. A cache is not required. If used, invalidate affected entries on source or dependency changes even when the version is unchanged.

### Source-level library model
- Libraries supply declarations rather than running processors or compiled modules. Consumers compile the definitions they use into their own programs. Imports must not instantiate DSP, publish nodes in the scriptnode factory, register libraries as project processors or require a separate runtime SNOB.
- Extend the existing templates, components and same-source node imports described in the [graph DSL reference](../../snex/graph-dsl.md). The examples below describe the target language, not necessarily executable compiler support.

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
