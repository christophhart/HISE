> Original proposal - read-only historical reference.
> The actual implementation is subject to change. Consult PLAN.md and SPEC.md for current requirements.
> Do not update this snapshot during implementation. Compare it with HISTORY.md at completion.
> Original location for resolving relative links: guidelines/proposals/snex-dsl-libraries.md

# SNEX DSL Libraries

Reuse project-local graph DSL declarations and handwritten SNEX nodes across processors without publishing every helper as a `project.*` node.

## North Star

Allow HISE developers to build up a reusable library of nodes / DSL constructs

This should also naturally expand to custom SNEX nodes.

## Motivation

A developer should be able to start with a local cable expression, share it between graphs, then grow it into a library of parameterized components and custom DSP nodes. Moving implementation details into separate files should not require editing consumers. When a new implementation changes the sound, an existing instrument should be able to select the earlier implementation by name and version.

This proposal describes source-level libraries, not a compiled module format. The examples below illustrate proposed syntax, not current compiler support. See the [graph DSL reference](../snex/graph-dsl.md) for existing templates, components and same-source node imports.

## A first library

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

The library supplies declarations, not a running processor. A consumer compiles the definitions it uses as part of its own program. An import does not create a DSP instance, publish a node in the scriptnode factory or require a separate SNOB at runtime.

## Discovery and visibility

Resolve libraries within the current project's `DspNetworks/Libraries/` directory. There is no global search path. A single file and a directory with a matching public entry file are alternative layouts for the same import.

```text
Libraries/
    modulation.snexlib
    analog/
        analog.snexlib
        filters.snexlib
        Saturation.snex
        internal/
            Helpers.snex
```

Apply the same naming rule at each boundary: the matching name is the entry point; other names are implementation details unless deliberately exposed through that entry point.

| Boundary | Rule |
| --- | --- |
| Declaration | Private to its `#lib` unless exported, subject to the version friendship rule below. |
| Block | `#lib` derives its ID from the filename without extension or version. `#lib <id>` names a block explicitly, as with `#graph` and `#parameters`. The matching block is the file entry point. Other blocks are available for same-file imports. |
| File | A sibling library such as `filters.snexlib` exposes its entry block within `analog/`. It does not create a project-wide `filters` import. |
| Directory | `analog/analog.snexlib` exposes `analog` to the project. Do not recursively publish implementation files. |

For example, `analog.snexlib` can start as a single file with a private named block:

```snex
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

To split it up, move the public block to `analog/analog.snexlib` and the helper block to `analog/filters.snexlib`. The helper can now omit `<filters>`. Consumers still write `import analog;` and see `Saturator`, not `Drive`. Quoted implementation includes resolve relative to the including file.

## Imports, lookup and exports

Use `::` for namespace paths, preserving `.` for existing DSL factory paths. The following imports are alternatives:

```snex
import modulation;                         // Bipolar or modulation::Bipolar
import modulation as mod;                  // mod::Bipolar only
import modulation::Bipolar;                // Select one declaration
import modulation::Bipolar as Bi;          // Bi only
import dsp::converters as cv;              // Select and alias a namespace
import modulation:1.5.0 as legacy;         // Pin a version and isolate its names
```

- A plain import makes all accessible declarations in the selected scope available unqualified and via their original qualification. It does not flatten nested namespaces. No `import lib::*` is needed.
- `as` binds only the chosen local name. It changes neither declaration identity nor access rights.
- Local declarations take priority over imported names. Diagnose ambiguous unqualified references at the use site, never by import order. Suggest the qualified alternatives. Missing imports fail at the import site.
- Bind references inside a declaration in its defining scope. Replacing `A` locally does not rewrite an imported `B` that uses `A`. Template arguments still bind in the caller.

Exports define the public surface independently of what the implementation imports. The following are alternative forms:

```snex
export Filter;                    // One declaration
export filters;                   // Preserve a namespace boundary
export filters::*;                // Forward the namespace's public members
export filters::Ladder as Lead;    // Publish under a different name
export *;                         // Publish local declarations
```

An import alone does not re-export a dependency. An explicit export takes precedence over a wildcard re-export of the same name. Report unresolved collisions rather than selecting the last export.

## Filesystem versioning

Versioning selects a compatibility target from the installed sources. It is optional and belongs to the filesystem, not the block syntax. There is no inline `#version` directive.

```text
Libraries/
    utils.snexlib
    mylib/
        mylib.1.5.0.snexlib
        mylib.1.5.1.snexlib
```

The public filename convention is `<id>[.<major>.<minor>.<patch>].snexlib`. Strip the numeric suffix before matching the enclosing directory and deriving the implicit block ID. A standalone `mylib.1.5.0.snexlib` uses the same rule. Reject duplicate identities in the same scope, including a standalone file and a directory providing the same ID and version.

`import mylib:1.5.0;` requests that exact version. A missing version is an error, not permission to load another. An unversioned library needs no suffix or version declaration. See open questions below for floating selection.

### Incremental releases

Different versions of the same logical library are friends. An explicit import of another version grants access to its private declarations. `import :1.5.0;` is shorthand for selecting version 1.5.0 of the enclosing library. Friendship follows resolved identity, not spelling, alias or a coincidentally matching filename in another scope. It does not extend to downstream consumers.

```snex
// mylib/mylib.1.5.0.snexlib
#lib
template myNodeT<T> = core.gain -> T;
using myNode = myNodeT<math.add>;
using meter = math.abs;
export myNode;
export meter;
#endlib
```

```snex
// mylib/mylib.1.5.1.snexlib
/** Replace the adder with a clear stage. */
#lib
import :1.5.0 as previous;
using myNode = previous::myNodeT<math.clear>;
export previous::*;
export myNode;
#endlib
```

The new release forwards `meter`, replaces `myNode` and keeps `myNodeT` private. Wildcard forwarding sees only the earlier public interface, even though the implementation has friend access. This is ordinary composition, not inheritance or implicit patching of earlier declarations.

```snex
// Inside a consumer
import mylib:1.5.0 as old;
import mylib:1.5.1 as current;
using OldChain = old::myNode;
using NewChain = current::myNode;
// old::myNodeT is not accessible here.
```

Track dependencies by resolved identity including version. Importing an earlier version is not a self-cycle. Reject actual cycles and report the chain of files and versions.

### Compatibility and distribution

The vendor chooses between independent historical implementations, incremental imports and shared private helpers. Refactoring 1.5.0 to extract `myNodeT` after release is allowed. The vendor is responsible for preserving external behavior, including sound, parameters and preset compatibility. A pin selects installed source, not an immutable snapshot. The compiler does not enforce historical consistency.

The HISE Asset Manager transfers or updates the asset as files, overwriting them on update. It need not understand DSL versions, negotiate dependencies or compare release hashes. Keep library paths relocatable and package the required sources together. The compiler and editor must invalidate affected consumers when sources change, even if a version string stays the same.

## Handwritten SNEX and graph composition

A library should also expose wrapped SNEX nodes and compositions built from them. For example, a public entry file could include two private implementation files containing the `SNEX_NODE` types and their `#parameters` declarations:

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

A graph can use `nlib::Both` without seeing `N2` as a standalone public node. The corresponding handwritten SNEX goal is to use `#include <nlib>` and refer to an exported node as a type. Whether a concrete graph composition can also become a reusable SNEX type is a separate compiler question, not a prerequisite for DSL reuse.

Encapsulation applies to name lookup, not optimizer visibility. Preserve original file and source locations for diagnostics, navigation, breakpoints and stepping into library implementations. Keep instance state independent across placements. Do not assume a special MIR inliner or a runtime dispatch boundary is required.

## Compilation cost and parallel development

Discovery and import resolution must work without DSP compilation. Index declarations for lookup and help, but instantiate only what the consumer uses. Carry the resolved library identity and version through aliases so future specialization caches can distinguish side-by-side versions. A same-version source update must invalidate affected results.

Develop discovery, binding and friendship alongside `snex-compile-performance`. Before cross-file expansion (L4), review compiler context ownership, lazy registration and specialization lookup together. This is a coordination point, not a dependency on the performance project finishing.

## Integration and open questions

- Reuse the [graph pipeline](../snex/graph-pipeline.md) for declaration binding, template expansion and source mapping. Investigate sharing project discovery and dependency tracking with `snex-compiler-usability` without registering libraries as project processors.
- Use the same resolution and visibility rules in HISE, the standalone compiler and language services. Reuse Javadoc for public help and consider release notes attached to the entry block. Do not make native catalogue completion depend on this proposal.
- Decide whether bare imports select the latest numeric version, how to handle mixed versioned and unversioned entries, and whether partial selectors such as `:1.5` are worthwhile.
- Decide whether separate version directories are needed for private implementation trees, beyond versioned entry files and relative includes.
- Verify how SNEX includes, voice specialization, source debugging and standalone export interact. Determine which self-contained DSL compositions can be materialized as SNEX types and how handwritten consumers select versions.

## Suggested first proof

Move the `analog` example from one file to a directory without changing consumer source or generated graph behavior. Then compile the two `mylib` versions side by side, check that only the intended stage changes, and reject external access to the private template. Repeat after transferring the library to a second project. This tests the naming, visibility and compatibility model before introducing SNEX type generation.
