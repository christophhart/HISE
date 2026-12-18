namespace snex::docs::index
{
inline auto assignInternal(const char* type)
{
	return Method("assignInternal")
		.withDescription("Store a new position using the index's assignment policy. In ordinary code use `i = value`.")
		.withArgument(type, "value", "New position in the units of this index.");
}

inline auto getFrom(bool interpolate)
{
	return Method("getFrom")
		.withDescription(interpolate ? "Read the neighbours and interpolate. Prefer `data[i]` in sample loops."
			: "Select one element using the index's bounds policy. `data[i]` uses the same lookup.")
		.withReturnType(interpolate ? "auto" : "auto&", interpolate
			? "Interpolated value, not a writable reference." : "Reference to the selected element.")
		.withArgument("const any&", "container", "Nonempty source. A fixed bound must fit the actual storage.");
}

inline auto setLoopRange(bool supportsLoop)
{
	auto method = Method("setLoopRange")
		.withArgument("int", "loopStart", "First element of the repeating section.")
		.withArgument("int", "loopEnd", "Exclusive end in elements, not the loop length.");
	if (!supportsLoop)
		return method.withDescription("This bounds policy ignores loop points. Use `index::looped` to repeat a section.");
	return method
		.withDescription("Set the repeating section for an `index::looped` policy. Other policies ignore this call. "
			"Positions before the start can still read the intro.")
		.withWarning("Keep `0 <= loopStart < loopEnd <= size`. The index stores the range without validating it.");
}

inline auto loopFields(const Class& type, const juce::String& condition = {})
{
	return type
		.withMember("int", "start", "First repeating element. Use `setLoopRange()` to update both fields.", condition)
		.withMember("int", "length", "Loop length in elements, equal to `loopEnd - loopStart`.", condition);
}

inline auto integer(const char* name, bool looping = false, bool unchecked = false)
{
	auto type = Class(name)
		.withIntTemplateParameter("UpperLimit", unchecked
			? "Nominal size. Zero does not enable dynamic bounds checking for an unsafe index."
			: "Exclusive upper bound. Use 0 to take the length from the container at access time.")
		.withIntTemplateParameter("CheckOnAssign", unchecked
			? "Accepted for compatibility. Neither setting checks an unsafe index."
			: "Set to 1 to apply fixed bounds when storing a position. Dynamic bounds defer checks to access.", 0)
		.withMethod(assignInternal("int"))
		.withMethod(getFrom(false))
		.withMethod(setLoopRange(looping));
	if (unchecked) return type;
	return type.withHint("With dynamic bounds, use `data[i]` and advance separately with `++i`. "
		"A cast to `int` or a postfix increment needs a fixed bound.");
}

inline auto floating(const char* name)
{
	auto type = Class(name)
		.withTypeTemplateParameter("FloatType", "Position precision: `float` or `double`.")
		.withTypeTemplateParameter("IndexType", "Integer bounds policy, for example `index::wrapped<0>`.")
		.withMethod(assignInternal("FloatType"))
		.withMethod(getFrom(false))
		.withMethod(setLoopRange(true))
		.withMethod(Method("getIndex")
			.withDescription("Convert the position to element units, truncate toward zero, then add the neighbour "
				"offset before applying the bounds policy.")
			.withReturnType("int", "Element index after bounds handling.")
			.withArgument("int", "limit", "Actual length for dynamic bounds. Fixed indices use `UpperLimit`.")
			.withArgument("int", "delta", "Neighbour offset. Use 0 for the current element and 1 for the next."))
		.withMethod(Method("getAlpha")
			.withDescription("Subtract the truncated integer position from the position in element units.")
			.withReturnType("FloatType", "Interpolation fraction. Negative positions can give a negative fraction.")
			.withArgument("int", "limit", "Length for normalised dynamic positions. Unscaled positions ignore it."));
	return loopFields(type, "Only present when `IndexType` is `index::looped`.");
}

inline auto interpolator(const char* name)
{
	return Class(name)
		.withTypeTemplateParameter("FloatIndexType", "An `index::normalised` or `index::unscaled` type. Its "
			"precision determines the scalar arguments and result of `getInterpolated()`.")
		.withMethod(assignInternal("auto"))
		.withMethod(getFrom(true))
		.withMethod(setLoopRange(true));
}
} // namespace snex::docs::index

namespace snex::docs::index::wrapped
{
inline auto create()
{
	return integer("index::wrapped")
		.withDescription("Use a wrapped integer index for circular buffers. A position equal to the buffer "
			"length reads the first element again. Use `index::wrapped<0>` for a variable-length buffer.")
		.withExample(R"cpp(
			float readCircular(block& buffer, int position)
			{
				if (buffer.size() == 0)
					return 0.0f;

				index::wrapped<0> i;
				i = position;
				return buffer[i];
			})cpp");
}
} // namespace snex::docs::index::wrapped

namespace snex::docs::index::clamped
{
inline auto create()
{
	return integer("index::clamped")
		.withDescription("Hold the nearest endpoint when a position falls outside the array. Use this for a "
			"one-shot envelope where reading past the end should repeat the last value rather than restart.")
		.withHint("For `index::clamped<8>` the last valid position is 7. A bound of 0 uses the container size, "
			"but does not make an empty container readable.");
}
} // namespace snex::docs::index::clamped

namespace snex::docs::index::looped
{
inline auto create()
{
	return loopFields(integer("index::looped", true))
		.withDescription("Play an intro once, then wrap around a repeating section. Set the loop in element "
			"units before reading. For example, `[2, 5)` produces positions 0, 1, 2, 3, 4, 2, 3 and so on.")
		.withExample(R"cpp(
			float readLoop(span<float, 8>& samples, int position)
			{
				index::looped<8> i;
				i.setLoopRange(2, 5);
				i = position;
				return samples[i];
			})cpp");
}
} // namespace snex::docs::index::looped

namespace snex::docs::index::unsafe
{
inline auto create()
{
	return integer("index::unsafe", false, true)
		.withDescription("Use an unchecked position only when the caller guarantees a valid element. "
			"Neither assignment nor lookup wraps or clamps it.")
		.withWarning("Out-of-range access can read or write invalid memory. With interpolation every neighbour "
			"must be valid, even when its weight is zero.");
}
} // namespace snex::docs::index::unsafe

namespace snex::docs::index::normalised
{
inline auto create()
{
	return floating("index::normalised")
		.withDescription("Express a position as a fraction of the full array length. The position is multiplied "
			"by the length, not the last index. Wrap this type in `index::lerp` or `index::hermite` to blend samples.")
		.withHint("At 1.0 a wrapped index returns to the first element while a clamped index holds the last one.");
}
} // namespace snex::docs::index::normalised

namespace snex::docs::index::unscaled
{
inline auto create()
{
	return floating("index::unscaled")
		.withDescription("Store a fractional position in element units, for example a sample playhead. "
			"At 2.25 a direct lookup reads element 2. With `index::lerp` it blends 25 percent toward element 3.");
}
} // namespace snex::docs::index::unscaled

namespace snex::docs::index::lerp
{
inline auto create()
{
	return interpolator("index::lerp")
		.withDescription("Blend two adjacent elements linearly. The wrapped floating-point index supplies the "
			"position units and applies its bounds policy to both reads.")
		.withMethod(Method("getInterpolated")
			.withDescription("Blend two supplied values without reading the current position or a container.")
			.withReturnType("auto", "`x0 + (x1 - x0) * alpha` in the index precision.")
			.withArgument("auto", "x0", "Left sample.")
			.withArgument("auto", "x1", "Right sample.")
			.withArgument("auto", "alpha", "Fraction from 0 at the left sample to 1 at the right sample."))
		.withExample(R"cpp(
			using Phase = index::normalised<float, index::wrapped<0>>;

			float readCycle(block& table, float phase)
			{
				if (table.size() == 0)
					return 0.0f;

				index::lerp<Phase> i;
				i = phase;
				return table[i];
			})cpp");
}
} // namespace snex::docs::index::lerp

namespace snex::docs::index::hermite
{
inline auto create()
{
	return interpolator("index::hermite")
		.withDescription("Use four neighbouring samples for cubic Hermite interpolation between the middle "
			"two. The outer samples determine the slopes. The result can overshoot the input range.")
		.withMethod(Method("getInterpolated")
			.withDescription("Interpolate four supplied samples without reading the container.")
			.withReturnType("auto", "Cubic result in the index precision.")
			.withArgument("auto", "x0", "Sample before the left endpoint.")
			.withArgument("auto", "x1", "Left endpoint.")
			.withArgument("auto", "x2", "Right endpoint.")
			.withArgument("auto", "x3", "Sample after the right endpoint.")
			.withArgument("auto", "alpha", "Fraction from 0 at `x1` to 1 at `x2`."))
		.withExample(R"cpp(
			using Position = index::unscaled<double, index::clamped<8>>;

			double readCurve(span<double, 8>& points, double position)
			{
				index::hermite<Position> i;
				i = position;
				return points[i];
			})cpp");
}
} // namespace snex::docs::index::hermite
