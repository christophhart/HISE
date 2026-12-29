namespace snex::docs::AnalysisReader
{
inline auto referTo(const char* type)
{
	/** @method AnalysisReader.referTo
	 *  Looks up the selected sample under its audio read lock. A miss clears the previous view.
	 *  @param sample: Sample already selected from the audio resource.
	 */
	return Method("referTo")
		.withArgument(type, "sample", "");
}

inline auto create()
{
	/** @class AnalysisReader
	 *  Read a sample's stored analysis without running the analyser again. Bind a file with `setExternalData()` or
	 *  a selected sample with `referTo()`, then check `isValid()` before reading.
	 *  @example
	 *  ```cpp
	 *  #include <sample_analysis>
	 *  AnalysisReader<int, 198, 0> lengths;
	 *  int readLength(const MonoSample& sample)
	 *  {
	 *  	lengths.referTo(sample);
	 *  	if (!lengths.isValid() || lengths.getData().size() == 0)
	 *  		return -1;
	 *  	return lengths.getData()[0];
	 *  }
	 *  ```
	 *  @warning Treat borrowed elements as read-only. Keep the source locked while using them and discard views
	 *  before rebinding or releasing the lock.
	 *  @param ElementType: Match the writer's numeric scalar, fixed span or numeric record.
	 *  @param Index: The producing analyser's `AnalysisIndex`, not the external data slot.
	 *  @param Segmented: Match the writer: 0 for flat data or 1 for segment boundaries.
	 */
	return Class("AnalysisReader")
		.withInclude("sample_analysis")
		.withTypeTemplateParameter("ElementType", "")
		.withIntTemplateParameter("Index", "")
		.withIntTemplateParameter("Segmented", "")
		/** @method AnalysisReader.setExternalData
		 *  Looks up a compatible result for one file. A miss clears the previous view.
		 *  @param data: Audio file supplied to the callback.
		 *  @param index: Forward the callback slot. The template key selects the result.
		 */
		.withMethod(Method("setExternalData")
			.withArgument("const ExternalData&", "data", "")
			.withArgument("int", "index", ""))
		/** @method AnalysisReader.getData
		 *  Borrows all published elements, including every segment.
		 *  @returns Read-only by contract. Check the size even for a valid result.
		 */
		.withMethod(Method("getData")
			.withReturnType("dyn<ElementType>&", ""))
		.withMethod(referTo("const MonoSample&"))
		.withMethod(referTo("const StereoSample&"))
		/** @method AnalysisReader.isValid
		 *  Distinguishes an empty result from a failed lookup.
		 *  @returns 1 for a matching result, even if empty, or 0 if unavailable.
		 */
		.withMethod(Method("isValid")
			.withReturnType("int", ""))
		/** @method AnalysisReader.getNumSegments
		 *  Counts complete segments, including empty ones.
		 *  @returns Number of segments, or 0 if the reader is not bound.
		 */
		.withMethod(Method("getNumSegments")
			.withAvailability("Only available when `Segmented` is 1.")
			.withReturnType("int", ""))
		/** @method AnalysisReader.getSegment
		 *  Borrows one segment. The next call reuses the same view descriptor.
		 *  @returns Read-only by contract. Empty for an invalid index or empty segment.
		 *  @param index: Zero-based segment number below `getNumSegments()`.
		 */
		.withMethod(Method("getSegment")
			.withAvailability("Only available when `Segmented` is 1.")
			.withReturnType("dyn<ElementType>&", "")
			.withArgument("int", "index", ""));
}
} // namespace snex::docs::AnalysisReader

namespace snex::docs::AnalysisWriter
{
inline auto create()
{
	/** @class AnalysisWriter
	 *  Collect results in an offline analyser. Bind its `Writer` in `setExternalData()`, size the heap there and
	 *  call `flushElements()` after writing. Request publication in `reset()`.
	 *  @param ElementType: Self-contained numeric scalar, fixed span or numeric record.
	 *  @param Index: Use the analyser's `AnalysisIndex` to identify its results per file.
	 *  @param Segmented: Use 0 for a flat sequence or 1 to record segment boundaries.
	 *  @warning Not realtime-safe: Allocate element and segment storage off the audio thread.
	 *  @hint See `sample_analysis::processor` for a complete analyser using the generated `Writer` alias.
	 */
	return Class("AnalysisWriter")
		.withInclude("sample_analysis")
		.withTypeTemplateParameter("ElementType", "")
		.withIntTemplateParameter("Index", "")
		.withIntTemplateParameter("Segmented", "")
		/** @method AnalysisWriter.setExternalData
		 *  Binds the writer to the active offline pass and resets the cursor without resizing.
		 *  @param data: Single file passed to the analyser by the processor.
		 *  @param index: Forward the callback slot. The template key identifies the writer.
		 */
		.withMethod(Method("setExternalData")
			.withArgument("const ExternalData&", "data", "")
			.withArgument("int", "index", ""))
		/** @method AnalysisWriter.getData
		 *  Size this storage before writing and verify the size. Call `fail()` if allocation fails.
		 *  @returns Writable capacity, not just the elements already written.
		 */
		.withMethod(Method("getData")
			.withReturnType("heap<ElementType>&", ""))
		/** @method AnalysisWriter.flushElements
		 *  Advances the cursor without resizing. Exceeding capacity fails the pass.
		 *  @param count: Number of new elements. Use 0 to mark an empty result ready.
		 */
		.withMethod(Method("flushElements")
			.withArgument("int", "count", "", 1))
		/** @method AnalysisWriter.flushAnalysis
		 *  Call in `reset()` to publish pending elements after the callback returns. Publishing at the first reset
		 *  skips audio processing. Finish all segments first.
		 */
		.withMethod(Method("flushAnalysis"))
		/** @method AnalysisWriter.fail
		 *  Aborts the active analysis, including subsequent sources. Return from the callback.
		 */
		.withMethod(Method("fail"))
		/** @method AnalysisWriter.currentSlot
		 *  Locates the next write position without advancing. Prefer `getCurrentElement()`.
		 *  @returns Reused one-element view. Writes are discarded on failure.
		 */
		.withMethod(Method("currentSlot")
			.withReturnType("dyn<ElementType>&", ""))
		/** @method AnalysisWriter.getCurrentElement
		 *  Write one result here, then call `flushElements()` to advance.
		 *  @returns Next writable element, or a discard slot if the write fails.
		 */
		.withMethod(Method("getCurrentElement")
			.withReturnType("ElementType&", ""))
		/** @method AnalysisWriter.setNumSegments
		 *  Allocates boundaries once after binding. Close exactly this many segments.
		 *  @param count: Nonnegative segment count, excluding the initial boundary.
		 *  @warning Not realtime-safe: Allocate in the offline `setExternalData()` callback.
		 */
		.withMethod(Method("setNumSegments")
			.withAvailability("Only available when `Segmented` is 1.")
			.withArgument("int", "count", ""))
		/** @method AnalysisWriter.flushSegment
		 *  Closes a segment at the current cursor after `flushElements()`. Closing twice without advancing records
		 *  an empty segment.
		 */
		.withMethod(Method("flushSegment")
			.withAvailability("Only available when `Segmented` is 1."));
}
} // namespace snex::docs::AnalysisWriter

namespace snex::docs::AnalysisPass
{
inline auto offline(const char* name)
{
	return Method(name)
		.withWarning(Warning("Not realtime-safe")
			.withDescription("Use only in the processor's offline dispatch."));
}

inline auto create()
{
	/** @class AnalysisPass
	 *  Coordinates file iteration and publication for `sample_analysis::processor`. Use the processor rather than
	 *  driving this low-level sequence yourself.
	 *  @warning Not realtime-safe: The stack-local pass holds the source write lock and may allocate scratch audio.
	 */
	return Class("AnalysisPass")
		.withInclude("sample_analysis")
		/** @method AnalysisPass.start
		 *  Binds the original source once before iteration.
		 *  @param data: Audio resource supplied to the processor.
		 */
		.withMethod(offline("start")
			.withArgument("const ExternalData&", "data", ""))
		/** @method AnalysisPass.next
		 *  Ends the previous file session and selects the next distinct source.
		 *  @returns 1 if a file is ready, 0 when iteration stops.
		 */
		.withMethod(offline("next")
			.withReturnType("int", ""))
		/** @method AnalysisPass.file
		 *  Supplies the current source to the analyser after `next()` succeeds.
		 *  @returns Borrowed descriptor valid for the current file session.
		 */
		.withMethod(offline("file")
			.withReturnType("const ExternalData&", ""))
		/** @method AnalysisPass.select
		 *  Chooses the result key and storage policy before `begin()`.
		 *  @param key: Child analyser's `AnalysisIndex`.
		 *  @param policy: One of `Temporary`, `Resident` or `Persistent` in `sample_analysis`.
		 */
		.withMethod(offline("select")
			.withArgument("int", "key", "")
			.withArgument("int", "policy", ""))
		/** @method AnalysisPass.dimensions
		 *  Describes the child result layout before checking for cached data.
		 *  @param stride: Size of one element in bytes, including padding.
		 *  @param alignment: Byte alignment, negated for segmented results.
		 */
		.withMethod(offline("dimensions")
			.withArgument("int", "stride", "")
			.withArgument("int", "alignment", ""))
		/** @method AnalysisPass.begin
		 *  Checks the cache and prepares the current child on a miss.
		 *  @returns 1 to run the child, 0 to skip it on a cache hit or failure.
		 *  @param blockSize: Positive block limit in samples, or -1 for the entire file.
		 *  @param tailSize: Nonnegative number of silent samples to append per channel.
		 */
		.withMethod(offline("begin")
			.withReturnType("int", "")
			.withArgument("int", "blockSize", "")
			.withArgument("int", "tailSize", ""))
		/** @method AnalysisPass.ok
		 *  Checks the pass after a child callback.
		 *  @returns 1 to continue, 0 if analysis has failed.
		 */
		.withMethod(offline("ok")
			.withReturnType("int", ""))
		/** @method AnalysisPass.specs
		 *  Supplies the current child's preparation settings after `begin()` succeeds.
		 *  @returns Source rate, channel count and maximum block length for this child.
		 */
		.withMethod(offline("specs")
			.withReturnType("PrepareSpecs&", ""))
		/** @method AnalysisPass.commit
		 *  Publishes a pending reset request or prepares to process audio.
		 *  @returns 1 to enter the block loop, 0 otherwise. Check `ok()` separately for errors.
		 *  @param first: 1 after the initial reset, 0 after the final reset.
		 */
		.withMethod(offline("commit")
			.withReturnType("int", "")
			.withArgument("int", "first", ""))
		/** @method AnalysisPass.nextBlock
		 *  Copies the next audio block or generates the remaining silent tail.
		 *  @returns 1 when `block()` is ready, 0 on completion or failure.
		 */
		.withMethod(offline("nextBlock")
			.withReturnType("int", ""))
		/** @method AnalysisPass.block
		 *  Supplies the scratch buffer after `nextBlock()` succeeds.
		 *  @returns Borrowed audio for this callback only, possibly shorter than the limit.
		 */
		.withMethod(offline("block")
			.withReturnType("ProcessDataDyn&", ""));
}
} // namespace snex::docs::AnalysisPass

namespace snex::docs::sample_analysis
{
inline auto create()
{
	/** @namespace sample_analysis
	 *  Choose how long an analyser's results survive by setting its `StoragePolicy`. Omit the setting for
	 *  persistent storage.
	 */
	return Class("sample_analysis")
		.withInclude("sample_analysis")
		.withConstant("int", "Temporary", "Keep intermediate results until the outermost file session ends.", 0)
		.withConstant("int", "Resident", "Keep results in memory without saving them to disk.", 1)
		.withConstant("int", "Persistent", "Keep results in memory and include them in persistent storage.", 2);
}
} // namespace snex::docs::sample_analysis

namespace snex::docs::sample_analysis::processor
{
inline auto create()
{
	/** @class sample_analysis::processor
	 *  Run offline analysers in declaration order for each distinct file. Forward the audio resource to
	 *  `setExternalData()` and put producers before children that read their results.
	 *  @example
	 *  ```cpp
	 *  #include <sample_analysis>
	 *  struct Length
	 *  {
	 *  	SNEX_NODE(Length);
	 *  	static constexpr int AnalysisIndex = 198;
	 *  	static constexpr int ProcessingBufferSize = -1;
	 *  	static constexpr int IsSegmented = 0;
	 *  	SNEX_ANALYSER_NODE(int);
	 *  	Writer output;
	 *  	void setExternalData(const ExternalData& data, int index)
	 *  	{
	 *  		output.setExternalData(data, index);
	 *  		output.getData().setSize(1);
	 *  		if (output.getData().size() != 1) { output.fail(); return; }
	 *  		output.getCurrentElement() = data.numSamples;
	 *  		output.flushElements();
	 *  	}
	 *  	void prepare(PrepareSpecs specs) {}
	 *  	void reset() { output.flushAnalysis(); }
	 *  	void process(ProcessDataDyn& block) {}
	 *  };
	 *  sample_analysis::processor<Length> analysis;
	 *  void setExternalData(const ExternalData& data, int index)
	 *  {
	 *  	analysis.setExternalData(data, index);
	 *  }
	 *  ```
	 *  @param Analysers: One or more `SNEX_ANALYSER_NODE` types or wrappers providing `setExternalData`, `prepare`,
	 *  `reset` and `process`.
	 *  @warning Not realtime-safe: Run analysis off the audio thread. It locks the resource and may allocate.
	 */
	return Class("sample_analysis::processor")
		.withInclude("sample_analysis")
		.withVariadicTypeTemplateParameter("Analysers", "")
		/** @method sample_analysis::processor.get
		 *  Access a child to configure it before starting analysis.
		 *  @param Index: Zero-based position in `Analysers`.
		 *  @returns Reference to the object exposed by the selected child.
		 */
		.withMethod(Method("get")
			.withIntTemplateParameter("Index", "")
			.withReturnType("auto&", ""))
		/** @method sample_analysis::processor.setExternalData
		 *  Runs each child synchronously unless a matching result is already available.
		 *  @warning Not realtime-safe: This call takes a write lock and may allocate processing buffers.
		 *  @param data: Audio file or sample collection to analyse.
		 *  @param index: External data slot forwarded to each child.
		 */
		.withMethod(Method("setExternalData")
			.withArgument("const ExternalData&", "data", "")
			.withArgument("int", "index", ""));
}
} // namespace snex::docs::sample_analysis::processor

namespace snex::docs::sample_analysis::Reader
{
inline auto create()
{
	/** @class sample_analysis::Reader
	 *  Use an analyser's own `AnalysisReader` without repeating its element type, key or segmentation. Bind the
	 *  file or selected sample and check `isValid()` before borrowing results.
	 *  @param Analyser: Completed analyser type declaring the `Reader` alias.
	 */
	return Class("sample_analysis::Reader")
		.withInclude("sample_analysis")
		.withTypeTemplateParameter("Analyser", "");
}
} // namespace snex::docs::sample_analysis::Reader

namespace snex::docs
{
void addSampleAnalysisDocs(hise::ValidatedJSON::MetadataItem& root)
{
	root.children.add(AnalysisReader::create().toMetadata());
	root.children.add(AnalysisWriter::create().toMetadata());
	root.children.add(AnalysisPass::create().toMetadata());
	root.children.add(sample_analysis::create().toMetadata());
	root.children.add(sample_analysis::processor::create().toMetadata());
	root.children.add(sample_analysis::Reader::create().toMetadata());
}
} // namespace snex::docs
