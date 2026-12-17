# HISE handoff: offline audio analysis and cached sample metadata

## Implementation milestones

`[ ]` Open, `[X]` complete. Check a milestone only after its sub-milestones and the applicable parts of the listed acceptance tests in section 8 pass.

G1 and G4 are mandatory maintainer stops. Only the maintainer builds HISE and the project DLL. For G2 and G3, follow `tools/snex_playground/README.md` and run `buildandtest.py`. Continue automatically on success; escalate unresolved blockers.

- [X] A1. Host-owned cache and DLL boundary (tests 4, 11)
  - [X] Add per-buffer and per-reference storage behind a host-implemented virtual service. Keep `ExternalData` layout unchanged.
  - [X] Validate and atomically publish aligned flat and segmented payloads. Implement borrowed lookup and caller-driven invalidation.
  - [X] Bump the DLL compatibility counter to 12.
  - [X] Run `analysis_storage_tests` (JUCE category `node_tests`, `HI_RUN_UNIT_TESTS=1`). Verify host ownership across node destruction, DLL unload and reload.
- [X] **G1. Maintainer stop after A1.** Review the virtual storage interface and allocation ownership. Wait for the maintainer to build HISE and the project DLL, verify the DLL boundary and approve proceeding to A2.
  - Build Debug HISE and a Debug project DLL. Load, unload and reload the DLL. In debugger output, check for `Analysis storage probe passed: DLL publication` and `Analysis storage probe passed: host lookup and clear after DLL close`. A skipped probe is not a pass. The probe uses a separate host buffer and does not require an analyser node.
- [X] A2. Source routing, sessions and failure propagation (tests 5, 8, 9)
  - [X] Audit audio write-lock boundaries. Resolve single files and deduplicated XYZ children, skipping invalid and empty sources.
  - [X] Scope routing, publication and nested temporary sessions per source. Implement all three storage policies.
  - [X] Share fatal failure across the whole invocation. Unwind scopes, discard pending writes and retain completed results.
- [X] A3. Native analyser contract and typed helpers (tests 1, 3, 4, 9)
  - [X] Implement the analyser macro, aliases, declaration checks and innermost wrapped analyser resolution.
  - [X] Implement flat and segmented heap writers, checked cursors, discard element, `fail()` and deferred publication.
  - [X] Implement borrowed readers, valid empty results, segment lookup and stale binding cleanup.
- [X] A4. Native variadic processor (tests 2, 3, 5, 7, 9)
  - [X] Dispatch children in source-first order. Skip cache hits and nested dependencies on parent hits.
  - [X] Bind, prepare, reset and commit. Exit before scratch allocation on metadata-only completion.
  - [X] Process whole files, short chunks and exact silent tails in reusable scratch. Verify source preservation and abort paths.
- [X] **G2. Automated playground gate after A4.** Run native C++ tests for storage, readers and writers, processor lifecycle, XYZ routing, nested failures and retry. Proceed to A5 without a HISE build once they pass.
- [X] A5. SNEX heap eligibility and helper registration (tests 1, 4, 10)
  - [X] Add `DynType::isValidHeapType<T>()` and certify native numerical records without weakening recursive validation.
  - [X] Wire `<sample_analysis>` into library discovery and the unity build. Register policies and generic reader and writer templates.
  - [X] Install aliases during parsing, register native analysers and resolve `Reader<A>` to the canonical specialisation.
- [X] A6. SNEX processor and runtime integration (tests 1-5, 9, 10)
  - [X] Validate variadic arguments and generate ordered, conditional `setExternalData()` dispatch using native session services.
  - [X] Verify transitive allocation safety and nested owner construction and teardown in the interpreter, MIR and portable MIR.
  - [X] Verify native and SNEX producer and consumer parity for primitive and record elements.
- [X] A7. FFT wrapper integration (tests 7, 10)
  - [X] Forward child external data in native and SNEX FFT analysis mode without invoking player semantics.
  - [X] Verify spectral specs, reset order, frame origins and tail handling for aligned and unaligned sources.
- [X] **G3. Automated playground gate after A7.** Verify heap eligibility, library registration, template instantiation, FFT forwarding and transitive realtime safety. Run interpreter, MIR and portable MIR parity tests. Proceed to A8 without a HISE build once they pass.
- [X] A8. Realtime sample access (tests 6, 11)
  - [X] Update native and SNEX mono and stereo sample layouts. Bind metadata during event selection and clear stale state on failure.
  - [X] Verify lock contention and rebinding across invalidation in the playground. Check live host unload and audio-thread allocation instrumentation at G4.
- [X] A9. Persistence stream boundary (test 8)
  - [X] Write only persistent entries and validate restored entries before publication. Test policy filtering and corrupt input.
  - [X] Verify invalidation cannot resurrect stale entries on restore. Leave filesystem caching and embedded export integration for follow-up.
  - [X] Windows Release playground: 955 suite cases and 12 separately selected native storage cases passed. Analysis helpers, processor and FFT also passed with both interpreter and JIT selected.

- [ ] **G4. Final maintainer stop after A9.** The session interface changes the project DLL counter to 13. Wait for the maintainer to rebuild HISE and the project DLL and confirm full regression and host integration tests, including realtime reader lifetime, invalidation and DLL unload/reload.

## Goal and scope

Implement one variadic `scriptnode::sample_analysis::processor<Analysers...>` in C++ and expose it as `sample_analysis::processor` in SNEX. Analyse a loaded source once, cache immutable results with the audio, and let other analysers and voices borrow them without copying. An analyser sees one ordinary file per invocation, even inside an XYZ collection. Leave the existing realtime `analyse` namespace unchanged.

```cpp
#include <sample_analysis>

// Alternative declarations, using example analyser types:
sample_analysis::processor<RMS> level;
sample_analysis::processor<RMS, RegionPeaks> measurements;
sample_analysis::processor<wrap::fft_analyser<SpectralStats>> spectra;
```

The processor has one rule: **reuse a valid entry, otherwise calculate it**. Invalidation belongs to the outer storage/provider layer. No recalculation flag, method or propagation logic in the processor.

This is a design specification, not a description of existing bindings. Examples are API sketches. No separate prototype is needed. Follow the HISE checkout's own development and testing instructions.

- Use existing callbacks only. No finalisation callback, new callback arguments, public `ExternalData.toProcessData()` or change to the `ExternalData` object layout.
- Include flat and segmented results from the start. Support native and SNEX producers with identical consumer syntax.
- Keep analysis and allocation off the audio thread. No application-specific algorithms, disk sidecars, export formats, background scheduler or dependency manager in this milestone.

## 1. Analyser declaration

```cpp
struct RMS
{
	SNEX_NODE(RMS);

	static constexpr int AnalysisIndex = 90;
	static constexpr int ProcessingBufferSize = -1;
	static constexpr bool IsSegmented = false;

	SNEX_ANALYSER_NODE(float);

	Writer result;
};
```

The macros are independent. `SNEX_NODE(className)` supplies normal scriptnode machinery. **`SNEX_ANALYSER_NODE(ElementType)` takes only the element type.** It does not expand `SNEX_NODE`, register a second node ID or require the enclosing class name.

Declare the three required constants, optional `AnalysisTailSize` and `StoragePolicy` if used, and the element type before the analyser macro. Make the following aliases available immediately after it, including to subsequent members of the still-incomplete class:

```cpp
using AnalysisType = ElementType;
using Reader = AnalysisReader<AnalysisType, AnalysisIndex, IsSegmented>;
using Writer = AnalysisWriter<AnalysisType, AnalysisIndex, IsSegmented>;
```

In C++, expand to these aliases, a marker/trait for analyser detection and compile-time checks. In SNEX, follow the existing `SNEX_NODE` preprocessor mechanism: inject `using AnalysisType = ElementType;` and an `AnalyserNode` internal property on the enclosing `StructType`. Resolve it early enough to validate the contract and install the two specialised aliases before parsing `Writer result;`. If a type contains template commas, pass a previously declared alias.

### Required compile-time checks

| Declaration | Contract |
|---|---|
| `AnalysisIndex` | Compile-time `int`, stable 32-bit identity of a result format, revision and relevant settings. Change the key for incompatible changes. No independent version field. |
| `ProcessingBufferSize` | Compile-time `int`, positive maximum chunk size or `-1` for the whole file. |
| `IsSegmented` | Mandatory compile-time `bool` in C++. SNEX represents bool as int; accept `false`/`true` or integer `0`/`1` only. Selects flat or indexed storage and API. |
| `AnalysisTailSize` | Optional nonnegative compile-time `int`, default `0`. Exact number of silent samples per channel to feed after the source, independent of chunk size. |
| `StoragePolicy` | Optional compile-time `int`, default `sample_analysis::Persistent`. Accept only `sample_analysis::Temporary`, `sample_analysis::Resident` or `sample_analysis::Persistent`. |
| `AnalysisType` | Fixed-size, self-contained, trivially copyable element with a supported native/SNEX layout. No pointers, borrowed descriptors or owning containers in the payload. |

Reject missing required declarations, ill-typed declarations, negative tail lengths and unsupported elements with actionable diagnostics. The processor validates each plain or innermost wrapped analyser, not its outer FFT or block wrapper. Do not rely on an incomplete enclosing type to instantiate its own reader or writer. Treat marked types as implementation types, not standalone host nodes. Do not ban raw C++ construction or reject intermediate wrappers during template resolution. Require an active offline session to publish results.

### Heap compatibility

Follow `guidelines/development/snex-heap.md`. Use persistent writer members, not local owners or by-value copies. Apply the SNEX limits to both paths: checked extent up to `INT_MAX` bytes, power-of-two alignment up to 16 and padded stride divisible by alignment. A resize to a different size discards contents and zeroes the new storage. A failed resize preserves the old allocation. Never infer success from a non-null data pointer.

Support registered native numerical records in SNEX writers from the start. Replace the blanket rejection of external records in `StructType::canBeHeapElement()` with an explicit eligibility flag set at native registration using `template <typename T> static bool DynType::isValidHeapType()`. Default to rejection for uncertified native types. Centralise native checks there: standard layout, trivial copyability and destruction, safe zero initialisation and no required per-element lifecycle. Do not require trivial default construction: zero member initialisers can make it nontrivial. Check the default representation of eligible records at registration, accounting for padding. Zero bytes alone do not prove constructor safety. Retain recursive validation of the registered numerical members, defaults, offsets, stride and alignment. Reject pointers, dynamic storage and unsupported or unverifiable layouts. Do not require a separate field description or hash from analyser authors.

### Registration and portability

Register `AnalysisReader<T, Index, Segmented>` and `AnalysisWriter<T, Index, Segmented>` as generic SNEX types. Expose both generated aliases on SNEX-defined and registered native analysers. For native types derive size, alignment and member layout from the actual C++ types, including record elements and the concrete `A::Reader` and `A::Writer` specialisations. Do not guess ABI offsets or register a second incompatible copy of the same type.

The canonical consumer spelling is `RMS::Reader`, or `sample_analysis::rms::Reader` for a native library type imported with `#include <sample_analysis>`. Support `sample_analysis::Reader<A>` as a convenience template generator for completed analyser types. Keep the equivalent C++ convenience aliases for external use inside `scriptnode`:

```cpp
namespace sample_analysis
{
	template <typename A> using Reader = typename A::Reader;
	template <typename A> using Writer = typename A::Writer;
}
```

Use the macro-generated `Writer` inside the producer, not `sample_analysis::Writer<Self>`. No SNEX writer generator is required for the producer. Moving a producer between C++ and SNEX must not require changing its consumers.

### SNEX library implementation

- Add a `SampleAnalysisLibraryBuilder` derived from `LibraryBuilderBase` with factory ID `sample_analysis`. Wire it into both `SnexObjectDatabase::parseIncludes()` and `getAvailableLibraryList()` in `snex_ExternalObjects.cpp`, and include the library in the `hi_snex.cpp` unity build. Register the policy constants, generic helpers, reader generator, native analysers and processor before use. Do not register analysers as ordinary host nodes.
- Register the helpers with a type parameter and two integer parameters. Only install segmented methods on segmented instances. Resolve aliases and the `Reader<A>` generator to the same canonical specialisation. Install the enclosing class's aliases during parsing, not in a later property-processing pass. Use the existing namespace alias mechanism and the constants already declared at the macro site.
- Use `TemplateClassBuilder` with `addVariadicTypeTemplateParameter("Analysers")`, nonempty pack and per-child validation, `VariadicHelpers::initVariadicMembers<0>`, an explicit `setExternalData` function builder and `flush()`. There is no parameter-class offset. Generate ordered, conditional child calls with a high-level inliner as in the FFT library. Keep source iteration, scratch and cache services native. Plain unconditional `callEachMember()` is insufficient. Do not mirror the ABI of `std::tuple`.
- Generate real owned heap members for SNEX writers so existing root placement and teardown see them. If a native object is opaque, construct and destroy it as a whole, not its nested owners twice. Verify interpreter, MIR and portable MIR placement and imports. Mark allocating native operations unsafe before registration and keep generated child calls visible to transitive callback safety checks. The host must still supply an offline execution context.

## 2. Writer and reader contract

Use composition, not inheritance or replicated container operators. One analysis key owns one homogeneous array of elements and, if segmented, a second array of offsets. A single scalar is a one-element flat array.

| Method | Meaning |
|---|---|
| `Writer::setExternalData(ed, index)` | Bind the current destination, clear pending state and reset all cursors. The external slot index is not `AnalysisIndex`. |
| `Writer::getData()` | Return the owned `heap<T>&` for preallocation and bulk writes. Capacity is not valid length. |
| `Writer::getCurrentElement()` | Return `T&` at the next write position, without advancing it. If full or already failed, return a private discard element and fail the pass before any out-of-bounds access. |
| `Writer::flushElements(int numberOfElements = 1)` | Advance by the number just written and mark the result pending. Zero explicitly marks a valid empty result. |
| `Writer::setNumSegments(int count)` | Segmented only. Preallocate `count + 1` offsets and initialise offset zero to zero. |
| `Writer::flushSegment()` | Segmented only. Record the current element count as the end of this segment and start the next. Mark pending even for an empty segment. |
| `Writer::flushAnalysis()` | If pending, request publication of the valid prefix and complete index together. No allocation or copy here. A clean flush is a no-op. |
| `Writer::fail()` | Report an unrecoverable error to the active invocation. Abort all enclosing analysis, including remaining XYZ sources. |
| `Reader::setExternalData(ed, index)` | Bind a borrowed view of the current single-file result, including a scoped XYZ child. No copy into a heap. |
| `Reader::referTo(sample)` | Bind from resolved `SampleData` without another event lookup. |
| `Reader::isValid()` | Distinguish a successful binding, including a valid empty result, from missing or incompatible data. |
| `Reader::getData()` | Read-only borrowed `dyn<T>`-style view of all valid elements. |
| `Reader::getNumSegments()` | Segmented only. Number of completed segments. |
| `Reader::getSegment(int i)` | Segmented only. O(1) borrowed subview, empty for an empty segment or an out-of-range index, including negative indices. |

Flat writers contain no offset heap; flat readers contain no offset view. Reject segmented methods on flat specialisations at compile time. No additional `operator[]` on either helper.

Allocate only during the permitted `setExternalData()` or `prepare()` paths. `heap::setSize()` can preserve old contents at the same size, so initialise everything used on each pass. No automatic growth or resizing on flush. Reject negative advances, out-of-capacity writes, offset overflow and incomplete segment tables without publishing corrupt results. A failed publication must not masquerade as success or carry pending data into another source.

`heap::setSize()` returns void. Producers must compare `getData().size()` with the requested count and call `result.fail()` and return on mismatch. Keep `getData().setSize()` rather than adding a capacity setter. Check bulk write bounds before writing; `flushElements()` cannot protect earlier raw writes. `setNumSegments()` must check `count + 1` before allocation and verify the resulting size internally.

`flushElements()` and `flushSegment()` only update bookkeeping. `flushAnalysis()` in `reset()` only requests publication. Immediately after each offline reset returns, the processor checks failure and commits any request through the host before the next cache check. Keep the writer storage alive and unchanged through the synchronous copy. Clear pending state on success. Never allocate in `flushAnalysis()` or grant publication permission to arbitrary realtime resets. Do not weaken the separate `heap::setSize()` guards.

### Failure and valid empty results

Use one failure state for the entire outermost processor invocation, shared by nested processors across all sources. This is distinct from per-source temporary lifetime. `fail()`, allocation failure, invalid writes, malformed output tables and failed publication are fatal. Preserve the first error. Producers return immediately after reporting failure. Check the state after each callback and nested call, before committing and before advancing to another block, child or source. Reject all outstanding publications, including the parent's, unwind scopes and clean up temporary entries normally. Keep completed resident and persistent entries, including earlier XYZ samples, for reuse on retry. Do not roll back or continue the collection. A fresh invocation starts clean.

No transients, silence or insufficient material are normal outcomes, not failures. Cache a valid empty result with `flushElements(0)` and a complete segment table if applicable, or encode the outcome in the element format. There is no separate soft-failure API.

### Segmented example

A segment is a variable-length range of `T`, not a single `T&`. For segment lengths `3, 0, 2`, store five elements and offsets `[0, 3, 3, 5]`. `getSegment(i)` uses `[offsets[i], offsets[i+1])`. No searches, per-segment allocation or per-element index field.

```cpp
struct RegionPeaks
{
	SNEX_NODE(RegionPeaks);
	static constexpr int AnalysisIndex = 1240;
	static constexpr int ProcessingBufferSize = 512;
	static constexpr bool IsSegmented = true;

	struct Peak
	{
		int offset = 0;
		float amplitude = 0.0f;
	};

	SNEX_ANALYSER_NODE(Peak);
	Writer result;

	void setExternalData(const ExternalData& ed, int index)
	{
		result.setExternalData(ed, index);
		result.getData().setSize(ed.numSamples);
		if (result.getData().size() != ed.numSamples)
		{
			result.fail();
			return;
		}
		result.setNumSegments(1 + (ed.numSamples - 1) / 512);
	}

	void prepare(PrepareSpecs ps) {}

	void process(ProcessDataDyn& d)
	{
		auto x = d[0];
		for (int i = 1; i < d.getNumSamples() - 1; i++)
		{
			if (x[i] > x[i - 1] && x[i] >= x[i + 1])
			{
				auto& p = result.getCurrentElement();
				p.offset = i;
				p.amplitude = x[i];
				result.flushElements();
			}
		}
		result.flushSegment();
	}

	void reset() { result.flushAnalysis(); }
};
```

This fixture deliberately looks only at interior samples of each region. It closes one segment per block, including a short or empty-of-peaks final region. `RegionPeaks::Reader` can access a region or the entire flattened array.

## 3. Metadata storage

Add a reference-counted `MultiChannelAudioBuffer::AnalysisData` containing entries keyed by `AnalysisIndex`. Store one `AnalysisData::Ptr` on the single-file buffer and one on each unique `SampleReference`, not each mapping. Keep this native cache distinct from the typed writer and reader helpers.

### Host ownership and project DLLs

Support project DLL producers from the start. Treat the host and DLL as separate allocation domains (the Windows project DLL template uses static runtime linkage). Reach a host-implemented virtual analysis service through the existing `ExternalData::obj` path without changing `ExternalData` layout. Dispatch to host code for cache creation, lookup, sessions, publication, invalidation and reclamation. A nonvirtual helper compiled into both modules does not establish this boundary. Keep shared context host-owned; do not rely on separate module-local statics or thread-local variables agreeing.

The producer owns and destroys its heaps and scratch in its own module. Pass plain borrowed payload descriptors with fixed-width counts, flags, stride, alignment and pointers. The host validates and synchronously copies the valid data into its own storage before returning success. Lookup returns a borrowed view. Never transfer container ownership, mutate host maps or resize host `MemoryBlock`s from DLL code. Cached results must survive node destruction and DLL unload without retaining DLL callbacks, vtables or deallocators. Bump `ProjectDll::DllUpdateCounter` for the ABI change and review portable layout compatibility separately.

### Storage policy and session lifetime

| Policy | Available to offline consumers | Available during playback | Eligible for serialisation |
|---|---|---|---|
| `Temporary` | Until outermost session ends | No | No |
| `Resident` | Yes | Yes | No |
| `Persistent` (default) | Yes | Yes | Yes |

```cpp
// Members of AnalysisData (illustrative)
struct Entry
{
	int policy = sample_analysis::Persistent;
	MemoryBlock data;
};

std::map<int, Entry> metadata;
int sessionDepth = 0;
```

`AnalysisIndex` is the sole key. Policy belongs to the entry, not the key, binary payload or reader/writer template arguments. The processor resolves the declared policy and supplies it to the store operation internally. If using a scoped publication context, save and restore the current key and policy across nested processors. Readers do not specify policy. A policy change must not leave the old lifetime in effect; invalidate incompatible entries in the outer layer.

Open a non-copyable `ScopedTemporarySession` on the resolved `AnalysisData` for each source, before any child executes. Increment that object's `sessionDepth` on entry. On every exit decrement it, and only on transition to zero erase entries whose policy is `Temporary`. Nested processors on the same source share this counter, not a global, per-processor or per-collection counter. No per-write registration is necessary. A plain `int` assumes serialised access to each shared `AnalysisData`, including across providers sharing a reference.

A temporary reader is usable only inside that session; rebind before reuse. Session cleanup releases cache entries, not storage owned by analyser members. Keep scratch private and account for retained heap capacity separately.

### Entry layout

Store an owned copy of the valid elements, not the heap descriptor. A segmented entry includes its offset table under the same key. Publish, replace, validate and invalidate the pair as one unit. Suggested contiguous representation:

```cpp
struct AnalysisHeader
{
	uint32 flags;        // includes segmented marker
	uint32 elementSize;
	uint32 elementAlignment;
	uint32 numElements;
	uint32 numSegments;
};
```

```text
Flat:      [header][alignment padding if needed][T payload]
Segmented: [header][numSegments + 1 int32 offsets][alignment padding][T payload]
```

Align the backing storage and payload for typed access. Validate flags, compatible type layout/stride, counts, checked byte arithmetic and bounds. Offsets must start at zero, be nonnegative and monotonic, and end at `numElements`. Validate the full table offline before publication, not on note-on. A present entry with no elements is not a cache miss. An incompatible entry is not a successful cache hit. Validate segmentation, element size and alignment against the requested type. Do not add a layout hash. The author must change `AnalysisIndex` if the schema or dependent analysis semantics change, including incompatible records with identical size and alignment. Build and validate the replacement before making it visible.

Suggested low-level services behind the typed helpers: `ExternalData::hasAnalysisData`, `storeAnalysisData`, `clearAnalysisData(key)`, `clearAllAnalysisData()`, optional offline `loadAnalysisData` into owned storage, and borrowed lookup through `ExternalData` and `SampleData::referToAnalysisData`. Support `const ExternalData&` callbacks. Reads and clears never create storage. Keep allocating loads subject to the heap allocation rules.

### Invalidation belongs to the caller

The owner resolves the source, clears a specific key or all entries, then invokes the ordinary `processor.setExternalData(ed, index)` path. Do not invalidate inside a processor or while its readers are consuming the data. Invalidate stale results on audio replacement, edits or changes to the analysed range or sample rate. Do not discard unchanged shared results just because a mapping changes. Execution order does not track dependencies: invalidate affected downstream keys as well, or change them when their inputs change. A valid cached parent will not visit its dependencies. Coordinate invalidation with any backing store so a later load cannot resurrect stale entries.

## 4. Single-file and XYZ routing

For single files, analyse the supplied descriptor. Skip invalid or empty sources in both modes, even for metadata-only analysers. Never prepare a zero-length whole-file block. For XYZ, iterate loaded mappings offline, skip null, empty or invalid references and deduplicate by `SampleReference*` per processor invocation. Iterate **samples first, analysers second**: bind one source, run all children in declaration order, release temporary entries, then move to the next source. This bounds temporary cache usage to one sample. On a parent XYZ descriptor `numSamples` counts mappings, not audio frames.

Create a temporary non-owning child `ExternalData` per unique source with ordinary audio-file semantics, `isXYZ() == false`, the reference's actual channel pointers, sample count, rate and applicable range. Keep `obj` pointing at the parent `MultiChannelAudioBuffer`. Do not add a metadata pointer to `ExternalData` or copy the whole file to construct its view.

Use a scoped routing override on the parent. Illustrative C++:

```cpp
struct ScopedSampleAnalyser
{
	ScopedSampleAnalyser(MultiChannelAudioBuffer& b, int index)
		: parent(b), previous(b.currentAnalysisSample)
	{
		parent.currentAnalysisSample = b.getXYZItems()[index].data.get();
	}

	~ScopedSampleAnalyser()
	{
		parent.currentAnalysisSample = previous;
	}

	MultiChannelAudioBuffer& parent;
	SampleReference* previous;
	// Non-copyable, non-movable.
};
```

Both `getAnalysisData()` and `getOrCreateAnalysisData()` resolve the same slot:

```cpp
auto& target = currentAnalysisSample != nullptr
	? currentAnalysisSample->analysisData
	: analysisData;
```

Only the creating accessor allocates. Reject ambiguous unscoped XYZ access. For each XYZ sample, enter the routing scope before opening its temporary session and leave it after session cleanup. Nested processors receive the resolved child descriptor and must not enumerate the collection again. Restore the previous target on every exit. Do not use a bound child descriptor after the scope ends.

Use the audio file's existing data write lock for offline mutation, including publication, invalidation and temporary cleanup. Audit callback boundaries before acquiring it: `HardcodedSwappableEffect::DataWithListener::updateData()` already holds it across `setExternalData()`. Assume serialised offline access and a stable collection throughout the pass. Independent parent locks do not protect simultaneous mutation of a shared XYZ reference; such access is outside this milestone. A scoped pointer is not thread synchronisation. Neither audio-thread lookup nor asynchronous work may depend on the override.

## 5. Processor lifecycle and early completion

Use one nonempty variadic processor, including for a single child. Store the actual children directly in a `std::tuple` in C++. In SNEX register equivalent variadic member storage and ordered calls. No parameter class, separate wrapper per child, ordinary audio processing or host reset forwarding. `container::chain` does not forward `setExternalData()` in the existing native or SNEX implementation.

The following is pseudocode. `forEachResolvedSource` performs section 4's validation and scoped routing. Resolve the contract from the innermost marked type but invoke callbacks on the outer object. Forward the source through any nested wrappers before preparation.

```cpp
template <typename... Analysers> struct processor
{
	std::tuple<Analysers...> objects;

	void setExternalData(const ExternalData& ed, int index)
	{
		ScopedInvocation invocation(ed); // Nested calls share the outer failure state.
		forEachResolvedSourceUntilFailure(ed, invocation, [&](const ExternalData& sample)
		{
			auto storage = getOrCreateAnalysisData(sample);
			ScopedTemporarySession session(*storage);
			std::apply([&](auto&... obj)
			{
				(analyseUnlessFailed(obj, sample, index, invocation), ...);
			}, objects);
		});
	}

private:
	template <typename T>
	void analyseUnlessFailed(T& obj, const ExternalData& ed, int index, ScopedInvocation& invocation)
	{
		if (invocation.failed())
			return;

		using A = InnermostAnalyser<T>;
		if (hasValidResult<A>(ed))
			return;

		ScopedPublication target(ed, A::AnalysisIndex, policyOrPersistent<A>());
		obj.setExternalData(ed, index);
		if (invocation.failed())
			return;
		obj.prepare(makeSourceSpecs(ed, A::ProcessingBufferSize));
		if (invocation.failed())
			return;
		resetAndCommitUnlessFailed(obj, target, invocation);

		if (invocation.failed() || hasValidResult<A>(ed))
			return;

		const int limit = A::ProcessingBufferSize;
		const int maxBlockSize = limit == -1 ? ed.numSamples : limit;
		juce::AudioSampleBuffer scratch(ed.numChannels, maxBlockSize);
		processScratchChunks(obj, ed, scratch, invocation);
		if (invocation.failed())
			return;
		processSilentTail(obj, scratch, maxBlockSize, getAnalysisTailSizeOrZero<A>(), invocation);
		resetAndCommitUnlessFailed(obj, target, invocation);
	}
};
```

Both chunk loops stop on failure. `resetAndCommitUnlessFailed` skips reset if already failed, checks again on return and commits only a requested result. Any allocation or commit failure sets the shared failure state.

- **Cache hit:** no child callbacks, dependency traversal, audio copies or scratch allocation for that analyser. Continue with the next tuple member.
- **Metadata-only:** the producer completes the result during initialisation. The first reset publishes it. Return before building process descriptors, allocating scratch or copying audio.
- **Audio analysis:** the first reset has nothing to publish. Process all chunks, then reset again to publish. No separate `processed` flag in client code. Repeated clean resets must be harmless. A failed analysis must not install a partial result.

Use the source's own rate and channels. `PrepareSpecs::blockSize` is the configured maximum chunk size (source length for `-1`), `ed.numSamples` is the total source length and `d.getNumSamples()` is the current block length. A nested FFT child receives spectral specs, including bin count in place of block size. Never infer total source length from those specs.

Allocate a local `juce::AudioSampleBuffer` once per processing pass, sized to the chunk limit or the whole file for `-1`. Copy each chunk into scratch because arbitrary children may process in place. Pass no events and expose exactly the valid samples in the final short block. Preserve original audio. Reuse existing chunking infrastructure where suitable.

### Metadata-only example

```cpp
struct FileLength
{
	SNEX_NODE(FileLength);
	static constexpr int AnalysisIndex = 1239;
	static constexpr int ProcessingBufferSize = -1;
	static constexpr bool IsSegmented = false;
	SNEX_ANALYSER_NODE(int);

	Writer result;

	void setExternalData(const ExternalData& ed, int index)
	{
		result.setExternalData(ed, index);
		result.getData().setSize(1);
		if (result.getData().size() != 1)
		{
			result.fail();
			return;
		}
		result.getCurrentElement() = ed.numSamples;
		result.flushElements();
	}

	void prepare(PrepareSpecs ps) {}
	void reset() { result.flushAnalysis(); }
	void process(ProcessDataDyn& d) {}
};

sample_analysis::processor<FileLength> analyser;
```

### Optional analysis tail

Resolve `AnalysisTailSize` from the same analyser as the required constants. For example, `static constexpr int AnalysisTailSize = 512;` requests exactly 512 silent samples per channel, not 512 blocks or padding to a block boundary. Omission or zero means no extra calls.

After the last real sample, before the final reset, feed the requested silence through the same processing chain without resetting its state. Reuse the source pass's scratch buffer and prepared maximum block size (source length for `-1`). Clear every channel before each tail call because a child may overwrite the scratch audio. Pass no events and expose exactly `min(remainingTail, maxBlockSize)` samples per call. Do not round up the final block. For example, with 1000 source samples, a 512-sample block limit and a 600-sample tail, callback lengths are `512, 488` for audio and `512, 88` for silence.

The tail never changes `ed.numSamples` or the prepared block size. Skip it on cache hits and metadata-only completion. The analyser must account for additional callbacks when sizing result storage or discard unneeded frames. Invalidate incompatible cached results if the tail policy changes.

### Nested FFT analysers

Support `sample_analysis::processor<wrap::fft_analyser<T>>` and mixed plain and wrapped children. Add explicit child `setExternalData()` forwarding to both native `FFTWrapper.h` and SNEX `snex_jit_FFTLibrary.cpp` for analysis mode, without player semantics. Verify nested descriptor forwarding, prepare/reset order and actual frame origins, including negative initial positions. A host chunk can yield zero or multiple spectra. Reset is not a tail flush. An analyser can request a conservative tail such as one FFT length and use `FFTInfo.inputPosition` and the original source length to select the intended final windows. Do not infer extra padding from FFT latency.

## 6. Consumers and composition

Use sibling tuple members for independently requested analyses. A flat list visits every member, so placing temporary prerequisites before a persistent consumer would rerun them even on a consumer cache hit. Instead, declare prerequisites as a nested processor member of the consumer. Example using two temporary, flat scalar producers:

```cpp
// Inside a persistent downstream analyser. Both producers declare:
// static constexpr int StoragePolicy = sample_analysis::Temporary;
sample_analysis::processor<RMS, PeakLevel> dependencies;
RMS::Reader rms;
PeakLevel::Reader peak;
Writer result;

void setExternalData(const ExternalData& ed, int index)
{
	dependencies.setExternalData(ed, index);
	rms.setExternalData(ed, index);
	peak.setExternalData(ed, index);
	result.setExternalData(ed, index);
	// Validate both bindings and sizes before indexing or publishing.
}
```

The outer cache check precedes the consumer's `setExternalData()`. On a hit, skip the entire subtree. On a miss, the nested call runs synchronously on the same sample and slot. When it returns the outer session still owns the temporary results. Other consumers in that session can reuse them. Keep dependencies acyclic; no automatic graph traversal or scheduling.

### Realtime consumption

For realtime lookup keep the existing event selection signature. Add a borrowed `const AnalysisData*` or equivalent view to `SampleData`, updating native/SNEX layout mirrors. In `ExternalData::getSampleWithRate()`, bind it alongside the audio channels directly from the selected reference or single-file storage. Never consult the offline scope override. Clear stale state on failed sample selection.

```cpp
// Following the ordinary event-based sample selection:
length.referTo(sample); // FileLength::Reader
peaks.referTo(sample);  // RegionPeaks::Reader
```

Rebind each reader on selection. A failed binding clears both views and validity; absent metadata must not fail the audio lookup. No second XYZ search, payload copy, allocation, blocking lock, reference-count change or destruction on note-on.

**Lifetime and immutability:** return ordinary `dyn<T>` views. They are read-only by contract, not enforced by the compiler. Consumers must never modify the payload, including through aliases. Use the same audio data lock policy as borrowed audio: hold `DataTryReadLock` for the entire realtime access, not just selection, and skip access on contention. The lock inside `getSampleWithRate()` alone is insufficient. Never reuse a pointer across lock scopes without revalidating or rebinding against current storage; a new lock does not revive an erased entry. Clear stale bindings after replacement, invalidation or unload. Do not add per-voice ownership, mandatory voice termination or a separate reclamation system. Update both mono and stereo layouts in `SampleDataJIT::createComplexType()` and verify offsets and sizes.

## 7. Persistence boundary (provider integration later)

Implement in-memory storage and policy semantics first. Persistence is a provider concern, never a processor or reader responsibility. Keep a generic stream boundary on `AnalysisData`: `writeToStream()` emits only `Persistent` entries, and restored entries must pass validation before becoming visible. Leave per-entry compression out of the analysis layer.

The host writes a snapshot with `AnalysisData::writeToStream()` and restores it with `MultiChannelAudioBuffer::restoreAnalysisData()` under the write lock. Supply a bounded input stream and verify source identity first. Restore is allowed only on a fresh source, never as a merge into an existing or invalidated cache. A versioned native-endian header, checked extents, offset validation and a whole-snapshot checksum protect against accidental corruption. The checksum is not a layout hash. `hasPersistentChanges()` tracks mutations since creation or restore.

- **Embedded sources:** plan to round-trip binary properties through pool `additionalData`. Verify the `ValueTree` conversion and existing whole-metadata compression preserve binary data. Consider startup memory before embedding large payloads in eagerly loaded metadata.
- **External files:** prefer a per-product application-data cache over writing siblings into user libraries. Use a source fingerprint covering audio content, rate, channel configuration and effective range, plus each `AnalysisIndex`. Keep the container format version independent of analyser keys.
- Restore before analysis, track dirty persistent entries, coordinate explicit removal with persisted copies, and write atomically off the realtime path. Missing, corrupt or inaccessible caches are misses, not audio-load failures. Filesystem caching and embedded export integration are follow-up work.

## 8. Acceptance tests

1. Compile native and SNEX examples with primitive and record elements. Verify the one-argument macro, aliases available inside the class, `A::Reader` and `sample_analysis::Reader<A>` parity, and a native producer consumed from SNEX. Reject invalid declarations, unsupported layouts, unmarked children and segmented calls on flat types.
2. Exercise whole-file, chunked, shorter-than-chunk and non-divisible lengths. Confirm rate, channels and lengths. A destructive test child must leave the source unchanged. Verify early completion does not allocate scratch or call `process()`.
3. Test hits, caller-driven single-key and full invalidation followed by normal execution, repeated clean resets, same-size rebinding, changed keys and failed publication. A cached parent must skip nested prerequisites. On a miss, shared temporary dependencies should run once per source session. No stale cursors or partial results.
4. Test single and bulk `flushElements`, zero elements, empty segments, zero segments, negative/out-of-range reads, valid-prefix publication, overflow and malformed headers/offsets. Verify flat specialisations carry no CSR arrays and segmented lookup does not scan the table.
5. Run a multi-child processor over mixed-rate XYZ mappings with duplicate, null and empty references. Verify sample-first order, exactly one run per valid unique reference on a miss, and scoped restoration on early return and nesting. Temporary data must survive inner returns and disappear before processing the next source.
6. Verify multiple readers after one event lookup, missing data, failed events, valid empty results, sustained voices across invalidation and repeated load/unload. Check no realtime allocation, copying or destruction and no leaks.
7. Verify nested FFT source delivery, spectral specs and first/last frame positions for aligned and unaligned source lengths. Test omitted, zero, short, exact-block and multi-block tails, including `-1` mode. Check exact silence on every channel with a destructive child, unchanged source length, no intermediate reset and no tail on either early return. Reject negative or non-constant tail declarations. Report unsupported behaviour rather than bypassing it.

8. Verify all storage policies, including omitted policy, invalid declarations and nested publication context restoration. Reject publication outside the active offline session. Resident and persistent entries survive cleanup; only persistent entries pass the stream filter. Verify invalidated entries cannot reappear when persistence is connected.

9. Verify failed resize with old capacity retained, discard-element writes, producer `fail()` and host publication failure. Inject failure in a nested dependency midway through XYZ. Verify no parent commit, later callbacks or further sources, normal cleanup, preservation of earlier completed results and successful retry. Contrast with a valid empty result that does not abort traversal.
10. Verify certified native numerical records as SNEX heap elements, rejection of unsafe records, both SNEX segmentation spellings, nested writer placement and teardown, generated callback safety and canonical alias identity. Test `<sample_analysis>` alone and both include orders with `<wrap>`.
11. Publish from a project DLL, destroy the node, unload the DLL, then read and clear the host cache. Repeat across reloads. Check allocation ownership, audio lock contention and rebinding after invalidation. Verify size, alignment and segmentation mismatch rejection without a layout hash.

## Implementation references

- `hi_tools/hi_standalone_components/SampleDisplayComponent.h`: `MultiChannelAudioBuffer`, `SampleReference`, `XYZItem`, `XYZPool`.
- `hi_dsp_library/snex_basics/snex_ExternalData.{h,cpp}` and `snex_ArrayTypes.h`: descriptors, sample resolution, locks, `heap<T>` and `dyn<T>`. Depends on the separate SNEX heap binding and allocation-safety work.
- `hi_dsp_library/node_api/helpers/node_macros.h` and `hi_snex/snex_public/snex_jit_GlobalScope.cpp`: existing native and SNEX `SNEX_NODE` definitions.
- `hi_dsp_library/node_api/nodes/processors.h` and `FFTWrapper.{h,cpp}`: chunking and spectral child lifecycle.
- `hi_snex/snex_library/snex_jit_ContainerTypeLibrary.cpp`, `snex_jit_WrapperTypeLibrary.cpp`, `snex_jit_ExternalComplexTypeLibrary.cpp` and `snex_jit_FFTLibrary.cpp`: variadic registration and dispatch patterns. Register `setExternalData` explicitly; the regular container callback list excludes it.
- `hi_core/hi_core/ExternalFilePool.cpp`: pool metadata conversion and compression for later provider integration.
