namespace snex::docs::AnalysisReader
{
inline auto referTo(const char* type)
{
	return Method("referTo")
		.withDescription("Looks up the selected sample under its audio read lock. A miss clears the previous view.")
		.withArgument(type, "sample", "Sample already selected from the audio resource.");
}

inline auto create()
{
	return Class("AnalysisReader")
		.withInclude("sample_analysis")
		.withDescription("Read a sample's stored analysis without running the analyser again. Bind a file with "
			"`setExternalData()` or a selected sample with `referTo()`, then check `isValid()` before reading.")
		.withExample(R"cpp(
			#include <sample_analysis>
			AnalysisReader<int, 198, 0> lengths;
			int readLength(const MonoSample& sample)
			{
				lengths.referTo(sample);
				if (!lengths.isValid() || lengths.getData().size() == 0)
					return -1;
				return lengths.getData()[0];
			}
		)cpp")
		.withWarning("Treat borrowed elements as read-only. Keep the source locked while using them and "
			"discard views before rebinding or releasing the lock.")
		.withTypeTemplateParameter("ElementType", "Match the writer's numeric scalar, fixed span or numeric record.")
		.withIntTemplateParameter("Index", "The producing analyser's `AnalysisIndex`, not the external data slot.")
		.withIntTemplateParameter("Segmented", "Match the writer: 0 for flat data or 1 for segment boundaries.")
		.withMethod(Method("setExternalData")
			.withDescription("Looks up a compatible result for one file. A miss clears the previous view.")
			.withArgument("const ExternalData&", "data", "Audio file supplied to the callback.")
			.withArgument("int", "index", "Forward the callback slot. The template key selects the result."))
		.withMethod(Method("getData")
			.withDescription("Borrows all published elements, including every segment.")
			.withReturnType("dyn<ElementType>&", "Read-only by contract. Check the size even for a valid result."))
		.withMethod(referTo("const MonoSample&"))
		.withMethod(referTo("const StereoSample&"))
		.withMethod(Method("isValid")
			.withDescription("Distinguishes an empty result from a failed lookup.")
			.withReturnType("int", "1 for a matching result, even if empty, or 0 if unavailable."))
		.withMethod(Method("getNumSegments")
			.withAvailability("Only available when `Segmented` is 1.")
			.withDescription("Counts complete segments, including empty ones.")
			.withReturnType("int", "Number of segments, or 0 if the reader is not bound."))
		.withMethod(Method("getSegment")
			.withAvailability("Only available when `Segmented` is 1.")
			.withDescription("Borrows one segment. The next call reuses the same view descriptor.")
			.withReturnType("dyn<ElementType>&", "Read-only by contract. Empty for an invalid index or empty segment.")
			.withArgument("int", "index", "Zero-based segment number below `getNumSegments()`."));
}
} // namespace snex::docs::AnalysisReader

namespace snex::docs::AnalysisWriter
{
inline auto create()
{
	return Class("AnalysisWriter")
		.withInclude("sample_analysis")
		.withDescription("Collect results in an offline analyser. Bind its `Writer` in `setExternalData()`, "
			"size the heap there and call `flushElements()` after writing. Request publication in `reset()`.")
		.withWarning(Warning("Not realtime-safe")
			.withDescription("Allocate element and segment storage off the audio thread."))
		.withHint("See `sample_analysis::processor` for a complete analyser using the generated `Writer` alias.")
		.withTypeTemplateParameter("ElementType", "Self-contained numeric scalar, fixed span or numeric record.")
		.withIntTemplateParameter("Index", "Use the analyser's `AnalysisIndex` to identify its results per file.")
		.withIntTemplateParameter("Segmented", "Use 0 for a flat sequence or 1 to record segment boundaries.")
		.withMethod(Method("setExternalData")
			.withDescription("Binds the writer to the active offline pass and resets the cursor without resizing.")
			.withArgument("const ExternalData&", "data", "Single file passed to the analyser by the processor.")
			.withArgument("int", "index", "Forward the callback slot. The template key identifies the writer."))
		.withMethod(Method("getData")
			.withDescription("Size this storage before writing and verify the size. Call `fail()` if allocation fails.")
			.withReturnType("heap<ElementType>&", "Writable capacity, not just the elements already written."))
		.withMethod(Method("flushElements")
			.withDescription("Advances the cursor without resizing. Exceeding capacity fails the pass.")
			.withArgument("int", "count", "Number of new elements. Use 0 to mark an empty result ready.", 1))
		.withMethod(Method("flushAnalysis")
			.withDescription("Call in `reset()` to publish pending elements after the callback returns. "
				"Publishing at the first reset skips audio processing. Finish all segments first."))
		.withMethod(Method("fail")
			.withDescription("Aborts the active analysis, including subsequent sources. Return from the callback."))
		.withMethod(Method("currentSlot")
			.withDescription("Locates the next write position without advancing. Prefer `getCurrentElement()`.")
			.withReturnType("dyn<ElementType>&", "Reused one-element view. Writes are discarded on failure."))
		.withMethod(Method("getCurrentElement")
			.withDescription("Write one result here, then call `flushElements()` to advance.")
			.withReturnType("ElementType&", "Next writable element, or a discard slot if the write fails."))
		.withMethod(Method("setNumSegments")
			.withAvailability("Only available when `Segmented` is 1.")
			.withDescription("Allocates boundaries once after binding. Close exactly this many segments.")
			.withWarning(Warning("Not realtime-safe")
				.withDescription("Allocate in the offline `setExternalData()` callback."))
			.withArgument("int", "count", "Nonnegative segment count, excluding the initial boundary."))
		.withMethod(Method("flushSegment")
			.withAvailability("Only available when `Segmented` is 1.")
			.withDescription("Closes a segment at the current cursor after `flushElements()`. "
				"Closing twice without advancing records an empty segment."));
}
} // namespace snex::docs::AnalysisWriter

namespace snex::docs::AnalysisPass
{
inline auto offline(const char* name, const char* description)
{
	return Method(name)
		.withDescription(description)
		.withWarning(Warning("Not realtime-safe")
			.withDescription("Use only in the processor's offline dispatch."));
}

inline auto create()
{
	return Class("AnalysisPass")
		.withInclude("sample_analysis")
		.withDescription("Coordinates file iteration and publication for `sample_analysis::processor`. "
			"Use the processor rather than driving this low-level sequence yourself.")
		.withWarning(Warning("Not realtime-safe")
			.withDescription("The stack-local pass holds the source write lock and may allocate scratch audio."))
		.withMethod(offline("start", "Binds the original source once before iteration.")
			.withArgument("const ExternalData&", "data", "Audio resource supplied to the processor."))
		.withMethod(offline("next", "Ends the previous file session and selects the next distinct source.")
			.withReturnType("int", "1 if a file is ready, 0 when iteration stops."))
		.withMethod(offline("file", "Supplies the current source to the analyser after `next()` succeeds.")
			.withReturnType("const ExternalData&", "Borrowed descriptor valid for the current file session."))
		.withMethod(offline("select", "Chooses the result key and storage policy before `begin()`.")
			.withArgument("int", "key", "Child analyser's `AnalysisIndex`.")
			.withArgument("int", "policy", "One of `Temporary`, `Resident` or `Persistent` in `sample_analysis`."))
		.withMethod(offline("dimensions", "Describes the child result layout before checking for cached data.")
			.withArgument("int", "stride", "Size of one element in bytes, including padding.")
			.withArgument("int", "alignment", "Byte alignment, negated for segmented results."))
		.withMethod(offline("begin", "Checks the cache and prepares the current child on a miss.")
			.withReturnType("int", "1 to run the child, 0 to skip it on a cache hit or failure.")
			.withArgument("int", "blockSize", "Positive block limit in samples, or -1 for the entire file.")
			.withArgument("int", "tailSize", "Nonnegative number of silent samples to append per channel."))
		.withMethod(offline("ok", "Checks the pass after a child callback.")
			.withReturnType("int", "1 to continue, 0 if analysis has failed."))
		.withMethod(offline("specs", "Supplies the current child's preparation settings after `begin()` succeeds.")
			.withReturnType("PrepareSpecs&", "Source rate, channel count and maximum block length for this child."))
		.withMethod(offline("commit", "Publishes a pending reset request or prepares to process audio.")
			.withReturnType("int", "1 to enter the block loop, 0 otherwise. Check `ok()` separately for errors.")
			.withArgument("int", "first", "1 after the initial reset, 0 after the final reset."))
		.withMethod(offline("nextBlock", "Copies the next audio block or generates the remaining silent tail.")
			.withReturnType("int", "1 when `block()` is ready, 0 on completion or failure."))
		.withMethod(offline("block", "Supplies the scratch buffer after `nextBlock()` succeeds.")
			.withReturnType("ProcessDataDyn&", "Borrowed audio for this callback only, possibly shorter than the limit."));
}
} // namespace snex::docs::AnalysisPass

namespace snex::docs::sample_analysis
{
inline auto create()
{
	return Class("sample_analysis")
		.withInclude("sample_analysis")
		.withDescription("Choose how long an analyser's results survive by setting its `StoragePolicy`. "
			"Omit the setting for persistent storage.")
		.withConstant("int", "Temporary", "Keep intermediate results until the outermost file session ends.", 0)
		.withConstant("int", "Resident", "Keep results in memory without saving them to disk.", 1)
		.withConstant("int", "Persistent", "Keep results in memory and include them in persistent storage.", 2);
}
} // namespace snex::docs::sample_analysis

namespace snex::docs::sample_analysis::processor
{
inline auto create()
{
	return Class("sample_analysis::processor")
		.withInclude("sample_analysis")
		.withDescription("Run offline analysers in declaration order for each distinct file. Forward the "
			"audio resource to `setExternalData()` and put producers before children that read their results.")
		.withExample(R"cpp(
			#include <sample_analysis>
			struct Length
			{
				SNEX_NODE(Length);
				static constexpr int AnalysisIndex = 198;
				static constexpr int ProcessingBufferSize = -1;
				static constexpr int IsSegmented = 0;
				SNEX_ANALYSER_NODE(int);
				Writer output;
				void setExternalData(const ExternalData& data, int index)
				{
					output.setExternalData(data, index);
					output.getData().setSize(1);
					if (output.getData().size() != 1) { output.fail(); return; }
					output.getCurrentElement() = data.numSamples;
					output.flushElements();
				}
				void prepare(PrepareSpecs specs) {}
				void reset() { output.flushAnalysis(); }
				void process(ProcessDataDyn& block) {}
			};
			sample_analysis::processor<Length> analysis;
			void setExternalData(const ExternalData& data, int index)
			{
				analysis.setExternalData(data, index);
			}
		)cpp")
		.withWarning(Warning("Not realtime-safe")
			.withDescription("Run analysis off the audio thread. It locks the resource and may allocate."))
		.withVariadicTypeTemplateParameter("Analysers", "One or more `SNEX_ANALYSER_NODE` types or wrappers "
			"providing `setExternalData`, `prepare`, `reset` and `process`.")
		.withMethod(Method("get")
			.withDescription("Access a child to configure it before starting analysis.")
			.withIntTemplateParameter("Index", "Zero-based position in `Analysers`.")
			.withReturnType("auto&", "Reference to the object exposed by the selected child."))
		.withMethod(Method("setExternalData")
			.withDescription("Runs each child synchronously unless a matching result is already available.")
			.withWarning(Warning("Not realtime-safe")
				.withDescription("This call takes a write lock and may allocate processing buffers."))
			.withArgument("const ExternalData&", "data", "Audio file or sample collection to analyse.")
			.withArgument("int", "index", "External data slot forwarded to each child."));
}
} // namespace snex::docs::sample_analysis::processor

namespace snex::docs::sample_analysis::Reader
{
inline auto create()
{
	return Class("sample_analysis::Reader")
		.withInclude("sample_analysis")
		.withDescription("Use an analyser's own `AnalysisReader` without repeating its element type, key or "
			"segmentation. Bind the file or selected sample and check `isValid()` before borrowing results.")
		.withTypeTemplateParameter("Analyser", "Completed analyser type declaring the `Reader` alias.");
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
