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
}}
