#include "../hi_neural/RTNeural/modules/xsimd/xsimd.hpp"

#if HISE_VECTOR_MATH_IPP
#include <ipps.h>
#endif

namespace hise { namespace vector_math_detail
{
void Kernels<VectorOpBackend::Scalar>::complexToMagPhase(float* real, float* imag, int size) noexcept
{
	for (int i = 0; i < size; ++i)
	{
		const float x = real[i], y = imag[i];
		real[i] = std::hypot(x, y);
		imag[i] = real[i] == 0.0f ? 0.0f : std::atan2(y, x);
	}
}

void Kernels<VectorOpBackend::Scalar>::magPhaseToComplex(float* magnitude, float* phase, int size) noexcept
{
	for (int i = 0; i < size; ++i)
	{
		const float r = magnitude[i], angle = phase[i];
		magnitude[i] = r * std::cos(angle);
		phase[i] = r * std::sin(angle);
	}
}

void Kernels<VectorOpBackend::XSIMD>::complexToMagPhase(float* real, float* imag, int size) noexcept
{
	using Batch = xsimd::batch<float>;
	constexpr int width = (int)Batch::size;
	const Batch zero(0.0f), one(1.0f);
	int i = 0;
	for (; i <= size - width; i += width)
	{
		const auto x = Batch::load_unaligned(real + i);
		const auto y = Batch::load_unaligned(imag + i);
		// The bundled xsimd hypot squares its arguments without scaling.
		const auto peak = xsimd::max(xsimd::abs(x), xsimd::abs(y));
		if (xsimd::any((peak > Batch(1.0e18f)) | ((peak != zero) & (peak < Batch(1.0e-18f)))))
		{
			Kernels<VectorOpBackend::Scalar>::complexToMagPhase(real + i, imag + i, width);
			continue;
		}

		// xsimd 10 computes both y/x and its reciprocal. Handle the axes explicitly.
		auto angle = xsimd::atan2(xsimd::select(y == zero, one, y), xsimd::select(x == zero, one, x));
		const Batch pi(juce::MathConstants<float>::pi);
		angle = xsimd::select(x == zero, xsimd::copysign(pi * Batch(0.5f), y), angle);
		angle = xsimd::select(y == zero, xsimd::select(x < zero, xsimd::copysign(pi, y), zero), angle);
		xsimd::hypot(x, y).store_unaligned(real + i);
		angle.store_unaligned(imag + i);
	}
	if (i < size)
		Kernels<VectorOpBackend::Scalar>::complexToMagPhase(real + i, imag + i, size - i);
}

void Kernels<VectorOpBackend::XSIMD>::magPhaseToComplex(float* magnitude, float* phase, int size) noexcept
{
	using Batch = xsimd::batch<float>;
	constexpr int width = (int)Batch::size;
	int i = 0;
	for (; i <= size - width; i += width)
	{
		const auto r = Batch::load_unaligned(magnitude + i);
		const auto sc = xsimd::sincos(Batch::load_unaligned(phase + i));
		(r * sc.second).store_unaligned(magnitude + i);
		(r * sc.first).store_unaligned(phase + i);
	}
	if (i < size)
		Kernels<VectorOpBackend::Scalar>::magPhaseToComplex(magnitude + i, phase + i, size - i);
}

#if HISE_VECTOR_MATH_ACCELERATE || HISE_VECTOR_MATH_IPP
// The vendor routines require distinct input and output buffers. Bound scratch
// space to 2 KiB regardless of transform size and keep both input planes intact.
static constexpr int kTileSize = 256;

void Kernels<VectorOpBackend::VendorLibrary>::complexToMagPhase(float* real, float* imag, int size) noexcept
{
	alignas(64) float magnitude[kTileSize], phase[kTileSize];
	while (size > 0)
	{
		const int n = juce::jmin(size, kTileSize);
#if HISE_VECTOR_MATH_ACCELERATE
		DSPSplitComplex z { real, imag };
		vDSP_zvabs(&z, 1, magnitude, 1, n);
		vvatan2f(phase, imag, real, &n);
#else
		if (ippsCartToPolar_32f(real, imag, magnitude, phase, n) != ippStsNoErr)
		{
			jassertfalse;
			return;
		}
#endif
		for (int i = 0; i < n; ++i)
		{
			// Check the inputs: a vendor magnitude can already be NaN after overflow.
			const float peak = juce::jmax(std::abs(real[i]), std::abs(imag[i]));
			if (peak == 0.0f)
				magnitude[i] = phase[i] = 0.0f;
			else if (peak < 1.0e-18f || peak > 1.0e18f)
			{
				magnitude[i] = std::hypot(real[i], imag[i]);
				phase[i] = std::atan2(imag[i], real[i]);
			}
		}
		juce::FloatVectorOperations::copy(real, magnitude, n);
		juce::FloatVectorOperations::copy(imag, phase, n);
		real += n;
		imag += n;
		size -= n;
	}
}

void Kernels<VectorOpBackend::VendorLibrary>::magPhaseToComplex(float* magnitude, float* phase, int size) noexcept
{
	alignas(64) float real[kTileSize], imag[kTileSize];
	while (size > 0)
	{
		const int n = juce::jmin(size, kTileSize);
#if HISE_VECTOR_MATH_ACCELERATE
		vvsincosf(imag, real, phase, &n);
		vDSP_vmul(imag, 1, magnitude, 1, phase, 1, n);
		vDSP_vmul(real, 1, magnitude, 1, magnitude, 1, n);
#else
		if (ippsPolarToCart_32f(magnitude, phase, real, imag, n) != ippStsNoErr)
		{
			jassertfalse;
			return;
		}
		juce::FloatVectorOperations::copy(magnitude, real, n);
		juce::FloatVectorOperations::copy(phase, imag, n);
#endif
		magnitude += n;
		phase += n;
		size -= n;
	}
}
#endif
}}
