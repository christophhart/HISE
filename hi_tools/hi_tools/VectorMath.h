#pragma once

// JUCE FFT can use the Visual Studio IPP integration even when USE_IPP is off.
#if JUCE_MAC || JUCE_IOS
#define HISE_VECTOR_MATH_ACCELERATE 1
#elif USE_IPP || _IPP_SEQUENTIAL_STATIC || _IPP_SEQUENTIAL_DYNAMIC || _IPP_PARALLEL_STATIC || _IPP_PARALLEL_DYNAMIC
#define HISE_VECTOR_MATH_IPP 1
#endif

namespace hise
{
/** Best uses the platform's compile-time choice for the requested operation. */
enum class VectorOpBackend { Best, VendorLibrary, XSIMD, Scalar, Juce };

namespace vector_math_detail
{
	template <VectorOpBackend B> struct RealKernels
	{
		static void atan2(float* y, const float* x, int size) noexcept;
		static void hypot(float* x, const float* y, int size) noexcept;
		static void sincos(float* sine, float* cosine, const float* angle, int size) noexcept;
		static void wrapPhase(float* phase, int size) noexcept;
		static void divide(float* dst, const float* divisor, int size) noexcept;
		static void squareRoot(float* dst, int size) noexcept;
		static void addMultiply(float* dst, const float* a, const float* b, int size) noexcept;
		static void addMultiplyScalar(float* dst, const float* a, float b, int size) noexcept;
		static void ramp(float* dst, float start, float step, int size) noexcept;
		static void threshold(float* dst, float floor, int size) noexcept;
		static void maximum(float* dst, const float* other, int size) noexcept;
		static float energy(const float* x, int size) noexcept;
		static float dot(const float* x, const float* y, int size) noexcept;
	};

	template <VectorOpBackend B> struct Arithmetic
	{
		template <bool Conjugate>
		static void multiply(float* x, float* y, const float* a, const float* b, int size) noexcept;
		static void normalise(float* x, float* y, int size) noexcept;
		static void magnitudeSquared(float* dst, const float* x, const float* y, int size) noexcept;
	};

	template <VectorOpBackend B> struct Kernels;

	template <> struct Kernels<VectorOpBackend::Scalar>
	{
		static void complexToMagPhase(float* real, float* imag, int size) noexcept;
		static void magPhaseToComplex(float* magnitude, float* phase, int size) noexcept;
	};

	template <> struct Kernels<VectorOpBackend::XSIMD>
	{
		static void complexToMagPhase(float* real, float* imag, int size) noexcept;
		static void magPhaseToComplex(float* magnitude, float* phase, int size) noexcept;
	};

	template <> struct Kernels<VectorOpBackend::VendorLibrary>
	{
		static void complexToMagPhase(float* real, float* imag, int size) noexcept;
		static void magPhaseToComplex(float* magnitude, float* phase, int size) noexcept;
	};
}

/** Native vector operations shared by hmath and FFT processing.

	Production callers omit the backend. Tests and benchmarks can request a specific
	implementation after checking isAvailable(). Explicit choices never fall back.
	Backend-specific headers and algorithms stay in the implementation file.
*/
struct VectorMath
{
	using Backend = VectorOpBackend;
	enum class Operation
	{
		ComplexToMagPhase, MagPhaseToComplex, ComplexMultiply, ComplexMultiplyConjugate,
		ComplexNormalise, ComplexMagnitudeSquared, Atan2, Hypot, SinCos, WrapPhase,
		Divide, SquareRoot, AddMultiply, AddMultiplyScalar, Energy, Dot, Ramp, Threshold, Maximum
	};

	/** Kernel support across all builds. Both IPP and Accelerate implement the vendor set. */
	template <Operation O, Backend B> static constexpr bool isImplemented() noexcept
	{
		if constexpr (B == Backend::VendorLibrary)
			return O != Operation::WrapPhase;
		if constexpr (B == Backend::Juce)
			return O == Operation::AddMultiply || O == Operation::AddMultiplyScalar
				|| O == Operation::Threshold || O == Operation::Maximum;
		return B == Backend::XSIMD || B == Backend::Scalar;
	}

	/** True if this build provides the requested operation and backend. */
	template <Operation O, Backend B> static constexpr bool isAvailable() noexcept
	{
		if constexpr (B == Backend::Best) return true;
#if !HISE_VECTOR_MATH_ACCELERATE && !HISE_VECTOR_MATH_IPP
		if constexpr (B == Backend::VendorLibrary) return false;
#elif HISE_VECTOR_MATH_ACCELERATE && (!defined(JUCE_USE_VDSP_FRAMEWORK) || JUCE_USE_VDSP_FRAMEWORK)
		// Avoid duplicate implementations where JUCE already calls vDSP_vmax, vDSP_vma or vDSP_vsma.
		if constexpr (B == Backend::Juce && O == Operation::Maximum) return false;
		if constexpr (B == Backend::VendorLibrary && (O == Operation::AddMultiply || O == Operation::AddMultiplyScalar))
			return false;
#endif
		return isImplemented<O, B>();
	}

	/** Returns the concrete implementation selected at compile time. */
	template <Operation O, Backend B = Backend::Best> static constexpr Backend resolveBackend() noexcept
	{
		constexpr auto selected = B == Backend::Best ? preferredBackend<O>() : B;
		static_assert(isAvailable<O, selected>(), "Requested vector backend is unavailable for this operation");
		return selected;
	}

	/** Replaces two non-overlapping planes with linear magnitude and phase in radians.
		A zero magnitude produces zero phase. Both planes contain size floats.
	*/
	template <Backend B = Backend::Best>
	static void complexToMagPhase(float* real, float* imag, int size) noexcept
	{
		using Impl = vector_math_detail::Kernels<resolveBackend<Operation::ComplexToMagPhase, B>()>;
		Impl::complexToMagPhase(real, imag, size);
	}

	/** Replaces linear magnitude and phase (radians) with real and imaginary parts.
		Both planes contain size floats and must not overlap.
	*/
	template <Backend B = Backend::Best>
	static void magPhaseToComplex(float* magnitude, float* phase, int size) noexcept
	{
		using Impl = vector_math_detail::Kernels<resolveBackend<Operation::MagPhaseToComplex, B>()>;
		Impl::magPhaseToComplex(magnitude, phase, size);
	}

	/** Replaces x + iy with (x + iy) * (a + ib). Planes must be disjoint, except that
		the second complex operand may be identical to the first.
	*/
	template <Backend B = Backend::Best>
	static void complexMultiply(float* x, float* y, const float* a, const float* b, int size) noexcept
	{
		using Impl = vector_math_detail::Arithmetic<resolveBackend<Operation::ComplexMultiply, B>()>;
		Impl::template multiply<false>(x, y, a, b, size);
	}

	/** As complexMultiply, conjugating the second operand: (x + iy) * (a - ib). */
	template <Backend B = Backend::Best>
	static void complexMultiplyConjugate(float* x, float* y, const float* a, const float* b, int size) noexcept
	{
		using Impl = vector_math_detail::Arithmetic<resolveBackend<Operation::ComplexMultiplyConjugate, B>()>;
		Impl::template multiply<true>(x, y, a, b, size);
	}

	/** Scales each nonzero complex bin to unit magnitude. Zero bins stay zero. */
	template <Backend B = Backend::Best>
	static void complexNormalise(float* x, float* y, int size) noexcept
	{
		using Impl = vector_math_detail::Arithmetic<resolveBackend<Operation::ComplexNormalise, B>()>;
		Impl::normalise(x, y, size);
	}

	/** Writes x*x + y*y to a separate destination, preserving both input planes. */
	template <Backend B = Backend::Best>
	static void complexMagnitudeSquared(float* dst, const float* x, const float* y, int size) noexcept
	{
		using Impl = vector_math_detail::Arithmetic<resolveBackend<Operation::ComplexMagnitudeSquared, B>()>;
		Impl::magnitudeSquared(dst, x, y, size);
	}

	/** Replaces y with atan2(y, x) in radians. A zero vector has angle zero. */
	template <Backend B = Backend::Best>
	static void atan2(float* y, const float* x, int size) noexcept
	{
		vector_math_detail::RealKernels<resolveBackend<Operation::Atan2, B>()>::atan2(y, x, size);
	}

	/** Replaces x with the Euclidean length of each (x, y) pair. */
	template <Backend B = Backend::Best>
	static void hypot(float* x, const float* y, int size) noexcept
	{
		vector_math_detail::RealKernels<resolveBackend<Operation::Hypot, B>()>::hypot(x, y, size);
	}

	/** Writes sine and cosine of angles in radians. All three planes must be disjoint. */
	template <Backend B = Backend::Best>
	static void sincos(float* sine, float* cosine, const float* angle, int size) noexcept
	{
		vector_math_detail::RealKernels<resolveBackend<Operation::SinCos, B>()>::sincos(sine, cosine, angle, size);
	}

	/** Wraps radians into [-pi, pi), using the single precision value of pi. */
	template <Backend B = Backend::Best>
	static void wrapPhase(float* phase, int size) noexcept
	{
		vector_math_detail::RealKernels<resolveBackend<Operation::WrapPhase, B>()>::wrapPhase(phase, size);
	}

	/** Divides each destination sample by the corresponding nonzero divisor. */
	template <Backend B = Backend::Best>
	static void divide(float* dst, const float* divisor, int size) noexcept
	{
		vector_math_detail::RealKernels<resolveBackend<Operation::Divide, B>()>::divide(dst, divisor, size);
	}

	/** Replaces nonnegative samples with their square roots. */
	template <Backend B = Backend::Best>
	static void squareRoot(float* dst, int size) noexcept
	{
		vector_math_detail::RealKernels<resolveBackend<Operation::SquareRoot, B>()>::squareRoot(dst, size);
	}

	/** Accumulates a * b in dst, without a temporary product block. */
	template <Backend B = Backend::Best>
	static void addMultiply(float* dst, const float* a, const float* b, int size) noexcept
	{
		vector_math_detail::RealKernels<resolveBackend<Operation::AddMultiply, B>()>::addMultiply(dst, a, b, size);
	}

	/** Accumulates the source scaled by a constant in dst. */
	template <Backend B = Backend::Best>
	static void addMultiplyScalar(float* dst, const float* a, float b, int size) noexcept
	{
		using Impl = vector_math_detail::RealKernels<resolveBackend<Operation::AddMultiplyScalar, B>()>;
		Impl::addMultiplyScalar(dst, a, b, size);
	}

	/** Fills dst with start + i * step, starting at index zero. */
	template <Backend B = Backend::Best>
	static void ramp(float* dst, float start, float step, int size) noexcept
	{
		vector_math_detail::RealKernels<resolveBackend<Operation::Ramp, B>()>::ramp(dst, start, step, size);
	}

	/** Clamps each value in dst to a lower bound. */
	template <Backend B = Backend::Best>
	static void threshold(float* dst, float floor, int size) noexcept
	{
		vector_math_detail::RealKernels<resolveBackend<Operation::Threshold, B>()>::threshold(dst, floor, size);
	}

	/** Keeps the greater value at each index of two equal-length planes in dst. */
	template <Backend B = Backend::Best>
	static void maximum(float* dst, const float* other, int size) noexcept
	{
		vector_math_detail::RealKernels<resolveBackend<Operation::Maximum, B>()>::maximum(dst, other, size);
	}

	/** Returns the unnormalised sum of squares, or zero for an empty plane. */
	template <Backend B = Backend::Best>
	static float energy(const float* x, int size) noexcept
	{
		return vector_math_detail::RealKernels<resolveBackend<Operation::Energy, B>()>::energy(x, size);
	}

	/** Returns the sum of pairwise products, or zero for empty planes. */
	template <Backend B = Backend::Best>
	static float dot(const float* x, const float* y, int size) noexcept
	{
		return vector_math_detail::RealKernels<resolveBackend<Operation::Dot, B>()>::dot(x, y, size);
	}

private:
	template <Operation O> static constexpr Backend preferredBackend() noexcept
	{
#if JUCE_MAC && JUCE_ARM
		// M1 Release: favour typical FFT sizes over a runtime crossover for tiny blocks.
		if constexpr (O == Operation::ComplexToMagPhase || O == Operation::ComplexMultiply
		              || O == Operation::ComplexMultiplyConjugate || O == Operation::ComplexNormalise
		              || O == Operation::Hypot || O == Operation::WrapPhase || O == Operation::Dot)
			return Backend::XSIMD;
		if constexpr (O == Operation::MagPhaseToComplex || O == Operation::Atan2
		              || O == Operation::SinCos || O == Operation::Energy)
			return Backend::VendorLibrary;
		if constexpr (O == Operation::AddMultiply || O == Operation::AddMultiplyScalar)
			return Backend::Juce;
		// Scalar won squared magnitude, division and square root.
#elif JUCE_WINDOWS && JUCE_INTEL && JUCE_64BIT
		// i9-9900K Release: use the measured non-IPP candidates when IPP is absent.
		if constexpr (O == Operation::ComplexToMagPhase || O == Operation::MagPhaseToComplex
		              || O == Operation::ComplexMagnitudeSquared || O == Operation::Atan2
		              || O == Operation::SinCos || O == Operation::Energy || O == Operation::Dot
		              || O == Operation::Ramp)
			return isAvailable<O, Backend::VendorLibrary>() ? Backend::VendorLibrary : Backend::XSIMD;
		if constexpr (O == Operation::AddMultiply || O == Operation::AddMultiplyScalar
		              || O == Operation::Threshold || O == Operation::Maximum)
			return isAvailable<O, Backend::VendorLibrary>() ? Backend::VendorLibrary : Backend::Scalar;
		if constexpr (O == Operation::ComplexMultiply || O == Operation::ComplexMultiplyConjugate
		              || O == Operation::ComplexNormalise || O == Operation::Hypot || O == Operation::WrapPhase)
			return Backend::XSIMD;
		// Scalar and XSIMD tied for division and square root at typical FFT sizes.
#endif
		return Backend::Scalar;
	}
};
}
