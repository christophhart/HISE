# Trusted index MIR sampling catalog

The developer generator compiles trusted SNEX through existing high-level index
methods and the ordinary MIR lowerer. Generated fragments are compressed into
hi_snex/snex_mir/snex_MirIndexCatalog.cpp and instantiated by portable lowering.
Raw reference files are NOT an artifact-supplied MIR loading interface.
Every portable getFrom must become a supported opaque request or reject; no
expanded-AST fallback exists. This is not a complete malicious-code memory sandbox.

## Regenerate and verify

```text
python3 tools/snex_playground/buildandtest.py --build-only
python3 tools/snex_playground/sample_index_mir.py --emit-catalog hi_snex/snex_mir/snex_MirIndexCatalog.cpp
python3 tools/snex_playground/test_index_samples.py
python3 tools/snex_playground/test_portable_cli.py
```

Windows uses python and optionally --exe PATH. --output PATH selects another
output directory. --case KEY selects a case; --raw-only retains source/raw MIR
without parameterization. Only --emit-catalog with the complete successful matrix
publishes runtime data. Temporary files stay in the selected output directory.
Use only the scoped playground build, never other HISE targets.

Raw `.mir` files and generated `.mir.in` templates are local verification output
and are ignored by Git. The normal build-and-test workflow regenerates them before
running the C++ parity tests, including on a clean Windows checkout. The Python
integrity suite generates a separate fresh matrix in a temporary directory, then
compares the packed result with the committed C++ catalog. Neither verification
path rewrites the committed runtime catalog; use --emit-catalog explicitly for that.

## Diagnosing a platform mismatch

After rebuilding the playground, rerun only the catalog reproduction check with:

```text
python tools/snex_playground/test_index_samples.py IndexSamplingTests.test_embedded_catalog_is_reproducible_and_namespaced
```

A failure preserves its fresh inputs in a unique run directory under the ignored
`tools/snex_minimal_runner/m2_work/index-catalog-failure/`. The assertion prints the
exact path and a short diagnosis instead of dumping the embedded byte array.
Saved files include raw MIR, templates, sampling sources, catalog JSON, compression
report, embedded/candidate C++ catalogs and platform/executable information.

Comparison proceeds through configuration/import metadata, decoded helper MIR,
dictionary bytes, compressed frames, then C++ formatting. `diagnosis.json` identifies
the first differing stage and helper when applicable. If metadata matches, readable
embedded/candidate fragments and decoder requests are saved in their own subdirectories.
The offline `--unpack-index-catalog` command uses bundled Zstd; it does not compile
or execute MIR and is not part of portable artifact loading.

The exact C++ text check remains mandatory even when decoded MIR matches. Compression
or formatting differences are reported separately, not silently accepted. Failed
sampling and integrity checks also preserve available inputs before temporary cleanup.
Previous failures are retained when the test is rerun; successful runs clean up normally.

Focused diagnostic regression tests (including the bundled decoder) can be run with:

```text
python tools/snex_playground/test_index_catalog_diagnostics.py
```

The full playground can independently dump ordinary MIR:

```text
snex_playground --dump-mir --O:Inlining --input:source.snex --output:sample.mir
```

## Cleaning generated files

Generated `.snex` sampling/reference harnesses under `generated/sources/` can be
recreated by sample_index_mir.py. The normal build-and-test command regenerates
them before running C++ parity tests, and the standalone Python integrity suite
creates its own temporary copy. Direct C++ test runs require fixtures to exist.

These `.snex` files are currently tracked, unlike raw MIR and templates. Deleting
them locally shows Git deletions until regeneration; do not commit those deletions
as incidental cleanup. Removing them from version control would be a separate
tracking/ignore change, not a requirement for using or verifying the runtime.

## Matrix: 126 entries

Every entry requires CheckOnAssign=false. Policies are wrapped/clamped. Object
and bounds pairs are span/static, span/dynamic and dyn/dynamic. No unsafe, looped,
CheckOnAssign=true or dyn/static request is admitted.

The original 78 entries are unchanged:

- 30 address-returning helpers: integer and unscaled/normalised float/double.
  Frame harnesses expose physical element stride as a numeric parameter; runtime
  instantiations also support scalar int/float/double elements.
- 48 scalar-valued helpers: lerp/hermite over unscaled/normalised float/double,
  with buffer scalar precision matching index precision.

The additional 48 entries interpolate scalar-lane span frames:

- lerp/hermite * unscaled/normalised * float/double * wrapped/clamped * 3 bounds pairs.
- Logical lane count is generic, not one snippet per frame width. Independent
  probes verify widths 1, 2, 3, 4, 8, 13, 14, 17 and 23.
- Input frame stride includes padding; bounds count frames, not interleaved scalars.
- A void(output, buffer, index) helper writes all logical output lanes into
  caller-owned frame storage. The shared lowerer materializes the ordinary
  aggregate result in aligned stack storage.
- Coordinates/bounds/alpha are calculated once per frame. The channel loop calls
  the existing index.getInterpolated scalar method, preserving its arithmetic
  ordering. No duplicated floating-point interpolation formula or new index
  inliner was introduced. This is coalescing at the sampled SNEX level, not
  concatenation or hand optimization of existing scalar MIR snippets.

Cross-precision index/buffer interpolation, nested/non-scalar lanes and dynamic
inner frames remain unsupported, with explicit rejection rather than fallback.

## Outputs and independent references

Generated output includes:

- sources/: 126 complete sampling harnesses and 48 additional _reference.snex files.
- raw/: original compiler output for every harness and all parameter probes.
- *.mir.in: 126 verified numeric templates.
- catalog.json: keys, labels, parameter defaults and source/template hashes.
- sampling_report.json: explicit failures/counts.
- compression_report.json: compressed sizes, embedded dictionary hash and fragment hashes.

Each frame _reference.snex uses the actual buffer[index] getFrom operation, not
the coalesced output harness. Its original MIR is retained, including ordinary
temporary initialization. Execution tests independently compare native C++, that
ordinary compiled reference, the production portable path and the embedded helper.
No raw sampled MIR is manually cleaned up beyond comments/blank lines. Baseline
modules, independent references and parameter probes are regenerated from source.
Temporary optimization experiments and their benchmark test are not part of this
repository; production scalar/frame parity and scalar math tests remain.

Current sampling: 126/126 complete, 126/126 parameterized, zero failures. Native
integer wrap/fmod and min/max/range imports are rejected by sampler/integrity tests.

## Parameter discovery

Static bound 151 and capacity 197 differ deliberately. Independent probes use
167/227, and a combined probe uses 173/239. Address strides use frame widths
13/17/23. No blind replacement of coincident literals is permitted.

Frame helpers have two independent byte extents:

- FRAME_BYTES: logical lane count * scalar width, used by the output channel loop.
- ELEMENT_SIZE: padded physical distance between input frames.

Width 13 -> 14 changes only logical payload while retaining physical stride.
A separate width-17 probe identifies stride changes. Width 23 and small-width
probes must reconstruct exact independently compiled MIR. Numeric templates may
also use INDEX_LIMIT or OBJECT_LIMIT; dyn helpers read actual view length.
Only bounded positive numeric substitution is allowed at runtime.

The request includes frameElements, independent of elementSize: three/four float
lanes share a 16-byte stride but must not deduplicate. Export derives both from
actual resolved span types. LINP schema 6 transports the lane count; old schemas
are rejected rather than inferred. Runtime validates frame byte arithmetic and
helper configuration; this is not a complete allocation/lifetime proof.

Sampling also exposed nested alias lookup for dyn<span<float,2>>. Resolved AST
uses a cached actual type ID while display aliases can change later. Namespace
layouts now retain that actual ID as CanonicalID, and shared lookup accepts it
without deleting display aliases such as block. This generic identity fix is
used by both ordinary and minimal lowering, not an index-specific type waiver.
Repeated aggregate inline calls also use the existing function-local declaration
registry for stack/reference registers, avoiding duplicate MIR declarations without
changing the index inliners.

## Compressed embedding

The offline packer uses bundled Zstd and the exact dictionary already embedded in
snex_MirIndexCatalog.cpp (currently 8 KiB). It never trains or selects a dictionary.
The runtime decoder and packaging CLI obtain the same bytes from IndexHelperCatalog,
so there is no separate copy to synchronize. Every packaged frame is independently
decompressed and compared with its original text.

Changing the samples reuses this fixed dictionary; a small compression penalty is
acceptable. Regeneration writes the same dictionary bytes into the new C++ catalog.
The report records dictionary_source=embedded and its SHA-256 hash. Rebuild the
playground after pulling changes so the CLI contains the committed dictionary.
Prototype/function/branch labels are namespaced offline with .snex_index_ID;
only bounded numeric markers are replaced at runtime. Branch labels are
module-scoped, so those names must also be qualified.

Current linked payload: 8,192 dictionary bytes + 98,482 compressed frame bytes =
106,674 bytes (104.2 KiB), versus 1,109,818 uncompressed fragment bytes.
The original 78-entry payload was 52,320 bytes. The addition is 54,354 bytes.
Estimated 64-bit catalog including entry records and pooled strings is 117,028
bytes (114.3 KiB), excluding decoder code/linker effects. Generated C++ source
and raw reference file sizes are not linked payload sizes.

One lowering owns its decoder/dictionary and lazy unspecialized cache. Only used
fragments decompress. Extents, expected lengths and text encoding are checked
before substitution. No global mutable decoder or audio-thread loading work exists.

## Execution coverage

IndexCatalogParityTests.cpp retains all 78 original configurations: 672 helper
instantiations, 1,401,408 pointer/bitwise comparisons and 162,828 extracted-source
comparisons. MIR reconstruction through production LINP remains identical.

IndexFrameCatalogParityTests.cpp covers all 48 new configurations: 336 helper
instantiations and 4,519,776 bitwise lane comparisons. It exercises padded/ordinary
widths, float/double, wrapped/clamped, tiny/nontrivial bounds, negative coordinates,
seams and adjacent floating values. Output guards detect overwrites. Each baseline
case also loads through the production portable path and compares with the actual
ordinary getFrom reference. No invalid-input or non-finite indexing is executed.

Production CLI regressions additionally cover frame-3/frame-4 results, different
logical widths sharing a stride in one module, and small dyn frame aliases.
Full scoped suite, minimal build, 20 production portable tests, 9 sampler tests
and 5 CLI tests pass. Corpus: 307 positive executions, four explicit unsafe-policy
rejections, 87 separately reported metadata/negative-test exclusions. The original
307 sources are accounted for as 303 positives plus four rejections. Windows native
verification and both cross-OS consumption directions now pass, completing M2.
Each cross-OS run reports the same 307 positives, four expected rejections and zero
failures. Unsupported index policies remain intentional rejections.
