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
	/** @method Math.vramp
	 *  Fill the block with a linear ramp. Sample `i` receives `start + i * step`.
	 *  @param start: Value of the first sample.
	 *  @param step: Increment per sample. Use a negative step for a falling ramp.
	 *  @example
	 *  ```cpp
	 *  // Include both endpoints of the fade.
	 *  void fadeIn(block& gains)
	 *  {
	 *  	if (gains.size() > 1)
	 *  		Math.vramp(gains, 0.0f, 1.0f / (float)(gains.size() - 1));
	 *  }
	 *  ```
	 */
	return destination("vramp")
		.withArgument("float", "start", "")
		.withArgument("float", "step", "")
		.withVectorMath<Op::Ramp>();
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
		/** @method Math.vcomplex2magphase
		 *  Convert split complex bins to polar coordinates in place. Zero bins get zero phase.
		 *  @param real: Real parts, replaced by linear magnitudes.
		 *  @param imag: Imaginary parts, replaced by phases in radians.
		 */
		.withMethod(Method("vcomplex2magphase")
			.withArgument("dyn<float>&", "real", "")
			.withArgument("dyn<float>&", "imag", "")
			.withVectorMath<Op::ComplexToMagPhase>())
		/** @method Math.vmagphase2complex
		 *  Convert magnitude and phase back to split complex bins before resynthesis.
		 *  @param magnitude: Linear magnitudes, replaced by real parts.
		 *  @param phase: Angles in radians, replaced by imaginary parts.
		 */
		.withMethod(Method("vmagphase2complex")
			.withArgument("dyn<float>&", "magnitude", "")
			.withArgument("dyn<float>&", "phase", "")
			.withVectorMath<Op::MagPhaseToComplex>())
		/** @method Math.vcmul
		 *  Multiply `x + iy` by `a + ib` in place, one complex pair per bin.
		 */
		.withMethod(complexProduct("vcmul")
			.withVectorMath<Op::ComplexMultiply>())
		/** @method Math.vcmulconj
		 *  Multiply `x + iy` by the conjugate `a - ib` to subtract the multiplier's phase.
		 */
		.withMethod(complexProduct("vcmulconj")
			.withVectorMath<Op::ComplexMultiplyConjugate>())
		/** @method Math.vcnormalise
		 *  Scale nonzero complex bins to unit magnitude while preserving their phase.
		 *  @param x: Real parts, modified in place.
		 *  @param y: Imaginary parts, modified in place.
		 */
		.withMethod(Method("vcnormalise")
			.withArgument("dyn<float>&", "x", "")
			.withArgument("dyn<float>&", "y", "")
			.withVectorMath<Op::ComplexNormalise>())
		/** @method Math.vcmagsq
		 *  Write `x*x + y*y` per bin. Use this to compare power without taking a square root.
		 *  @param x: Real parts.
		 *  @param y: Imaginary parts.
		 */
		.withMethod(destination("vcmagsq")
			.withArgument("const dyn<float>&", "x", "")
			.withArgument("const dyn<float>&", "y", "")
			.withVectorMath<Op::ComplexMagnitudeSquared>());
}

inline auto polarMethods(const Class& type)
{
	return type
		/** @method Math.vatan2
		 *  Replace each vertical coordinate with the angle `atan2(y, x)` in radians.
		 *  @returns Reference to `y`.
		 *  @param y: Vertical coordinates and destination.
		 *  @param x: Horizontal coordinates.
		 */
		.withMethod(Method("vatan2")
			.withReturnType("dyn<float>&", "")
			.withArgument("dyn<float>&", "y", "")
			.withArgument("const dyn<float>&", "x", "")
			.withVectorMath<Op::Atan2>())
		/** @method Math.vhypot
		 *  Replace each real part with the magnitude of `x + iy`.
		 *  @returns Reference to `x`.
		 *  @param x: Real parts and destination.
		 *  @param y: Imaginary parts.
		 */
		.withMethod(Method("vhypot")
			.withReturnType("dyn<float>&", "")
			.withArgument("dyn<float>&", "x", "")
			.withArgument("const dyn<float>&", "y", "")
			.withVectorMath<Op::Hypot>())
		/** @method Math.vsincos
		 *  Compute sine and cosine together into separate output blocks.
		 *  @param sine: Sine output.
		 *  @param cosine: Cosine output.
		 *  @param angle: Input angles in radians.
		 */
		.withMethod(Method("vsincos")
			.withArgument("dyn<float>&", "sine", "")
			.withArgument("dyn<float>&", "cosine", "")
			.withArgument("const dyn<float>&", "angle", "")
			.withVectorMath<Op::SinCos>())
		/** @method Math.vwrapphase
		 *  Wrap phase differences to `[-pi, pi)` in place.
		 *  @returns Reference to `phase`.
		 *  @param phase: Angles in radians.
		 */
		.withMethod(Method("vwrapphase")
			.withReturnType("dyn<float>&", "")
			.withArgument("dyn<float>&", "phase", "")
			.withVectorMath<Op::WrapPhase>());
}

inline auto vectorMethods(const Class& type)
{
	return polarMethods(complexMethods(type))
		/** @method Math.vdiv
		 *  Divide each destination sample by the corresponding divisor in place.
		 *  @param divisor: Nonzero divisors.
		 */
		.withMethod(destination("vdiv")
			.withArgument("const dyn<float>&", "divisor", "")
			.withVectorMath<Op::Divide>())
		/** @method Math.vsqrt
		 *  Take the square root of each nonnegative sample in place.
		 */
		.withMethod(destination("vsqrt")
			.withVectorMath<Op::SquareRoot>())
		/** @method Math.vaddmul
		 *  Accumulate `a * b` into the destination, for example to mix a signal with a gain ramp.
		 *  @param a: First factor.
		 *  @param b: Second factor.
		 */
		.withMethod(destination("vaddmul")
			.withArgument("const dyn<float>&", "a", "")
			.withArgument("const dyn<float>&", "b", "")
			.withVectorMath<Op::AddMultiply>())
		/** @method Math.vaddmuls
		 *  Mix a source block into the destination at a constant gain.
		 *  @param a: Source block.
		 *  @param scale: Linear gain.
		 */
		.withMethod(destination("vaddmuls")
			.withArgument("const dyn<float>&", "a", "")
			.withArgument("float", "scale", "")
			.withVectorMath<Op::AddMultiplyScalar>())
		.withMethod(vramp())
		/** @method Math.vthresh
		 *  Raise samples below a minimum to that value. Larger samples stay unchanged.
		 *  @param threshold: Lower bound.
		 */
		.withMethod(destination("vthresh")
			.withArgument("float", "threshold", "")
			.withVectorMath<Op::Threshold>())
		/** @method Math.vmax
		 *  Keep the larger of the two values at each sample position.
		 *  @param other: Block to compare with the destination.
		 */
		.withMethod(destination("vmax")
			.withArgument("const dyn<float>&", "other", "")
			.withVectorMath<Op::Maximum>())
		/** @method Math.venergy
		 *  Measure the energy of a block without normalising by its length.
		 *  @returns Sum of squared samples, or zero for an empty block.
		 *  @param x: Input block.
		 */
		.withMethod(Method("venergy")
			.withReturnType("float", "")
			.withArgument("const dyn<float>&", "x", "")
			.withVectorMath<Op::Energy>())
		/** @method Math.vdot
		 *  Compute the dot product of two blocks without changing either one.
		 *  @returns Sum of pairwise products, or zero for empty blocks.
		 *  @param x: First input block.
		 *  @param y: Second input block.
		 */
		.withMethod(Method("vdot")
			.withReturnType("float", "")
			.withArgument("const dyn<float>&", "x", "")
			.withArgument("const dyn<float>&", "y", "")
			.withVectorMath<Op::Dot>());
}

inline auto blockMethods(const Class& type)
{
	// These older registrations expose block references as pointer& in the SNEX function map.
	auto blockOp = [](const char* name)
	{
		return Method(name)
			.withReturnType("pointer&", "Reference to the modified destination block.")
			.withArgument("pointer&", "dst", "Destination block, modified in place.");
	};
	auto pair = [&](const char* name)
	{
		return blockOp(name).withArgument("pointer&", "source", "Source block of the same length.");
	};
	return type
		/** @method Math.peak
		 *  Find the peak amplitude of a block without changing the samples.
		 *  @returns Largest absolute sample value, in linear units.
		 *  @param input: Block to scan.
		 */
		.withMethod(Method("peak")
			.withReturnType("float", "")
			.withArgument("const dyn<float>&", "input", ""))
		/** @method Math.vmuls
		 *  Scale every sample by the same gain.
		 *  @param scale: Linear gain. Use `Math.db2gain()` for a level in dB.
		 */
		.withMethod(blockOp("vmuls")
			.withArgument("float", "scale", ""))
		/** @method Math.vadds
		 *  Add a constant offset to every sample.
		 *  @param offset: Amount to add.
		 */
		.withMethod(blockOp("vadds")
			.withArgument("float", "offset", ""))
		/** @method Math.vmovs
		 *  Fill the block with a constant.
		 *  @param value: Replacement value for every sample.
		 */
		.withMethod(blockOp("vmovs")
			.withArgument("float", "value", ""))
		/** @method Math.vmul
		 *  Multiply corresponding samples, for example to apply a gain envelope.
		 */
		.withMethod(pair("vmul"))
		/** @method Math.vadd
		 *  Mix the source into the destination at unity gain.
		 */
		.withMethod(pair("vadd"))
		/** @method Math.vsub
		 *  Subtract the source from the destination sample by sample.
		 */
		.withMethod(pair("vsub"))
		/** @method Math.vmov
		 *  Copy the source samples into the destination without redirecting the block.
		 */
		.withMethod(pair("vmov"));
}

inline auto interval(const juce::String& t, const char* name)
{
	return Method(name).withReturnType(t, "")
		.withArgument(t, "input", "")
		.withArgument(t, "lowerLimit", "")
		.withArgument(t, "upperLimit", "");
}

inline auto scalarMethods(const Class& type, const juce::String& t)
{
	auto compare = [&](const char* name)
	{
		return Method(name).withDescription("Compare two values of the same type.").withReturnType(t, "")
			.withArgument(t, "firstValue", "First operand.")
			.withArgument(t, "secondValue", "Second operand.");
	};
	return type
		/** @method Math.min
		 *  @returns The smaller value.
		 */
		.withMethod(compare("min"))
		/** @method Math.max
		 *  @returns The larger value.
		 */
		.withMethod(compare("max"))
		.withMethod(Method("abs").withReturnType(t, "").withArgument(t, "input", ""))
		/** @method Math.range
		 *  Clamp a value to an inclusive interval.
		 *  @returns Value limited to the bounds.
		 *  @param input: Value to clamp.
		 *  @param lowerLimit: Minimum.
		 *  @param upperLimit: Maximum, at least as large as the minimum.
		 */
		.withMethod(interval(t, "range"))
		/** @method Math.fmod
		 *  Compute the signed remainder after division.
		 *  @returns Remainder with the sign of the dividend.
		 *  @param input: Dividend.
		 *  @param limit: Nonzero divisor.
		 *  @hint For cyclic positions use `Math.wrap()` instead. `Math.fmod(-1, 8)` returns -1.
		 */
		.withMethod(Method("fmod")
			.withReturnType(t, "")
			.withArgument(t, "input", "").withArgument(t, "limit", ""))
		/** @method Math.wrap
		 *  Wrap a position into a cycle starting at zero.
		 *  @returns Position in `[0, limit)`. For example, `Math.wrap(-1, 8)` returns 7.
		 *  @param input: Position to wrap. For portability keep it at or above `-limit`.
		 *  @param limit: Positive cycle length.
		 */
		.withMethod(Method("wrap")
			.withReturnType(t, "")
			.withArgument(t, "input", "")
			.withArgument(t, "limit", ""));
}

inline auto floatingMethods(Class type, const juce::String& t)
{
	auto unary = [&](const char* name)
	{
		type = std::move(type).withMethod(Method(name).withReturnType(t, "").withArgument(t, "input", ""));
	};
	/** @method Math.sin
	 *  Compute the sine of an angle.
	 *  @param input: Angle in radians.
	 *  @returns Sine in `[-1, 1]`.
	 */
	unary("sin");
	/** @method Math.cos
	 *  Compute the cosine of an angle.
	 *  @param input: Angle in radians.
	 *  @returns Cosine in `[-1, 1]`.
	 */
	unary("cos");
	/** @method Math.tan
	 *  Compute the tangent away from odd multiples of pi/2.
	 *  @param input: Angle in radians.
	 *  @returns Sine divided by cosine.
	 */
	unary("tan");
	/** @method Math.asin
	 *  Invert sine.
	 *  @param input: Value in `[-1, 1]`.
	 *  @returns Angle in radians from -pi/2 to pi/2.
	 */
	unary("asin");
	/** @method Math.acos
	 *  Invert cosine.
	 *  @param input: Value in `[-1, 1]`.
	 *  @returns Angle in radians from 0 to pi.
	 */
	unary("acos");
	/** @method Math.atan
	 *  Convert a slope to an angle.
	 *  @param input: Slope.
	 *  @returns Angle in radians between -pi/2 and pi/2.
	 */
	unary("atan");
	/** @method Math.sinh
	 *  Compute hyperbolic sine.
	 *  @param input: Real argument.
	 *  @returns Hyperbolic sine.
	 */
	unary("sinh");
	/** @method Math.cosh
	 *  Compute hyperbolic cosine.
	 *  @param input: Real argument.
	 *  @returns Hyperbolic cosine, at least 1.
	 */
	unary("cosh");
	/** @method Math.tanh
	 *  Apply a smooth, symmetric saturation curve.
	 *  @param input: Signal level.
	 *  @returns Saturated value in `[-1, 1]`.
	 */
	unary("tanh");
	/** @method Math.atanh
	 *  Invert hyperbolic tangent.
	 *  @param input: Value strictly between -1 and 1.
	 *  @returns Inverse hyperbolic tangent.
	 */
	unary("atanh");
	/** @method Math.log
	 *  Compute the natural logarithm.
	 *  @param input: Positive value.
	 *  @returns Logarithm to base e.
	 */
	unary("log");
	/** @method Math.log10
	 *  Compute the common logarithm.
	 *  @param input: Positive value.
	 *  @returns Logarithm to base 10.
	 */
	unary("log10");
	/** @method Math.exp
	 *  Compute the exponential.
	 *  @param input: Exponent.
	 *  @returns Euler's number raised to the input.
	 */
	unary("exp");
	/** @method Math.sqr
	 *  Square a value, for example to accumulate energy.
	 *  @param input: Value to square.
	 *  @returns Input times itself.
	 */
	unary("sqr");
	/** @method Math.sqrt
	 *  Compute the principal square root.
	 *  @param input: Nonnegative value.
	 *  @returns Nonnegative square root.
	 */
	unary("sqrt");
	/** @method Math.ceil
	 *  Round toward positive infinity.
	 *  @param input: Value to round.
	 *  @returns Smallest integer not below the input.
	 */
	unary("ceil");
	/** @method Math.floor
	 *  Round toward negative infinity.
	 *  @param input: Value to round.
	 *  @returns Largest integer not above the input.
	 */
	unary("floor");
	/** @method Math.round
	 *  Round to the nearest integer using float precision.
	 *  @param input: Value to round.
	 *  @returns Rounded value in the input type. Halfway cases round away from zero.
	 */
	unary("round");
	/** @method Math.sanitize
	 *  Remove invalid samples.
	 *  @param input: Sample to check.
	 *  @returns Original sample with infinities, NaNs and denormals replaced by zero.
	 */
	unary("sanitize");
	/** @method Math.sign
	 *  Check the sign of a finite value.
	 *  @param input: Signed value.
	 *  @returns -1, 0 or 1.
	 */
	unary("sign");
	/** @method Math.db2gain
	 *  Convert decibels to linear gain.
	 *  @param input: Level in dB.
	 *  @returns Amplitude ratio. 0 dB gives unity gain and levels at or below -100 dB give zero.
	 */
	unary("db2gain");
	/** @method Math.gain2db
	 *  Convert linear gain to decibels.
	 *  @returns Level in dB, floored at -100 dB for very small or nonpositive gains.
	 *  @param input: Amplitude ratio, not a signed audio sample.
	 */
	/** @method Math.gain2db(float)
	 *  @example
	 *  ```cpp
	 *  float rmsDb(block& samples)
	 *  {
	 *  	if (samples.size() == 0)
	 *  		return -100.0f;
	 *
	 *  	float meanSquare = Math.venergy(samples) / (float)samples.size();
	 *  	return Math.gain2db(Math.sqrt(meanSquare));
	 *  }
	 *  ```
	 */
	type = std::move(type).withMethod(Method("gain2db").withReturnType(t, "").withArgument(t, "input", ""));
	/** @method Math.sig2mod
	 *  Convert bipolar audio to unipolar modulation without clamping.
	 *  @param input: Signal in `[-1, 1]`.
	 *  @returns Modulation in `[0, 1]`, with silence at 0.5.
	 */
	unary("sig2mod");
	/** @method Math.mod2sig
	 *  Convert unipolar modulation to a bipolar signal without clamping.
	 *  @param input: Value in `[0, 1]`.
	 *  @returns Signal in `[-1, 1]`, with 0.5 mapped to zero.
	 */
	unary("mod2sig");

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
		/** @method Math.isinf
		 *  Test for positive or negative infinity.
		 *  @returns 1 for either infinity, otherwise 0.
		 *  @param value: Value to test.
		 */
		.withMethod(Method("isinf")
			.withReturnType("int", "").withArgument(t, "value", ""))
		/** @method Math.isnan
		 *  Test for a not-a-number result.
		 *  @returns 1 for NaN, otherwise 0.
		 *  @param value: Value to test.
		 */
		.withMethod(Method("isnan")
			.withReturnType("int", "").withArgument(t, "value", ""))
		/** @method Math.pow
		 *  Raise a number to a power.
		 *  @returns Base raised to the exponent.
		 *  @param base: Use a nonnegative base for fractional powers.
		 *  @param exponent: Power to apply.
		 */
		.withMethod(Method("pow")
			.withReturnType(t, "")
			.withArgument(t, "base", "")
			.withArgument(t, "exponent", ""))
		/** @method Math.map
		 *  Map a normalised position to an interval without clamping.
		 *  @returns Interpolated value. Positions outside `[0, 1]` extrapolate.
		 *  @param input: Normalised position.
		 *  @param lowerLimit: Value at 0.
		 *  @param upperLimit: Value at 1.
		 */
		.withMethod(interval(t, "map"))
		/** @method Math.norm
		 *  Invert `Math.map()` without clamping.
		 *  @returns Position relative to the interval.
		 *  @param input: Value to convert.
		 *  @param lowerLimit: Maps to 0.
		 *  @param upperLimit: Maps to 1. Must differ from the start.
		 */
		.withMethod(interval(t, "norm"))
		/** @method Math.smoothstep
		 *  Fade smoothly between two thresholds with zero slope at each end.
		 *  @returns 0 below the start, 1 above the end and a cubic transition in between.
		 *  @param input: Position.
		 *  @param lowerLimit: Start of transition.
		 *  @param upperLimit: End of transition, greater than the start.
		 */
		.withMethod(interval(t, "smoothstep"));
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
	/** @namespace Math
	 *  Use `Math.` for scalar calculations and whole-block operations. Match the precision of scalar arguments. For
	 *  vector operations pass equally sized blocks and keep spectral planes separate.
	 */
	auto type = constants()
		/** @method Math.random
		 *  Generate a random single-precision value.
		 *  @returns Random value in `[0, 1)`.
		 */
		.withMethod(Method("random")
			.withReturnType("float", ""))
		/** @method Math.randomDouble
		 *  Generate a random double-precision value.
		 *  @returns Random value in `[0, 1)`.
		 */
		.withMethod(Method("randomDouble")
			.withReturnType("double", ""));
	for (auto t : { "int", "double", "float" }) type = scalarMethods(type, t);
	for (auto t : { "double", "float" }) type = floatingMethods(std::move(type), t);
	return vectorMethods(blockMethods(type));
}
} // namespace snex::docs::Math
