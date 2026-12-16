#include "../hi_neural/RTNeural/modules/xsimd/xsimd.hpp"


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

using FloatBatch = xsimd::batch<float>;

static inline FloatBatch batchAngle(FloatBatch y, FloatBatch x) noexcept
{
	// xsimd 10 computes both y/x and its reciprocal. Handle the axes explicitly.
	const FloatBatch zero(0.0f), one(1.0f), pi(juce::MathConstants<float>::pi);
	auto angle = xsimd::atan2(xsimd::select(y == zero, one, y), xsimd::select(x == zero, one, x));
	angle = xsimd::select(x == zero, xsimd::copysign(pi * FloatBatch(0.5f), y), angle);
	return xsimd::select(y == zero, xsimd::select(x < zero, xsimd::copysign(pi, y), zero), angle);
}

static inline bool needsScaledNorm(FloatBatch peak) noexcept
{
	return xsimd::any((peak > FloatBatch(1.0e18f)) | ((peak != FloatBatch(0.0f)) & (peak < FloatBatch(1.0e-18f))));
}

void Kernels<VectorOpBackend::XSIMD>::complexToMagPhase(float* real, float* imag, int size) noexcept
{
	using Batch = xsimd::batch<float>;
	constexpr int width = (int)Batch::size;
	int i = 0;
	for (; i <= size - width; i += width)
	{
		const auto x = Batch::load_unaligned(real + i);
		const auto y = Batch::load_unaligned(imag + i);
		// The bundled xsimd hypot squares its arguments without scaling.
		const auto peak = xsimd::max(xsimd::abs(x), xsimd::abs(y));
		if (needsScaledNorm(peak))
		{
			Kernels<VectorOpBackend::Scalar>::complexToMagPhase(real + i, imag + i, width);
			continue;
		}

		const auto angle = batchAngle(y, x);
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

using Backend = VectorOpBackend;

template <Backend B> template <bool Conjugate>
void Arithmetic<B>::multiply(float* x, float* y, const float* a, const float* b, int size) noexcept
{
	int i = 0;
	if constexpr (B == Backend::XSIMD)
	{
		using Batch = xsimd::batch<float>;
		constexpr int width = (int)Batch::size;
		for (; i <= size - width; i += width)
		{
			const auto xr = Batch::load_unaligned(x + i), yi = Batch::load_unaligned(y + i);
			const auto ar = Batch::load_unaligned(a + i), bi = Batch::load_unaligned(b + i);
			const auto im = Conjugate ? -bi : bi;
			(xr * ar - yi * im).store_unaligned(x + i);
			(yi * ar + xr * im).store_unaligned(y + i);
		}
	}
#if HISE_VECTOR_MATH_ACCELERATE || HISE_VECTOR_MATH_IPP
	if constexpr (B == Backend::VendorLibrary)
	{
		alignas(64) float real[kTileSize], imag[kTileSize];
		while (i < size)
		{
			const int n = juce::jmin(size - i, kTileSize);
#if HISE_VECTOR_MATH_ACCELERATE
			// vDSP conjugates its first input. The split descriptor lacks const plane pointers.
			DSPSplitComplex rhs { const_cast<float*>(a + i), const_cast<float*>(b + i) };
			DSPSplitComplex lhs { x + i, y + i }, result { real, imag };
			vDSP_zvmul(&rhs, 1, &lhs, 1, &result, 1, n, Conjugate ? -1 : 1);
			juce::FloatVectorOperations::copy(x + i, real, n);
			juce::FloatVectorOperations::copy(y + i, imag, n);
#else
			// IPP's complex multiply expects interleaved data. Form the four products
			// before modifying either input so self-products also work.
			alignas(64) float yy[kTileSize], xy[kTileSize];
			ippsMul_32f(x + i, a + i, real, n);
			ippsMul_32f(y + i, a + i, imag, n);
			ippsMul_32f(y + i, b + i, yy, n);
			ippsMul_32f(x + i, b + i, xy, n);
			if constexpr (Conjugate)
			{
				ippsAdd_32f(yy, real, x + i, n);
				ippsSub_32f(xy, imag, y + i, n); // IPP subtracts src1 from src2.
			}
			else
			{
				ippsSub_32f(yy, real, x + i, n);
				ippsAdd_32f(xy, imag, y + i, n);
			}
#endif
			i += n;
		}
	}
#endif
	for (; i < size; ++i)
	{
		const float xr = x[i], yi = y[i], ar = a[i], bi = Conjugate ? -b[i] : b[i];
		x[i] = xr * ar - yi * bi;
		y[i] = yi * ar + xr * bi;
	}
}

// Double precision keeps the squared norm of any finite float representable.
static void normaliseBin(float& x, float& y) noexcept
{
	const double power = (double)x * x + (double)y * y;
	if (power == 0.0)
		return;
	const double gain = 1.0 / std::sqrt(power);
	x = (float)(x * gain);
	y = (float)(y * gain);
}

template <Backend B>
void Arithmetic<B>::normalise(float* x, float* y, int size) noexcept
{
	int i = 0;
	if constexpr (B == Backend::XSIMD)
	{
		using Batch = xsimd::batch<float>;
		constexpr int width = (int)Batch::size;
		const Batch zero(0.0f), one(1.0f);
		for (; i <= size - width; i += width)
		{
			const auto xr = Batch::load_unaligned(x + i), yi = Batch::load_unaligned(y + i);
			const auto peak = xsimd::max(xsimd::abs(xr), xsimd::abs(yi));
			if (needsScaledNorm(peak))
			{
				for (int j = i; j < i + width; ++j)
					normaliseBin(x[j], y[j]);
				continue;
			}
			const auto gain = one / xsimd::select(peak == zero, one, xsimd::hypot(xr, yi));
			(xr * gain).store_unaligned(x + i);
			(yi * gain).store_unaligned(y + i);
		}
	}
#if HISE_VECTOR_MATH_ACCELERATE || HISE_VECTOR_MATH_IPP
	if constexpr (B == Backend::VendorLibrary)
	{
		alignas(64) float length[kTileSize];
		while (i < size)
		{
			const int n = juce::jmin(size - i, kTileSize);
			for (int j = i; j < i + n; ++j)
			{
				const auto peak = juce::jmax(std::abs(x[j]), std::abs(y[j]));
				if (peak > 1.0e18f || (peak != 0.0f && peak < 1.0e-18f))
					normaliseBin(x[j], y[j]);
			}
#if HISE_VECTOR_MATH_ACCELERATE
			DSPSplitComplex z { x + i, y + i };
			vDSP_zvabs(&z, 1, length, 1, n);
#else
			ippsMagnitude_32f(x + i, y + i, length, n);
#endif
			for (int j = 0; j < n; ++j)
				if (length[j] == 0.0f)
					length[j] = 1.0f;
#if HISE_VECTOR_MATH_ACCELERATE
			vDSP_vdiv(length, 1, x + i, 1, x + i, 1, n);
			vDSP_vdiv(length, 1, y + i, 1, y + i, 1, n);
#else
			ippsDiv_32f_I(length, x + i, n);
			ippsDiv_32f_I(length, y + i, n);
#endif
			i += n;
		}
	}
#endif
	for (; i < size; ++i)
		normaliseBin(x[i], y[i]);
}

template <Backend B>
void Arithmetic<B>::magnitudeSquared(float* dst, const float* x, const float* y, int size) noexcept
{
	int i = 0;
	if constexpr (B == Backend::XSIMD)
	{
		using Batch = xsimd::batch<float>;
		constexpr int width = (int)Batch::size;
		for (; i <= size - width; i += width)
		{
			const auto xr = Batch::load_unaligned(x + i), yi = Batch::load_unaligned(y + i);
			(xr * xr + yi * yi).store_unaligned(dst + i);
		}
	}
#if HISE_VECTOR_MATH_ACCELERATE || HISE_VECTOR_MATH_IPP
	if constexpr (B == Backend::VendorLibrary)
	{
		if (size <= 0)
			return;
#if HISE_VECTOR_MATH_ACCELERATE
		DSPSplitComplex z { const_cast<float*>(x), const_cast<float*>(y) };
		vDSP_zvmags(&z, 1, dst, 1, size);
#else
		ippsPowerSpectr_32f(x, y, dst, size);
#endif
		return;
	}
#endif
	for (; i < size; ++i)
		dst[i] = x[i] * x[i] + y[i] * y[i];
}

#define HISE_INSTANTIATE_ARITHMETIC(B) \
	template struct Arithmetic<Backend::B>; \
	template void Arithmetic<Backend::B>::multiply<false>(float*, float*, const float*, const float*, int) noexcept; \
	template void Arithmetic<Backend::B>::multiply<true>(float*, float*, const float*, const float*, int) noexcept;

HISE_INSTANTIATE_ARITHMETIC(Scalar)
HISE_INSTANTIATE_ARITHMETIC(XSIMD)
#if HISE_VECTOR_MATH_ACCELERATE || HISE_VECTOR_MATH_IPP
HISE_INSTANTIATE_ARITHMETIC(VendorLibrary)
#endif
#undef HISE_INSTANTIATE_ARITHMETIC

static constexpr int kBatchWidth = (int)FloatBatch::size;

template <Backend B>
void RealKernels<B>::atan2(float* y, const float* x, int size) noexcept
{
	int i = 0;
	if constexpr (B == Backend::XSIMD)
	{
		for (; i <= size - kBatchWidth; i += kBatchWidth)
			batchAngle(FloatBatch::load_unaligned(y + i), FloatBatch::load_unaligned(x + i)).store_unaligned(y + i);
	}
#if HISE_VECTOR_MATH_ACCELERATE || HISE_VECTOR_MATH_IPP
	if constexpr (B == Backend::VendorLibrary)
	{
		alignas(64) float angle[kTileSize];
		while (i < size)
		{
			const int n = juce::jmin(size - i, kTileSize);
#if HISE_VECTOR_MATH_ACCELERATE
			vvatan2f(angle, y + i, x + i, &n);
#else
			ippsPhase_32f(x + i, y + i, angle, n);
#endif
			for (int j = 0; j < n; ++j)
				y[i + j] = x[i + j] == 0.0f && y[i + j] == 0.0f ? 0.0f : angle[j];
			i += n;
		}
	}
#endif
	for (; i < size; ++i)
		y[i] = x[i] == 0.0f && y[i] == 0.0f ? 0.0f : std::atan2(y[i], x[i]);
}

template <Backend B>
void RealKernels<B>::hypot(float* x, const float* y, int size) noexcept
{
	int i = 0;
	if constexpr (B == Backend::XSIMD)
	{
		for (; i <= size - kBatchWidth; i += kBatchWidth)
		{
			const auto a = FloatBatch::load_unaligned(x + i), b = FloatBatch::load_unaligned(y + i);
			if (needsScaledNorm(xsimd::max(xsimd::abs(a), xsimd::abs(b))))
				RealKernels<Backend::Scalar>::hypot(x + i, y + i, kBatchWidth);
			else
				xsimd::hypot(a, b).store_unaligned(x + i);
		}
	}
#if HISE_VECTOR_MATH_ACCELERATE || HISE_VECTOR_MATH_IPP
	if constexpr (B == Backend::VendorLibrary)
	{
		alignas(64) float length[kTileSize];
		while (i < size)
		{
			const int n = juce::jmin(size - i, kTileSize);
#if HISE_VECTOR_MATH_ACCELERATE
			DSPSplitComplex z { x + i, const_cast<float*>(y + i) };
			vDSP_zvabs(&z, 1, length, 1, n);
#else
			ippsMagnitude_32f(x + i, y + i, length, n);
#endif
			for (int j = 0; j < n; ++j)
			{
				const auto peak = juce::jmax(std::abs(x[i + j]), std::abs(y[i + j]));
				x[i + j] = peak > 1.0e18f || (peak != 0.0f && peak < 1.0e-18f)
					? std::hypot(x[i + j], y[i + j]) : length[j];
			}
			i += n;
		}
	}
#endif
	for (; i < size; ++i)
		x[i] = std::hypot(x[i], y[i]);
}

template <Backend B>
void RealKernels<B>::sincos(float* sine, float* cosine, const float* angle, int size) noexcept
{
	if (size <= 0)
		return;
	int i = 0;
	if constexpr (B == Backend::XSIMD)
	{
		for (; i <= size - kBatchWidth; i += kBatchWidth)
		{
			const auto pair = xsimd::sincos(FloatBatch::load_unaligned(angle + i));
			pair.first.store_unaligned(sine + i);
			pair.second.store_unaligned(cosine + i);
		}
	}
#if HISE_VECTOR_MATH_ACCELERATE || HISE_VECTOR_MATH_IPP
	if constexpr (B == Backend::VendorLibrary)
	{
#if HISE_VECTOR_MATH_ACCELERATE
		vvsincosf(sine, cosine, angle, &size);
#else
		ippsSinCos_32f_A24(angle, sine, cosine, size);
#endif
		return;
	}
#endif
	for (; i < size; ++i)
	{
		sine[i] = std::sin(angle[i]);
		cosine[i] = std::cos(angle[i]);
	}
}

template <Backend B>
void RealKernels<B>::wrapPhase(float* phase, int size) noexcept
{
	constexpr float pi = juce::MathConstants<float>::pi, period = 2.0f * pi;
	int i = 0;
	if constexpr (B == Backend::XSIMD)
	{
		const FloatBatch half(pi), full(period), zero(0.0f);
		for (; i <= size - kBatchWidth; i += kBatchWidth)
		{
			const auto p = FloatBatch::load_unaligned(phase + i);
			if (xsimd::any(xsimd::abs(p) > FloatBatch(8192.0f)))
			{
				RealKernels<Backend::Scalar>::wrapPhase(phase + i, kBatchWidth);
				continue;
			}
			// Split the float period so both products are exact for the bounded turn count.
			const auto turns = xsimd::nearbyint(p / full);
			constexpr float high = 6.28125f;
			auto r = (p - turns * FloatBatch(high)) - turns * FloatBatch(period - high);
			r = r - xsimd::select(r >= half, full, zero);
			(r + xsimd::select(r < -half, full, zero)).store_unaligned(phase + i);
		}
	}
	for (; i < size; ++i)
	{
		const auto r = std::remainder(phase[i], period);
		phase[i] = r >= pi ? r - period : r;
	}
}

template <Backend B>
void RealKernels<B>::divide(float* dst, const float* divisor, int size) noexcept
{
	if (size <= 0)
		return;
	int i = 0;
	if constexpr (B == Backend::XSIMD)
	{
		for (; i <= size - kBatchWidth; i += kBatchWidth)
		{
			const auto d = FloatBatch::load_unaligned(dst + i);
			(d / FloatBatch::load_unaligned(divisor + i)).store_unaligned(dst + i);
		}
	}
#if HISE_VECTOR_MATH_ACCELERATE || HISE_VECTOR_MATH_IPP
	if constexpr (B == Backend::VendorLibrary)
	{
#if HISE_VECTOR_MATH_ACCELERATE
		vDSP_vdiv(divisor, 1, dst, 1, dst, 1, size);
#else
		ippsDiv_32f_I(divisor, dst, size);
#endif
		return;
	}
#endif
	for (; i < size; ++i)
		dst[i] /= divisor[i];
}

template <Backend B>
void RealKernels<B>::squareRoot(float* dst, int size) noexcept
{
	if (size <= 0)
		return;
	int i = 0;
	if constexpr (B == Backend::XSIMD)
	{
		for (; i <= size - kBatchWidth; i += kBatchWidth)
			xsimd::sqrt(FloatBatch::load_unaligned(dst + i)).store_unaligned(dst + i);
	}
#if HISE_VECTOR_MATH_ACCELERATE || HISE_VECTOR_MATH_IPP
	if constexpr (B == Backend::VendorLibrary)
	{
#if HISE_VECTOR_MATH_ACCELERATE
		vvsqrtf(dst, dst, &size);
#else
		ippsSqrt_32f_I(dst, size);
#endif
		return;
	}
#endif
	for (; i < size; ++i)
		dst[i] = std::sqrt(dst[i]);
}

template <Backend B>
void RealKernels<B>::addMultiply(float* dst, const float* a, const float* b, int size) noexcept
{
	if (size <= 0)
		return;
	int i = 0;
	if constexpr (B == Backend::Juce)
		return juce::FloatVectorOperations::addWithMultiply(dst, a, b, size);
	if constexpr (B == Backend::XSIMD)
	{
		for (; i <= size - kBatchWidth; i += kBatchWidth)
		{
			const auto product = FloatBatch::load_unaligned(a + i) * FloatBatch::load_unaligned(b + i);
			(FloatBatch::load_unaligned(dst + i) + product).store_unaligned(dst + i);
		}
	}
#if HISE_VECTOR_MATH_ACCELERATE || HISE_VECTOR_MATH_IPP
	if constexpr (B == Backend::VendorLibrary)
	{
#if HISE_VECTOR_MATH_ACCELERATE
		vDSP_vma(a, 1, b, 1, dst, 1, dst, 1, size);
#else
		ippsAddProduct_32f(a, b, dst, size);
#endif
		return;
	}
#endif
	for (; i < size; ++i)
		dst[i] += a[i] * b[i];
}

template <Backend B>
void RealKernels<B>::addMultiplyScalar(float* dst, const float* a, float b, int size) noexcept
{
	if (size <= 0)
		return;
	int i = 0;
	if constexpr (B == Backend::Juce)
		return juce::FloatVectorOperations::addWithMultiply(dst, a, b, size);
	if constexpr (B == Backend::XSIMD)
	{
		const FloatBatch scale(b);
		for (; i <= size - kBatchWidth; i += kBatchWidth)
		{
			const auto product = FloatBatch::load_unaligned(a + i) * scale;
			(FloatBatch::load_unaligned(dst + i) + product).store_unaligned(dst + i);
		}
	}
#if HISE_VECTOR_MATH_ACCELERATE || HISE_VECTOR_MATH_IPP
	if constexpr (B == Backend::VendorLibrary)
	{
#if HISE_VECTOR_MATH_ACCELERATE
		vDSP_vsma(a, 1, &b, dst, 1, dst, 1, size);
#else
		ippsAddProductC_32f(a, b, dst, size);
#endif
		return;
	}
#endif
	for (; i < size; ++i)
		dst[i] += a[i] * b;
}

template <Backend B>
void RealKernels<B>::ramp(float* dst, float start, float step, int size) noexcept
{
	if (size <= 0)
		return;

#if HISE_VECTOR_MATH_ACCELERATE || HISE_VECTOR_MATH_IPP
	if constexpr (B == Backend::VendorLibrary)
	{
#if HISE_VECTOR_MATH_ACCELERATE
		vDSP_vramp(&start, &step, dst, 1, size);
#else
		ippsVectorSlope_32f(dst, size, start, step);
#endif
		return;
	}
#endif
	int i = 0;

	if constexpr (B == Backend::XSIMD)
	{
		// Use absolute indices rather than accumulating a rounded step across batches.
		float indices[kBatchWidth];
		for (int j = 0; j < kBatchWidth; ++j)
			indices[j] = (float)j;

		const auto lanes = FloatBatch::load_unaligned(indices);
		for (; i <= size - kBatchWidth; i += kBatchWidth)
		{
			const auto index = FloatBatch((float)i) + lanes;
			(FloatBatch(start) + index * FloatBatch(step)).store_unaligned(dst + i);
		}
	}

	for (; i < size; ++i)
		dst[i] = start + (float)i * step;
}

template <Backend B>
void RealKernels<B>::threshold(float* dst, float floor, int size) noexcept
{
	if (size <= 0)
		return;

	if constexpr (B == Backend::Juce)
		return juce::FloatVectorOperations::max(dst, dst, floor, size);

#if HISE_VECTOR_MATH_ACCELERATE || HISE_VECTOR_MATH_IPP
	if constexpr (B == Backend::VendorLibrary)
	{
#if HISE_VECTOR_MATH_ACCELERATE
		vDSP_vthr(dst, 1, &floor, dst, 1, size);
#else
		ippsThreshold_LT_32f_I(dst, size, floor);
#endif
		return;
	}
#endif
	int i = 0;

	if constexpr (B == Backend::XSIMD)
	{
		const FloatBatch bound(floor);
		for (; i <= size - kBatchWidth; i += kBatchWidth)
			xsimd::max(FloatBatch::load_unaligned(dst + i), bound).store_unaligned(dst + i);
	}

	for (; i < size; ++i)
		dst[i] = juce::jmax(dst[i], floor);
}

template <Backend B>
void RealKernels<B>::maximum(float* dst, const float* other, int size) noexcept
{
	if (size <= 0 || dst == other)
		return;

	if constexpr (B == Backend::Juce)
		return juce::FloatVectorOperations::max(dst, dst, other, size);

#if HISE_VECTOR_MATH_ACCELERATE || HISE_VECTOR_MATH_IPP
	if constexpr (B == Backend::VendorLibrary)
	{
#if HISE_VECTOR_MATH_ACCELERATE
		vDSP_vmax(dst, 1, other, 1, dst, 1, size);
#else
		ippsMaxEvery_32f_I(other, dst, size);
#endif
		return;
	}
#endif
	int i = 0;

	if constexpr (B == Backend::XSIMD)
	{
		for (; i <= size - kBatchWidth; i += kBatchWidth)
		{
			const auto a = FloatBatch::load_unaligned(dst + i);
			xsimd::max(a, FloatBatch::load_unaligned(other + i)).store_unaligned(dst + i);
		}
	}

	for (; i < size; ++i)
		dst[i] = juce::jmax(dst[i], other[i]);
}

template <Backend B>
static inline float sumProducts(const float* x, const float* y, int size) noexcept
{
	double sum = 0.0;
	int i = 0;
	if constexpr (B == Backend::XSIMD)
	{
		// Bound the length of each float accumulation chain, then combine partial
		// sums in double. Separate accumulators also hide multiply-add latency.
		constexpr int step = 2 * kBatchWidth;
		while (i <= size - step)
		{
			const int end = i + juce::jmin(256, size - i);
			FloatBatch even(0.0f), odd(0.0f);
			for (; i <= end - step; i += step)
			{
				even += FloatBatch::load_unaligned(x + i) * FloatBatch::load_unaligned(y + i);
				odd += FloatBatch::load_unaligned(x + i + kBatchWidth) * FloatBatch::load_unaligned(y + i + kBatchWidth);
			}
			sum += xsimd::reduce_add(even + odd);
		}
	}
	for (; i < size; ++i)
		sum += (double)x[i] * y[i];
	return (float)sum;
}

template <Backend B>
float RealKernels<B>::energy(const float* x, int size) noexcept
{
	if (size <= 0)
		return 0.0f;
#if HISE_VECTOR_MATH_ACCELERATE || HISE_VECTOR_MATH_IPP
	if constexpr (B == Backend::VendorLibrary)
	{
		float sum = 0.0f;
#if HISE_VECTOR_MATH_ACCELERATE
		vDSP_svesq(x, 1, &sum, size);
#else
		ippsDotProd_32f(x, x, size, &sum);
#endif
		return sum;
	}
#endif
	return sumProducts<B>(x, x, size);
}

template <Backend B>
float RealKernels<B>::dot(const float* x, const float* y, int size) noexcept
{
	if (size <= 0)
		return 0.0f;
#if HISE_VECTOR_MATH_ACCELERATE || HISE_VECTOR_MATH_IPP
	if constexpr (B == Backend::VendorLibrary)
	{
		float sum = 0.0f;
#if HISE_VECTOR_MATH_ACCELERATE
		vDSP_dotpr(x, 1, y, 1, &sum, size);
#else
		ippsDotProd_32f(x, y, size, &sum);
#endif
		return sum;
	}
#endif
	return sumProducts<B>(x, y, size);
}

template void RealKernels<Backend::Juce>::addMultiply(float*, const float*, const float*, int) noexcept;
template void RealKernels<Backend::Juce>::addMultiplyScalar(float*, const float*, float, int) noexcept;
template void RealKernels<Backend::Juce>::threshold(float*, float, int) noexcept;
template void RealKernels<Backend::Juce>::maximum(float*, const float*, int) noexcept;
template struct RealKernels<Backend::Scalar>;
template struct RealKernels<Backend::XSIMD>;
#if HISE_VECTOR_MATH_ACCELERATE || HISE_VECTOR_MATH_IPP
template struct RealKernels<Backend::VendorLibrary>;
#endif
}}
