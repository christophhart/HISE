# SNOB v4: production shared-lowerer input

## Scope

SNOB carries the same resolved LoweringInput used by ordinary SNEX MIR lowering.
It does not carry source code, binary MIR, a restricted portable AST language or
artifact-supplied catalog fragments. The minimal runtime contains the shared
lowerer, descriptors, fixed host registries, MIR and bundled Zstd, but not the
compiler, parser, interpreter, TypeInfo, FunctionData or ComplexType.

The maintainer-approved scope is functional parity with existing guards, NOT a
malicious-artifact sandbox or complete memory/lifetime proof. See the migration
plan and tools/snex_minimal_runner/portable_corpus.json for the explicit known
unchecked-source disposition. Load/JIT/destruction must be off the audio thread;
reload and execution require caller coordination.

## Outer framing

The 52-byte little-endian header is:

| Offset | Field |
| ------ | ----- |
| 0 | ASCII SNOB (4 bytes) |
| 4 | Format version uint16: 4 |
| 6 | Reserved uint16: 0 |
| 8 | Metadata byte count uint32 |
| 12 | Compressed payload byte count uint32 |
| 16 | Uncompressed payload byte count uint32 |
| 20 | SHA-256 of metadata + compressed payload (32 bytes) |

Metadata uses bounded uint16-length ASCII strings and uint16-count lists. Its
fields are channel capacity, native ABI version (1), reserved MIR binary version
(0), pointer size (8), source hash, optimization names, included library names,
required native factory IDs, actual MIR import labels and emitted functions.
Each function records its lookup ID, internal MIR register signature, native
invocation ABI (empty when unavailable), and exact MIR name. The ABI preserves
instantiated complex types and pointer-style arguments, eg. void(ProcessData<2>*).
Factory
requirements contain IDs only: size/alignment/lifecycle/functions come from the
host registry, not duplicated producer ABI claims. There are no reserved callable
or separate root-layout tables.

The payload is one Zstd frame. Framing validates finite input length, declared
sizes, checksum, complete decompression and metadata bounds before shared-input
decoding. SHA-256 does not authenticate the publisher. There is no released-format
compatibility requirement; regenerate old artifacts rather than adding readers.

## LINP schema 7

The decompressed payload starts with ASCII LINP and little-endian uint16 schema 7.
The following sections appear in order:

1. Resolved ordinary lowering AST.
2. Type-use descriptors (scalar/qualifiers, symbol and complex/base IDs).
3. Function descriptors (IDs, return/argument types, plain signature, label,
   complex argument types and layout).
4. Data layouts.
5. Existing initializer expression tables (offset/type and expression index or
   immediate scalar bits).
6. Symbolic external-function classifications, never bound object addresses.
7. Registered native root bindings: mangled storage ID and factory ID.
8. Structured sampled-index helper requests, including logical frame lane count.

Limits are 4 MiB total payload, depth 64, 32,768 tree nodes and 4,096 entries per
descriptor section. Strings have uint32 byte lengths and printable ASCII content.
Identifiers are limited to 512 bytes. Existing initializer text/B64 strings may
use the remaining bounded payload rather than the identifier limit. No separate
constant-storage representation or raw-pointer relocation table exists.

Trees encode a closed node name, sorted unique property names, typed property
values and child count. Values are int64, bool, IEEE binary64 or bounded text.
Fixed-operand shapes are checked before ordinary parsers. Names come from the
shared lowering vocabulary; names are checked before JUCE Identifier interning.
Function FuncPointer diagnostics and unused layout default caches are omitted.
Descriptor maps use sorted unique keys. Decode failures preserve caller output.

## Export and load

Export takes the full compiler's resolved snapshot. It replaces every index
getFrom expansion with a supported opaque request or rejects the program, prepares registered native roots, lowers and
inspects the emitted MIR surface, encodes LINP and writes SNOB framing. Arbitrary
bound host objects remain unsupported rather than being replaced with null.

The opaque index boundary is fail-closed. Unsafe index policies and configurations
absent from the 126-entry catalog reject rather than retaining expanded AST bodies.
The original 78 entries are supplemented by 48 generic frame interpolation helpers:
lerp/hermite, float/double, wrapped/clamped and all supported bounds configurations.
They share coordinate calculations across lanes and use the existing scalar
getInterpolated method inside the sampled channel loop. Padded input stride and
logical output lane count are distinct; a void(output, buffer, index) helper writes
into stack storage materialized by the shared lowerer. No supplied-body fallback
or new interpolation formula is used. Extraction publishes no partial output on failure. Runtime
inspection independently rejects residual index::...::getFrom InlinedFunction
bodies before MIR lowering, including artifact-supplied bodies. Invalid IndexAccess
requests never fall back to supplied code; catalog fragments remain compiled-in,
compressed trusted data with validated numeric specialization only.

Runtime decodes the same representation and derives MIR through the same lowerer.
It checks explicit known-allocation MemoryReference starting offsets and bounds
JUCE B64 prefix-driven allocation before existing initializer decoding. Empty
objects still receive actual stack storage. This guard deliberately does not
prove access width, computed-index range, ownership or interprocedural provenance.

Structural MIR checks reject unsupported literals/data and computed/indirect
transfers. Imports must resolve through fixed builtin/node maps or JIT-owned
native root bindings. Derived function/factory/import surfaces must match metadata.
No duplicate native function signature registry is used.

--validate lowers and scans, but does not load modules, link, generate machine code
or execute payload functions. Malformed code/receiver tests use this mode;
CLI checksum/header tests also verify early --run failure before code generation. A byte-15
receiver in a 16-byte allocation is deliberately admitted by the starting-address
check in a validation-only regression; it is NOT evidence that a native method's
complete access fits. Negative/outside offsets reject without execution.

Loading creates a fresh MIR context, resolves native storage inside aligned BSS,
links through an instance-scoped import resolver, generates functions and placement
constructs native objects. Only successful completion replaces the live state.
Destruction runs native destructors in reverse order before releasing the context.
Compiler objects can be destroyed before loading; independent instances have
independent globals/native state. Public scalar CLI dispatch is test tooling,
not a restriction on the shared representation's internal function signatures.

## Verification

The scoped full/minimal builds, production tests and complete scalar corpus are
run through tools/snex_playground/buildandtest.py. The corpus reports every
fixture by path, fails exporter/load/execution regressions and retains the original
307-source accounting list. M2 is complete: native macOS/Windows verification and
both cross-OS consumption directions pass. Each corpus run reports 307 executed
positives (303 original), four explicit unsafe-policy rejections (all original),
87 individually listed negative-test/metadata exclusions and zero failures.
Frame-3/frame-4 interpolation passes.
All 307 original sources are accounted for; unchecked/unsupported policies have not
been silently admitted. See tools/snex_playground/index_samples/README.md for the 126-entry catalog and
4,519,776 additional bitwise frame-lane comparisons.
Windows and cross-OS verification commands are in tools/snex_minimal_runner/README.md.
