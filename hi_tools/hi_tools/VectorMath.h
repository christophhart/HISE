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
enum class VectorOpBackend { Best, VendorLibrary, XSIMD, Scalar };

namespace vector_math_detail
{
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
		ComplexNormalise, ComplexMagnitudeSquared
	};

	/** True if this build provides the requested operation and backend. */
	template <Operation O, Backend B> static constexpr bool isAvailable() noexcept
	{
		if constexpr (B == Backend::Best || B == Backend::Scalar)
			return true;

		if constexpr (O == Operation::ComplexToMagPhase || O == Operation::MagPhaseToComplex
		              || O == Operation::ComplexMultiply || O == Operation::ComplexMultiplyConjugate
		              || O == Operation::ComplexNormalise || O == Operation::ComplexMagnitudeSquared)
		{
			if constexpr (B == Backend::XSIMD)
				return true;
#if HISE_VECTOR_MATH_ACCELERATE || HISE_VECTOR_MATH_IPP
			if constexpr (B == Backend::VendorLibrary)
				return true;
#endif
		}
		return false;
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

private:
	template <Operation O> static constexpr Backend preferredBackend() noexcept
	{
#if JUCE_MAC && JUCE_ARM
		// M1 Release: XSIMD won forward at all measured sizes. Accelerate won
		// inverse at 129-8193 bins; keep one compile-time choice even at 17 bins.
		if constexpr (O == Operation::ComplexToMagPhase)
			return Backend::XSIMD;
		if constexpr (O == Operation::MagPhaseToComplex)
			return Backend::VendorLibrary;
#elif JUCE_WINDOWS && JUCE_INTEL && JUCE_64BIT
		// i9-9900K Release: IPP wins both directions at typical FFT sizes.
		if constexpr (O == Operation::ComplexToMagPhase || O == Operation::MagPhaseToComplex)
			return isAvailable<O, Backend::VendorLibrary>() ? Backend::VendorLibrary : Backend::XSIMD;
#endif
		return Backend::Scalar;
	}
};
}
