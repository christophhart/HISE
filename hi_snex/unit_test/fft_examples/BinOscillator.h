// Synthesize a mono cosine at bin 8. The wrapper clears the spectrum before each frame.
struct BinOscillator
{
	SNEX_NODE(BinOscillator);
	template <int P> void setParameter(double value) {}

	FFTInfo info;

	void setFFTInfo(const FFTInfo& frame) { info = frame; }

	void process(ProcessDataDyn& spectrum)
	{
		auto magnitude = spectrum[0];
		auto phase = spectrum[1];
		magnitude[8] = 0.5f;
		// Use the actual window origin, including negative origins during startup.
		double cycles = info.getBinFrequency(8) * info.getOutputTime();
		phase[8] = (float)(2.0 * Math.PI * Math.wrap(cycles, 1.0));
	}
};

using Synth = wrap::fft_synthesiser<BinOscillator>;
Synth synth;

void prepare(PrepareSpecs& specs)
{
	synth.setFFTSize(Synth::FFTSize::S256);
	synth.setOutputHopSize(0.625);
	synth.prepare(specs);
}

void process(ProcessDataDyn& audio)
{
	synth.process(audio);
}
