namespace snex::docs::Math
{
using Op = hise::VectorMath::Operation;

inline auto destination(const char* name)
{
	return Method(name)
		.withReturnType("dyn<float>&", "Reference to the modified destination.")
		.withArgument("dyn<float>&", "dst", "Destination block.");
}

inline auto vramp()
{
	return destination("vramp")
		.withDescription("Fill the block with a linear ramp. Sample `i` receives `start + i * step`.")
		.withArgument("float", "start", "Value of the first sample.")
		.withArgument("float", "step", "Increment per sample. Use a negative step for a falling ramp.")
		.withVectorMath<Op::Ramp>()
		.withExample(R"cpp(
			// Include both endpoints of the fade.
			void fadeIn(block& gains)
			{
				if (gains.size() > 1)
					Math.vramp(gains, 0.0f, 1.0f / (float)(gains.size() - 1));
			})cpp");
}

inline auto complexProduct(const char* name)
{
	return Method(name)
		.withArgument("dyn<float>&", "x", "Real input and output.")
		.withArgument("dyn<float>&", "y", "Imaginary input and output.")
		.withArgument("const dyn<float>&", "a", "Real part of the multiplier.")
		.withArgument("const dyn<float>&", "b", "Imaginary part of the multiplier.");
}

inline auto complexMethods(const Class& type)
{
	return type
		.withMethod(Method("vcomplex2magphase")
			.withDescription("Convert split complex bins to polar coordinates in place. Zero bins get zero phase.")
			.withArgument("dyn<float>&", "real", "Real parts, replaced by linear magnitudes.")
			.withArgument("dyn<float>&", "imag", "Imaginary parts, replaced by phases in radians.")
			.withVectorMath<Op::ComplexToMagPhase>())
		.withMethod(Method("vmagphase2complex")
			.withDescription("Convert magnitude and phase back to split complex bins before resynthesis.")
			.withArgument("dyn<float>&", "magnitude", "Linear magnitudes, replaced by real parts.")
			.withArgument("dyn<float>&", "phase", "Angles in radians, replaced by imaginary parts.")
			.withVectorMath<Op::MagPhaseToComplex>())
		.withMethod(complexProduct("vcmul")
			.withDescription("Multiply `x + iy` by `a + ib` in place, one complex pair per bin.")
			.withVectorMath<Op::ComplexMultiply>())
		.withMethod(complexProduct("vcmulconj")
			.withDescription("Multiply `x + iy` by the conjugate `a - ib` to subtract the multiplier's phase.")
			.withVectorMath<Op::ComplexMultiplyConjugate>())
		.withMethod(Method("vcnormalise")
			.withDescription("Scale nonzero complex bins to unit magnitude while preserving their phase.")
			.withArgument("dyn<float>&", "x", "Real parts, modified in place.")
			.withArgument("dyn<float>&", "y", "Imaginary parts, modified in place.")
			.withVectorMath<Op::ComplexNormalise>())
		.withMethod(destination("vcmagsq")
			.withDescription("Write `x*x + y*y` per bin. Use this to compare power without taking a square root.")
			.withArgument("const dyn<float>&", "x", "Real parts.")
			.withArgument("const dyn<float>&", "y", "Imaginary parts.")
			.withVectorMath<Op::ComplexMagnitudeSquared>());
}

inline auto polarMethods(const Class& type)
{
	return type
		.withMethod(Method("vatan2")
			.withDescription("Replace each vertical coordinate with the angle `atan2(y, x)` in radians.")
			.withReturnType("dyn<float>&", "Reference to `y`.")
			.withArgument("dyn<float>&", "y", "Vertical coordinates and destination.")
			.withArgument("const dyn<float>&", "x", "Horizontal coordinates.")
			.withVectorMath<Op::Atan2>())
		.withMethod(Method("vhypot")
			.withDescription("Replace each real part with the magnitude of `x + iy`.")
			.withReturnType("dyn<float>&", "Reference to `x`.")
			.withArgument("dyn<float>&", "x", "Real parts and destination.")
			.withArgument("const dyn<float>&", "y", "Imaginary parts.")
			.withVectorMath<Op::Hypot>())
		.withMethod(Method("vsincos")
			.withDescription("Compute sine and cosine together into separate output blocks.")
			.withArgument("dyn<float>&", "sine", "Sine output.")
			.withArgument("dyn<float>&", "cosine", "Cosine output.")
			.withArgument("const dyn<float>&", "angle", "Input angles in radians.")
			.withVectorMath<Op::SinCos>())
		.withMethod(Method("vwrapphase")
			.withDescription("Wrap phase differences to `[-pi, pi)` in place.")
			.withReturnType("dyn<float>&", "Reference to `phase`.")
			.withArgument("dyn<float>&", "phase", "Angles in radians.")
			.withVectorMath<Op::WrapPhase>());
}

inline auto vectorMethods(const Class& type)
{
	return polarMethods(complexMethods(type))
		.withMethod(destination("vdiv")
			.withDescription("Divide each destination sample by the corresponding divisor in place.")
			.withArgument("const dyn<float>&", "divisor", "Nonzero divisors.")
			.withVectorMath<Op::Divide>())
		.withMethod(destination("vsqrt")
			.withDescription("Take the square root of each nonnegative sample in place.")
			.withVectorMath<Op::SquareRoot>())
		.withMethod(destination("vaddmul")
			.withDescription("Accumulate `a * b` into the destination, for example to mix a signal with a gain ramp.")
			.withArgument("const dyn<float>&", "a", "First factor.")
			.withArgument("const dyn<float>&", "b", "Second factor.")
			.withVectorMath<Op::AddMultiply>())
		.withMethod(destination("vaddmuls")
			.withDescription("Mix a source block into the destination at a constant gain.")
			.withArgument("const dyn<float>&", "a", "Source block.")
			.withArgument("float", "scale", "Linear gain.")
			.withVectorMath<Op::AddMultiplyScalar>())
		.withMethod(vramp())
		.withMethod(destination("vthresh")
			.withDescription("Raise samples below a minimum to that value. Larger samples stay unchanged.")
			.withArgument("float", "threshold", "Lower bound.")
			.withVectorMath<Op::Threshold>())
		.withMethod(destination("vmax")
			.withDescription("Keep the larger of the two values at each sample position.")
			.withArgument("const dyn<float>&", "other", "Block to compare with the destination.")
			.withVectorMath<Op::Maximum>())
		.withMethod(Method("venergy")
			.withDescription("Measure the energy of a block without normalising by its length.")
			.withReturnType("float", "Sum of squared samples, or zero for an empty block.")
			.withArgument("const dyn<float>&", "x", "Input block.")
			.withVectorMath<Op::Energy>())
		.withMethod(Method("vdot")
			.withDescription("Compute the dot product of two blocks without changing either one.")
			.withReturnType("float", "Sum of pairwise products, or zero for empty blocks.")
			.withArgument("const dyn<float>&", "x", "First input block.")
			.withArgument("const dyn<float>&", "y", "Second input block.")
			.withVectorMath<Op::Dot>());
}

inline auto blockMethods(const Class& type)
{
	// These older registrations expose block references as pointer& in the SNEX function map.
	auto blockOp = [](const char* name, const char* text)
	{
		return Method(name).withDescription(text)
			.withReturnType("pointer&", "Reference to the modified destination block.")
			.withArgument("pointer&", "dst", "Destination block, modified in place.");
	};
	auto pair = [&](const char* name, const char* text)
	{
		return blockOp(name, text).withArgument("pointer&", "source", "Source block of the same length.");
	};
	return type
		.withMethod(Method("peak")
			.withDescription("Find the peak amplitude of a block without changing the samples.")
			.withReturnType("float", "Largest absolute sample value, in linear units.")
			.withArgument("const dyn<float>&", "input", "Block to scan."))
		.withMethod(blockOp("vmuls", "Scale every sample by the same gain.")
			.withArgument("float", "scale", "Linear gain. Use `Math.db2gain()` for a level in dB."))
		.withMethod(blockOp("vadds", "Add a constant offset to every sample.")
			.withArgument("float", "offset", "Amount to add."))
		.withMethod(blockOp("vmovs", "Fill the block with a constant.")
			.withArgument("float", "value", "Replacement value for every sample."))
		.withMethod(pair("vmul", "Multiply corresponding samples, for example to apply a gain envelope."))
		.withMethod(pair("vadd", "Mix the source into the destination at unity gain."))
		.withMethod(pair("vsub", "Subtract the source from the destination sample by sample."))
		.withMethod(pair("vmov", "Copy the source samples into the destination without redirecting the block."));
}

inline auto interval(const juce::String& t, const char* name, const char* text, const char* result,
                     const char* input, const char* lower, const char* upper)
{
	return Method(name).withDescription(text).withReturnType(t, result)
		.withArgument(t, "input", input)
		.withArgument(t, "lowerLimit", lower)
		.withArgument(t, "upperLimit", upper);
}

inline auto scalarMethods(const Class& type, const juce::String& t)
{
	auto compare = [&](const char* name, const char* result)
	{
		return Method(name).withDescription("Compare two values of the same type.").withReturnType(t, result)
			.withArgument(t, "firstValue", "First operand.")
			.withArgument(t, "secondValue", "Second operand.");
	};
	return type
		.withMethod(compare("min", "The smaller value."))
		.withMethod(compare("max", "The larger value."))
		.withMethod(Method("abs").withDescription("Remove the sign without changing the numeric type.")
			.withReturnType(t, "Absolute value.").withArgument(t, "input", "Signed value."))
		.withMethod(interval(t, "range", "Clamp a value to an inclusive interval.", "Value limited to the bounds.",
			"Value to clamp.", "Minimum.", "Maximum, at least as large as the minimum."))
		.withMethod(Method("fmod").withDescription("Compute the signed remainder after division.")
			.withReturnType(t, "Remainder with the sign of the dividend.")
			.withArgument(t, "input", "Dividend.").withArgument(t, "limit", "Nonzero divisor.")
			.withHint("For cyclic positions use `Math.wrap()` instead. `Math.fmod(-1, 8)` returns -1."))
		.withMethod(Method("wrap").withDescription("Wrap a position into a cycle starting at zero.")
			.withReturnType(t, "Position in `[0, limit)`. For example, `Math.wrap(-1, 8)` returns 7.")
			.withArgument(t, "input", "Position to wrap. For portability keep it at or above `-limit`.")
			.withArgument(t, "limit", "Positive cycle length."));
}

inline auto floatingMethods(Class type, const juce::String& t)
{
	auto unary = [&](const char* name, const char* text, const char* input, const char* result)
	{
		type = std::move(type).withMethod(Method(name).withDescription(text).withReturnType(t, result)
			.withArgument(t, "input", input));
	};
	unary("sin", "Compute the sine of an angle.", "Angle in radians.", "Sine in `[-1, 1]`.");
	unary("cos", "Compute the cosine of an angle.", "Angle in radians.", "Cosine in `[-1, 1]`.");
	unary("tan", "Compute the tangent away from odd multiples of pi/2.", "Angle in radians.", "Sine divided by cosine.");
	unary("asin", "Invert sine.", "Value in `[-1, 1]`.", "Angle in radians from -pi/2 to pi/2.");
	unary("acos", "Invert cosine.", "Value in `[-1, 1]`.", "Angle in radians from 0 to pi.");
	unary("atan", "Convert a slope to an angle.", "Slope.", "Angle in radians between -pi/2 and pi/2.");
	unary("sinh", "Compute hyperbolic sine.", "Real argument.", "Hyperbolic sine.");
	unary("cosh", "Compute hyperbolic cosine.", "Real argument.", "Hyperbolic cosine, at least 1.");
	unary("tanh", "Apply a smooth, symmetric saturation curve.", "Signal level.", "Saturated value in `[-1, 1]`.");
	unary("atanh", "Invert hyperbolic tangent.", "Value strictly between -1 and 1.", "Inverse hyperbolic tangent.");
	unary("log", "Compute the natural logarithm.", "Positive value.", "Logarithm to base e.");
	unary("log10", "Compute the common logarithm.", "Positive value.", "Logarithm to base 10.");
	unary("exp", "Compute the exponential.", "Exponent.", "Euler's number raised to the input.");
	unary("sqr", "Square a value, for example to accumulate energy.", "Value to square.", "Input times itself.");
	unary("sqrt", "Compute the principal square root.", "Nonnegative value.", "Nonnegative square root.");
	unary("ceil", "Round toward positive infinity.", "Value to round.", "Smallest integer not below the input.");
	unary("floor", "Round toward negative infinity.", "Value to round.", "Largest integer not above the input.");
	unary("round", "Round to the nearest integer using float precision.", "Value to round.",
		"Rounded value in the input type. Halfway cases round away from zero.");
	unary("sanitize", "Remove invalid samples.", "Sample to check.",
		"Original sample with infinities, NaNs and denormals replaced by zero.");
	unary("sign", "Check the sign of a finite value.", "Signed value.", "-1, 0 or 1.");
	unary("db2gain", "Convert decibels to linear gain.", "Level in dB.",
		"Amplitude ratio. 0 dB gives unity gain and levels at or below -100 dB give zero.");
	auto gain2db = Method("gain2db")
		.withDescription("Convert linear gain to decibels.")
		.withReturnType(t, "Level in dB, floored at -100 dB for very small or nonpositive gains.")
		.withArgument(t, "input", "Amplitude ratio, not a signed audio sample.");
	if (t == "float")
		gain2db = gain2db.withExample(R"cpp(
			float rmsDb(block& samples)
			{
				if (samples.size() == 0)
					return -100.0f;

				float meanSquare = Math.venergy(samples) / (float)samples.size();
				return Math.gain2db(Math.sqrt(meanSquare));
			})cpp");
	type = std::move(type).withMethod(gain2db);
	unary("sig2mod", "Convert bipolar audio to unipolar modulation without clamping.", "Signal in `[-1, 1]`.",
		"Modulation in `[0, 1]`, with silence at 0.5.");
	unary("mod2sig", "Convert unipolar modulation to a bipolar signal without clamping.", "Value in `[0, 1]`.",
		"Signal in `[-1, 1]`, with 0.5 mapped to zero.");

	auto fast = [&](const char* name, const char* exact, const char* domain)
	{
		type = std::move(type).withMethod(Method(name)
			.withDescription(juce::String("Approximate `Math.") + exact + "()` over a limited input range.")
			.withReturnType(t, "Approximate result. The input is not clamped.")
			.withArgument(t, "input", domain));
	};
	fast("fastsin", "sin", "Radians in `[-pi, pi]`. Wrap oscillator phase first.");
	fast("fastcos", "cos", "Radians in `[-pi, pi]`. Wrap oscillator phase first.");
	fast("fasttan", "tan", "Radians strictly between -pi/2 and pi/2.");
	fast("fastsinh", "sinh", "Value in `[-5, 5]`.");
	fast("fastcosh", "cosh", "Value in `[-5, 5]`.");
	fast("fasttanh", "tanh", "Value in `[-5, 5]`.");
	fast("fastexp", "exp", "Exponent in `[-6, 4]`.");

	return type
		.withMethod(Method("isinf").withDescription("Test for positive or negative infinity.")
			.withReturnType("int", "1 for either infinity, otherwise 0.").withArgument(t, "value", "Value to test."))
		.withMethod(Method("isnan").withDescription("Test for a not-a-number result.")
			.withReturnType("int", "1 for NaN, otherwise 0.").withArgument(t, "value", "Value to test."))
		.withMethod(Method("pow").withDescription("Raise a number to a power.")
			.withReturnType(t, "Base raised to the exponent.")
			.withArgument(t, "base", "Use a nonnegative base for fractional powers.")
			.withArgument(t, "exponent", "Power to apply."))
		.withMethod(interval(t, "map", "Map a normalised position to an interval without clamping.",
			"Interpolated value. Positions outside `[0, 1]` extrapolate.", "Normalised position.",
			"Value at 0.", "Value at 1."))
		.withMethod(interval(t, "norm", "Invert `Math.map()` without clamping.",
			"Position relative to the interval.", "Value to convert.", "Maps to 0.", "Maps to 1. Must differ from the start."))
		.withMethod(interval(t, "smoothstep", "Fade smoothly between two thresholds with zero slope at each end.",
			"0 below the start, 1 above the end and a cubic transition in between.", "Position.",
			"Start of transition.", "End of transition, greater than the start."));
}

inline auto constants()
{
	return Class("Math")
		.withConstant("double", "PI", "Radians in half a cycle. Multiply by 2 for a full turn.", hmath::PI)
		.withConstant("double", "E", "Euler's number, the base of `Math.log()` and `Math.exp()`.", hmath::E)
		.withConstant("double", "SQRT2", "Square root of two. Divide by this to scale a sine peak to RMS.", hmath::SQRT2)
		.withConstant("double", "FORTYTWO", "Exact test value 42, provided for compiler checks.", hmath::FORTYTWO);
}

inline auto create()
{
	auto type = constants()
		.withDescription("Use `Math.` for scalar calculations and whole-block operations. Match the precision "
			"of scalar arguments. For vector operations pass equally sized blocks and keep spectral planes separate.")
		.withMethod(Method("random").withDescription("Generate a random single-precision value.")
			.withReturnType("float", "Random value in `[0, 1)`."))
		.withMethod(Method("randomDouble").withDescription("Generate a random double-precision value.")
			.withReturnType("double", "Random value in `[0, 1)`."));
	for (auto t : { "int", "double", "float" }) type = scalarMethods(type, t);
	for (auto t : { "double", "float" }) type = floatingMethods(std::move(type), t);
	return vectorMethods(blockMethods(type));
}
} // namespace snex::docs::Math
