#pragma once

namespace hise
{
/** Best uses the platform's compile-time choice for the requested operation. */
enum class VectorOpBackend { Best, VendorLibrary, XSIMD, Scalar };

namespace vector_math_detail
{
	template <VectorOpBackend B> struct Kernels;

	template <> struct Kernels<VectorOpBackend::Scalar>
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
	enum class Operation { ComplexToMagPhase, MagPhaseToComplex };

	/** True if this build provides the requested operation and backend. */
	template <Operation O, Backend B> static constexpr bool isAvailable() noexcept
	{
		return B == Backend::Best || B == Backend::Scalar;
	}

	/** Returns the concrete implementation selected at compile time. */
	template <Operation O, Backend B = Backend::Best> static constexpr Backend resolveBackend() noexcept
	{
		// Keep the reference implementation until release profiling establishes
		// a faster, numerically equivalent choice for this operation and platform.
		constexpr auto selected = B == Backend::Best ? Backend::Scalar : B;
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
};
}
