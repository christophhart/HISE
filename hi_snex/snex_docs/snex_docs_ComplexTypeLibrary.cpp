namespace snex::docs::span
{
inline auto size()
{
	return Method("size")
		.withDescription("Use the fixed length as a loop bound, even when the elements are themselves arrays.")
		.withReturnType("int", "The template argument `NumElements`, not the size in bytes.");
}

inline auto isSimdable()
{
	return Method("isSimdable")
		.withDescription("Check whether the length fits whole groups of four. This does not check the element type.")
		.withReturnType("int", "1 if `NumElements` is divisible by four, otherwise 0.");
}

inline auto toSimd()
{
	return Method("toSimd")
		.withDescription("Process four floats at a time without copying. Use a `float` span whose length is "
			"divisible by four and a backend that supports vectorisation.")
		.withReturnType("auto&", "The same storage as a span of `NumElements / 4` vectors of type `float4`.");
}

inline auto create()
{
	return Class("span")
		.withDescription("A fixed array that stores its elements inline. Use it for small tables or per-channel "
			"state when the length is known at compile time. Pass it by reference to edit the original.")
		.withTypeTemplateParameter("DataType", "Type of each element.")
		.withIntTemplateParameter("NumElements", "Fixed length.")
		.withExample(R"cpp(
			span<float, 2> previous = { 0.0f };

			void processFrame(span<float, 2>& frame)
			{
				for (int ch = 0; ch < frame.size(); ch++)
				{
					float input = frame[ch];
					frame[ch] = 0.5f * (input + previous[ch]);
					previous[ch] = input;
				}
			})cpp")
		.withMethod(size())
		.withMethod(isSimdable())
		.withMethod(toSimd());
}
} // namespace snex::docs::span

namespace snex::docs::dyn
{
inline auto referTo()
{
	return Method("referTo")
		.withDescription("Point the view at a range of existing elements without copying. Keep the entire range "
			"inside the source and bind the view again after resizing the owner.")
		.withReturnType("dyn<DataType>", "The redirected view, not a copy of the elements.")
		.withArgument("const pointer", "other", "A `span`, `dyn` or `heap` with matching elements.")
		.withArgument("int", "size", "Number of elements to borrow. Use `-1` with offset 0 for the whole array.")
		.withArgument("int", "offset", "Zero-based index of the first element.", 0);
}

inline auto size()
{
	return Method("size")
		.withDescription("Check the current view before indexing it. A slice can be shorter than its source.")
		.withReturnType("int", "Number of elements visible through this view.");
}

inline auto isSimdable()
{
	return Method("isSimdable")
		.withDescription("Check the view itself, since a slice can start at an unaligned address.")
		.withReturnType("int", "1 for a 16-byte aligned start and a length divisible by four, otherwise 0.");
}

inline auto toSimd()
{
	return Method("toSimd")
		.withDescription("Group a float view into vectors without copying. Check `isSimdable()` first.")
		.withReturnType("auto&", "A `dyn<float4>` view of the same samples.")
		.withAvailability("Only available with the AsmJit backend and vectorisation enabled.");
}

inline auto create()
{
	return Class("dyn")
		.withDescription("A borrowed view of contiguous elements. Use `referTo()` to select a slice. "
			"Writes change the source. `block` is an alias for `dyn<float>`.")
		.withWarning("Keep the source alive and do not resize it while using the view.")
		.withTypeTemplateParameter("DataType", "Element type of the source.")
		.withExample(R"cpp(
			void muteTail(block& samples, int start)
			{
				if (start < 0 || start >= samples.size())
					return;

				block tail;
				tail.referTo(samples, samples.size() - start, start);
				for (auto& sample : tail)
					sample = 0.0f;
			})cpp")
		.withMethod(referTo())
		.withMethod(size())
		.withMethod(isSimdable())
		.withMethod(toSimd());
}
} // namespace snex::docs::dyn

namespace snex::docs::heap
{
inline auto size()
{
	return Method("size")
		.withDescription("Check the allocated length before copying a block into the heap.")
		.withReturnType("int", "Number of elements, not bytes. A new heap starts at zero.");
}

inline auto isEmpty()
{
	return Method("isEmpty")
		.withDescription("Check whether the heap has any elements before reading the first one.")
		.withReturnType("int", "1 if the length is zero, otherwise 0.");
}

inline auto setSize()
{
	return Method("setSize")
		.withDescription("A changed size discards the old contents, invalidates borrowed views and zeroes "
			"the new storage. The same size preserves the contents.")
		.withWarning(Warning("Not realtime-safe").withDescription("Never call this on the audio thread, even "
			"for the current size. Allocate in `prepare()`, not in `reset()`, `process()` or their helpers."))
		.withArgument("int", "count", "Number of elements. Pass 0 to release the storage.");
}

inline auto makeCopyOf()
{
	return Method("makeCopyOf")
		.withDescription("Resizes the heap to match the source and copies all elements. "
			"A size change invalidates borrowed views.")
		.withWarning(Warning("Not realtime-safe").withDescription("Never call this on the audio thread, even "
			"if the sizes match. Use `copyFrom()` in `reset()`, `process()` and their helpers instead."))
		.withArgument("const pointer", "source", "A `span`, `dyn` or `heap` with matching elements. "
			"An empty source releases the storage.");
}

inline auto copyFrom()
{
	return Method("copyFrom")
		.withDescription("Copy into preallocated storage on the audio thread without resizing. If the source "
			"is too large, nothing is copied. A shorter source leaves the remaining elements unchanged.")
		.withArgument("const pointer", "source", "A `span`, `dyn` or `heap` of the same element type.");
}

inline auto copyTo()
{
	return Method("copyTo")
		.withDescription("Copy the entire heap without allocating. If the destination is too short, nothing "
			"is copied. To read only part of the heap, use `dyn::referTo()` instead.")
		.withArgument("pointer", "destination", "Writable `span`, `dyn` or `heap` of the same element type.");
}

inline auto create()
{
	return Class("heap")
		.withDescription("An owning array. Declare it as a member or global, not a local.")
		.withTypeTemplateParameter("DataType", "Use `int`, `float`, `double`, borrowed `dyn` or `block` views, "
			"fixed spans or plain structs of these types.")
		.withWarning(Warning("Realtime safety").withDescription("Never call `setSize()` or `makeCopyOf()` on "
			"the audio thread. Allocate in `prepare()` and use `copyFrom()` or `copyTo()` in `process()`."))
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
