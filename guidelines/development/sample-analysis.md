# Offline sample analysis in C++ and SNEX

Use `sample_analysis` when a measurement belongs to an audio file rather than a voice. For example, detect
transients once when loading a sample map, then let every voice read the same positions at note-on. For a
measurement that follows the live signal, use the realtime `analyse` nodes instead.

There are three roles: an **analyser** writes one typed result, a **processor** runs analysers on cache misses,
and a **reader** borrows the result from a selected sample. Playback does not need the producer to stay alive.

## A first analyser

This SNEX example stores one integer per file. File length is already available, so it also demonstrates how to
finish without scanning the audio.

```cpp
#include <sample_analysis>

struct FileLength
{
	SNEX_NODE(FileLength);
	static constexpr int AnalysisIndex = 1001;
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
	void process(ProcessDataDyn& d) {} // Not reached: the first reset publishes the length.
};
```

**Native C++:** use the HISE DSP module instead of the SNEX include. Standalone analyser structs can omit
`SNEX_NODE(FileLength)`. The remaining body is the same with `snex::ExternalData`, `snex::Types::PrepareSpecs`
and `snex::Types::ProcessDataDyn` in scope. The processor lives in `scriptnode::sample_analysis`.
Use `constexpr bool` for `IsSegmented` in C++; SNEX also accepts integer `0` or `1`.

Declare the constants before `SNEX_ANALYSER_NODE(T)`. It defines `Writer` and `Reader` for that result.
`T` can be a number or a [heap-compatible numerical record](snex-heap.md). Pick a stable `AnalysisIndex`:
it identifies the result **on the source**, not the external data slot passed as `index`. Two analysers using
one key do not get separate results. Change the key for incompatible formats or semantics, even if the new
record has the same size. A layout check cannot tell seconds from sample positions.

## Run on load, read on playback

Keep the processor as a member of the owning node. Forward the relevant audio slot explicitly from the node's
offline `setExternalData()` callback. Do not call it from the audio thread or forward playback resets to it.

```cpp
sample_analysis::processor<FileLength> measurements;

void setExternalData(const ExternalData& ed, int index)
{
	measurements.setExternalData(ed, index);
}
```

For `processor<FileLength, Transients>`, both analysers run in declaration order on one source before moving to
the next. An XYZ map processes each distinct valid sample reference once, not once per zone. Empty or invalid
sources are skipped. A cache hit skips **all** callbacks for that analyser, so do not rely on their side effects.

Use `get<C>()` to configure a child by zero-based compile-time index before starting analysis. For example,
with `<wrap>` included in SNEX, configure the FFT wrapper itself (not the inner `Spectrum` analyser):

```cpp
using FFT = wrap::fft_analyser<Spectrum>;
sample_analysis::processor<FileLength, FFT> measurements;

void setExternalData(const ExternalData& ed, int index)
{
	measurements.get<1>().setFFTSize(FFT::FFTSize::S1024);
	measurements.setExternalData(ed, index);
}
```

Changing FFT settings does not invalidate cached results. Use a distinct `AnalysisIndex` for each configuration
that must coexist, or invalidate the old result before rerunning analysis.

For playback, select audio as usual, then bind any number of readers to that same selection. This SNEX helper
copies a scalar out while the caller holds the audio read lock. A miss does not make the audio unplayable.

```cpp
FileLength::Reader length; // Equivalent to sample_analysis::Reader<FileLength>

int readLength(const StereoSample& sample)
{
	length.referTo(sample);
	if (!length.isValid() || length.getData().size() == 0)
		return -1;

	return length.getData()[0];
}
```

In native C++, the corresponding lock scope looks like this (`ed` is a current `snex::ExternalData&`):

```cpp
scriptnode::DataTryReadLock read(ed);
if (!read)
	return -1;

snex::StereoSample sample;
if (!ed.getStereoSample(sample, event))
	return -1;

return readLength(sample);
```

`MonoSample` works the same way. **Readers borrow storage.** Treat `getData()` and `getSegment()` as read-only
`dyn<T>` views, even though the type permits writes. Hold the audio read lock through selection, binding and the
last access, including calls into SNEX. The short lock inside sample selection is not enough. On contention,
skip access. For a sustained voice, copy small values while locked or revalidate the selection and rebind before
using views in a new lock scope. Never carry a raw view across replacement, invalidation or unload.

## When the analyser needs audio

On a miss the processor calls `setExternalData()`, `prepare()` and `reset()`. If that reset publishes a result,
processing is finished. Otherwise it calls `process()` for the audio blocks, then `reset()` once more. This is
why the same `reset() { result.flushAnalysis(); }` works for both metadata and audio scans. Initialise per-file
state in `setExternalData()` or `prepare()`, not in a reset that might erase the finished result.

- **Block size:** `-1` requests the whole file. A positive `ProcessingBufferSize` bounds scratch space. Use
  `d.getNumSamples()` for the actual length: the final block can be short. Processing uses a copy of the audio.
- **Writing:** keep `Writer` as a member. Bind it each pass, size its heap during setup and verify the actual
  size. Reused memory may contain old values. Write `getCurrentElement()` then call `flushElements()` per item,
  or bounds-check a bulk write and call `flushElements(n)`. Only the written prefix is published.
- **Empty versus failed:** call `flushElements(0)` for a valid result such as no transients. `isValid()` then
  returns true even though the view is empty. Call `fail()` and return for a real error. This stops the entire
  invocation, including later sources, but does not roll back previously published results.
- **Segments:** set `IsSegmented = true` for variable-length groups, such as peaks per FFT frame. Call
  `setNumSegments(n)` during setup, then `flushSegment()` exactly once per group, including empty groups.
  `getData()` still returns all elements; `getSegment(i)` borrows one group in constant time. Use
  `getNumSegments()` to distinguish an invalid index from an empty group.
- **FFT and tails:** use `sample_analysis::processor<wrap::fft_analyser<Spectrum>>` (also include `<wrap>` in
  SNEX). Set optional `static constexpr int AnalysisTailSize` to the required number of silent samples, default
  zero. Reset does not drain an FFT. Use `FFTInfo.inputPosition` and the original length to select frames:
  the first position can be negative and a block need not produce exactly one spectrum.

## Reuse, dependencies and invalidation

Set optional `static constexpr int StoragePolicy` before the macro. Choose by who needs the result:

| `sample_analysis::` policy | Lifetime |
|---|---|
| `Temporary` | Shared until all analysers finish this source. Use for intermediate results, not playback. |
| `Resident` | Remains in memory with the source until invalidated. Not written to snapshots. |
| `Persistent` (default) | Like `Resident`, but eligible for snapshots. Automatic disk and pool caching are not connected. |

For an offline dependency, call a member `processor<Prerequisite>` from the consuming analyser's
`setExternalData(ed, index)`, then bind `Prerequisite::Reader` with `reader.setExternalData(ed, index)`.
The nested call finishes synchronously on the current file, including inside an XYZ map. Keep dependencies
acyclic. A hit on the consumer skips its prerequisites too.

When inputs change, the owner must invalidate affected keys **including downstream results**. For a resolved
single file, use native `ed.clearAnalysisData(key)` or `ed.clearAllAnalysisData()` under the audio write lock,
then run the usual offline processor again. Do not clear inside an analyser. Changing a threshold, sample rate
or analysed range can make a cached result stale even when the file name and record layout have not changed.
