# SNOB binary format (v10)

Developer-internal. A `.snob` stores metadata and prepared SNEX source, not a lowered AST, MIR module or
native image. The consumer compiles against local native types. The source payload dates from v8, but the
[current reader](../../hi_snex/snex_snob/SnobArtifact.cpp) accepts only v10. Rebuild older artifacts from
source. Both trailing metadata counts are mandatory, even without parameters.

## Container

Fixed-width integers are little-endian. Lengths are bytes. The header is 52 bytes.

| Offset | Type | Field |
| ---: | --- | --- |
| 0 | byte[4] | ASCII `SNOB` |
| 4 | u16 | Format version = 10 |
| 6 | u16 | Reserved = 0 |
| 8 | u32 | Metadata size M, at most 1 MiB |
| 12 | u32 | Compressed size C, 1 byte to 64 MiB |
| 16 | u32 | Uncompressed source size S, 1 byte to 4 MiB |
| 20 | byte[32] | Raw SHA-256 of metadata followed by compressed bytes, excluding header |
| 52 | byte[M] | Metadata |
| 52 + M | byte[C] | One zstd frame, declared content size S |

File size must equal `52 + M + C`. The writer uses zstd level 3 and the embedded
[dictionary](../../hi_snex/snex_snob/SnobDictionary.inc). The frame dictionary ID must match the local
one. Neither the dictionary nor a separate dictionary ID field is stored in the metadata.
Decoded source is UTF-8 without NUL bytes.

## Metadata in wire order

`string` = u16 length and up to 4096 printable ASCII bytes (32-126), no terminator.
`list<T>` = u16 count followed by at most 4096 entries. The first three records use their own codecs.
The reader requires exact metadata consumption.

1. `preprocessors`: this JUCE fork's streamed `var` holding a flat `DynamicObject`. The compressed
   length excludes the outer object tag (10). Then come the DynamicObject marker, u32 count (<= 4096)
   and NUL-terminated names paired with numeric vars. Names match `[A-Za-z_][A-Za-z0-9_]*`, at most
   4096 bytes. Scalar prefixes are `1,5,1` (int32), `1,9,4` (finite double) or `1,9,6` (int64),
   followed by the value. The reader checks the record before JUCE deserialization and verifies the
   resulting property count.
2. [StaticNodeProperties](../../hi_dsp_library/node_api/helpers/NodeProperty.cpp): byte 57, JUCE
   compressed int version 1, byte bools `isModNode`, `isPolyphonic`, `hasTail`, `isSuspendedOnSilence`,
   i32 `getFixChannelAmount`, byte bools `isProcessingHiseEvent`, `isNormalisedModulation`, five
   compressed int `externalDataSlots` in array order, byte 29. Runtime channel mask and initialization
   flags are not serialized. A nested version mismatch triggers `jassertfalse`, not a hard rejection.
3. `parameters`: nonnegative i32 byte length, zero for none, otherwise a `scriptnode::parameter::encoder`
   block. It must decode nonempty and re-encode byte-for-byte. At most 4096 entries, consecutive indices
   from zero, unique nonempty IDs, converter below `numTextValueConverters`, finite min, max, default,
   skew and interval, skew > 0 and interval >= 0.
4. Four u32 values: `numChannels` (nonzero capacity), `abiVersion`, `LanguageVersion` (1),
   `LibraryVersion` (1). Language and library versions must match at decode. Native ABI compatibility
   is checked separately by the runtime.
5. `list<string> runtimePreprocessors`: unique valid JUCE identifiers starting with `RUNTIME_`.
6. `string sourceHash`: 64 lowercase hex digits. SHA-256 of the UTF-8 source argument to the exporter,
   including whitespace and line endings. Not recomputed from the prepared payload.
7. `list<string> optimizations`, then `list<string> includedLibraries`.
8. `list<(string id, string abiSignature)> functions`. MIR names and register signatures are local only.
   Since v9 the optional `connectToRuntimeTarget` callback uses `void(int,runtime_target::connection*)`.
   The [loader](../../hi_snex/snex_snob/SnobCallableObject.cpp) handles internal per-placement
   `snexCableBindN` (`void(CableBinding*)`) and `snexCableValueN` (`void(double)`) records before public
   parameter setters. The delivery function shares the setter signature, not its parameter index or role.
   Each instance resolves its own functions and binds its cables again. No live host connection, binding or
   function address is serialized. These are existing v9 records, not additional fields.
9. `list<(u8 isDebugCall, string id, string signature)> callbacks`. Flag is 0 or 1; ID is `Class::method`.
10. `u8 wrappedTemplateNode`: 0 or 1. This records the export context, not an exposure switch.
    Raw functions are not reusable project nodes even when their callbacks match a node interface.
11. `list<string> projectDependencies`: direct project type IDs, unique ASCII identifiers without
    `project::` or `_poly`. No child bytes, factory indices or native addresses are embedded. Includes
    references retained in deferred runtime branches. Resolve variants through the [host](runtime.md#cli-project-nodes).
12. `list<string> parameterUnits`: empty or one per parameter in index order.
13. `list<(string owner, list<string> names)> parameterEnums`: unique scopes, including helper types.
    Empty owner denotes global scope; other owners are valid identifiers. Each list is nonempty with
    unique valid identifiers excluding `NumParameters`.

## Validation boundaries

- [Artifact](../../hi_snex/snex_snob/SnobArtifact.h)`::readStream` only snapshots a finite stream from
  its current position, bounded by 52 bytes + 65 MiB. `getPreprocessors` and `matchesPreprocessor` check
  the header and first record only. Selection does not verify the checksum.
- `Artifact::readMetadata` checks header and lengths, checksum, metadata, frame dictionary ID and declared
  content size. It does not check the full frame. `Artifact::read` additionally checks exact frame extent,
  decompresses to exactly S bytes and checks the text. `Artifact::write` packages bytes, not a proof of
  readable source or successful compilation.
- [Runtime](../../hi_snex/snex_snob/SnobRuntime.cpp)`::parseMetadata` uses the metadata path; `validate`
  uses the full read. Both require positive host capacity equal to `numChannels`, ABI version 1 and
  exactly one `setParameterN` with ABI `void(double)` per parameter index N. Neither binds callbacks
  nor compiles. Only `load` performs the following steps after full read and runtime header checks.

## Export and specialization

[Authoring preprocessing](../../hi_snex/snex_parser/snex_jit_PreProcessor.cpp) resolves ordinary definitions
and retains deferred runtime branches. The [exporter](../../hi_snex/snex_snob/SnobExporter.cpp) obfuscates
variables in supplied prepared code, falling back to comment-stripped compiler preprocessed code. It
records supplied callback requirements and rejects detected calls to unbound process-local host objects.
Obfuscation is not encryption. The checksum detects corruption, not provenance or execution safety.

1. Start with stored numeric definitions. Overlay host values only for listed runtime IDs. Missing
   `RUNTIME_SAMPLE_RATE` and `RUNTIME_MAX_BLOCKSIZE` default to 44100 and 512 respectively. Every listed
   value must resolve to a finite number. With no IDs, use stored source and libraries directly. Otherwise
   preprocess once and collect active includes in place of the stored library list.
2. Require one host callable per required ID with matching signature and debug flag. Debug requirements
   with exported `NoDebugCalls` use signature-checked stubs. Disabling debug calls locally adds the
   optimization but does not itself waive binding.
3. Apply optimizations, resolve local libraries, restore parameter enums and compile locally with the
   interpreter disabled. [Interface extraction](../../hi_snex/snex_snob/SnobSourceInterface.cpp) uses typed
   MIR provenance at export and load. It checks flagged unsafe paths for realtime callbacks and publishes
   only supported global roots with matching MIR registers and generated code.
4. Require the exact set of unique `(id, abiSignature)` pairs and unchanged serialized node properties,
   including all slot counts. Parameter descriptions are metadata, not independently reconstructed from
   specialized code. Only their setter bindings are checked against the compiled interface. Publish local
   labels and addresses and replace the previous runtime state only on success. Overloaded names require
   signature-qualified lookup.

Specialization happens at load. The format does not schedule recompilation on processing-spec changes,
provide a code cache or authenticate publishers. Compilation is not an audio-thread operation.
