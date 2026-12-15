// Mono effect. In the default format plane 0 is magnitude and plane 1 is phase.
struct SpectralGain
{
	SNEX_NODE(SpectralGain);
	template <int P> void setParameter(double value) {}

	void process(ProcessDataDyn& spectrum)
	{
		auto magnitude = spectrum[0];
		for (auto& bin : magnitude)
			bin *= 0.5f;
	}
};

using Effect = wrap::fft<SpectralGain>;
Effect effect;

void prepare(PrepareSpecs& specs)
{
	effect.setFFTSize(Effect::FFTSize::S256);
	effect.prepare(specs);
}

// The reconstructed signal is delayed by effect.getLatency() samples.
void process(ProcessDataDyn& audio)
{
	effect.process(audio);
}
