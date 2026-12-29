namespace snex::docs::span
{
inline auto size()
{
	/** @method span.size
	 *  Use the fixed length as a loop bound, even when the elements are themselves arrays.
	 *  @returns The template argument `NumElements`, not the size in bytes.
	 */
	return Method("size")
		.withReturnType("int", "");
}

inline auto create()
{
	/** @class span
	 *  A fixed array that stores its elements inline. Use it for small tables or per-channel state when the length
	 *  is known at compile time. Pass it by reference to edit the original.
	 *  @param DataType: Type of each element.
	 *  @param NumElements: Fixed length.
	 *  @example
	 *  ```cpp
	 *  span<float, 2> previous = { 0.0f };
	 *
	 *  void processFrame(span<float, 2>& frame)
	 *  {
	 *  	for (int ch = 0; ch < frame.size(); ch++)
	 *  	{
	 *  		float input = frame[ch];
	 *  		frame[ch] = 0.5f * (input + previous[ch]);
	 *  		previous[ch] = input;
	 *  	}
	 *  }
	 *  ```
	 */
	return Class("span")
		.withTypeTemplateParameter("DataType", "")
		.withIntTemplateParameter("NumElements", "")
		.withMethod(size());
}
} // namespace snex::docs::span

namespace snex::docs::dyn
{
inline auto referTo()
{
	/** @method dyn.referTo
	 *  Point the view at a range of existing elements without copying. Keep the entire range inside the source and
	 *  bind the view again after resizing the owner.
	 *  @returns The redirected view, not a copy of the elements.
	 *  @param other: A `span`, `dyn` or `heap` with matching elements.
	 *  @param size: Number of elements to borrow. Use `-1` with offset 0 for the whole array.
	 *  @param offset: Zero-based index of the first element.
	 */
	return Method("referTo")
		.withReturnType("dyn<DataType>", "")
		.withArgument("const pointer", "other", "")
		.withArgument("int", "size", "")
		.withArgument("int", "offset", "", 0);
}

inline auto size()
{
	/** @method dyn.size
	 *  Check the current view before indexing it. A slice can be shorter than its source.
	 *  @returns Number of elements visible through this view.
	 */
	return Method("size")
		.withReturnType("int", "");
}

inline auto create()
{
	/** @class dyn
	 *  A borrowed view of contiguous elements. Use `referTo()` to select a slice. Writes change the source. `block`
	 *  is an alias for `dyn<float>`.
	 *  @warning Keep the source alive and do not resize it while using the view.
	 *  @param DataType: Element type of the source.
	 *  @example
	 *  ```cpp
	 *  void muteTail(block& samples, int start)
	 *  {
	 *  	if (start < 0 || start >= samples.size())
	 *  		return;
	 *
	 *  	block tail;
	 *  	tail.referTo(samples, samples.size() - start, start);
	 *  	for (auto& sample : tail)
	 *  		sample = 0.0f;
	 *  }
	 *  ```
	 */
	return Class("dyn")
		.withTypeTemplateParameter("DataType", "")
		.withMethod(referTo())
		.withMethod(size());
}
} // namespace snex::docs::dyn

namespace snex::docs::heap
{
inline auto size()
{
	return Method("size").withReturnType("int", "");
}

inline auto isEmpty()
{
	/** @method heap.isEmpty
	 *  Check whether the heap has any elements before reading the first one.
	 *  @returns 1 if the length is zero, otherwise 0.
	 */
	return Method("isEmpty")
		.withReturnType("int", "");
}

inline auto setSize()
{
	/** @method heap.setSize
	 *  A changed size discards the old contents, invalidates borrowed views and zeroes the new storage. The same
	 *  size preserves the contents.
	 *  @warning Not realtime-safe: Never call this on the audio thread, even for the current size. Allocate in
	 *  `prepare()`, not in `reset()`, `process()` or their helpers.
	 *  @param count: Number of elements. Pass 0 to release the storage.
	 */
	return Method("setSize")
		.withArgument("int", "count", "");
}

inline auto makeCopyOf()
{
	/** @method heap.makeCopyOf
	 *  Resizes the heap to match the source and copies all elements. A size change invalidates borrowed views.
	 *  @warning Not realtime-safe: Never call this on the audio thread, even if the sizes match. Use `copyFrom()`
	 *  in `reset()`, `process()` and their helpers instead.
	 *  @param source: A `span`, `dyn` or `heap` with matching elements. An empty source releases the storage.
	 */
	return Method("makeCopyOf")
		.withArgument("const pointer", "source", "");
}

inline auto copyFrom()
{
	/** @method heap.copyFrom
	 *  Copy into preallocated storage on the audio thread without resizing. If the source is too large, nothing is
	 *  copied. A shorter source leaves the remaining elements unchanged.
	 *  @param source: A `span`, `dyn` or `heap` of the same element type.
	 */
	return Method("copyFrom")
		.withArgument("const pointer", "source", "");
}

inline auto copyTo()
{
	/** @method heap.copyTo
	 *  Copy the entire heap without allocating. If the destination is too short, nothing is copied. To read only
	 *  part of the heap, use `dyn::referTo()` instead.
	 *  @param destination: Writable `span`, `dyn` or `heap` of the same element type.
	 */
	return Method("copyTo")
		.withArgument("pointer", "destination", "");
}

inline auto create()
{
	return Class("heap")
		.withTypeTemplateParameter("DataType", "")
		// Nested positive and negative examples remain attached to their individual warnings.
		.withWarning(Warning("Element defaults")
			.withDescription("All member defaults must be zero, including nested fields. "
				"Set nonzero values after `setSize()` instead.")
			.withBadExample(R"cpp(
				struct Cell { float gain = 1.0f; };
				heap<Cell> cells;)cpp")
			.withExample(R"cpp(
				struct Cell { float gain = 0.0f; };
				heap<Cell> cells;

				void prepare(PrepareSpecs specs)
				{
					cells.setSize(specs.numChannels);
					for (auto& cell : cells)
						cell.gain = 1.0f;
				})cpp"))
		.withWarning(Warning("Element layout").withDescription("No constructors, destructors or base classes. "
			"`heap<DataReadLock>` is invalid. No inline `heap` inside an element, even through a span or struct."))
		.withWarning(Warning("Borrowed views")
			.withDescription("A `dyn` or `block` starts empty. Copies share the samples, not the binding: "
				"rebinding one view leaves the other unchanged. The source must outlive every use. Resizing or "
				"destroying the source can invalidate all copies. Rebind callback views before use in every `process()`.")
			.withExample(R"cpp(
				struct ChannelState { block samples; float peak = 0.0f; };
				heap<ChannelState> channels;

				void prepare(PrepareSpecs specs)
				{
					channels.setSize(specs.numChannels);
				}

				void process(ProcessDataDyn& data)
				{
					int i = 0;
					for (auto& ch : data)
					{
						auto input = data.toChannelData(ch);
						channels[i].samples.referTo(input, input.size());
						channels[i].peak = 0.0f;
						for (auto sample : channels[i].samples)
							channels[i].peak = Math.max(channels[i].peak, Math.abs(sample));
						i++;
					}
				})cpp"))
		.withHint("For independent buffers use `span<heap<float>, 2>`. The outer span holds two heaps. "
			"The reverse nesting in `heap<span<heap<float>, 3>>` is invalid.")
		.withExample(R"cpp(
			heap<float> scratch;

			void prepare(PrepareSpecs specs)
			{
				scratch.setSize(specs.blockSize);
			}

			void process(ProcessDataDyn& data)
			{
				if (scratch.size() < data.getNumSamples())
					return;

				// Reuse the same storage to reverse each channel of this block.
				for (auto& ch : data)
				{
					auto samples = data.toChannelData(ch);
					scratch.copyFrom(samples);
					for (int i = 0; i < samples.size(); i++)
						samples[i] = scratch[samples.size() - 1 - i];
				}
			})cpp")
		.withMethod(size())
		.withMethod(isEmpty())
		.withMethod(setSize())
		.withMethod(makeCopyOf())
		.withMethod(copyFrom())
		.withMethod(copyTo());
}
} // namespace snex::docs::heap
