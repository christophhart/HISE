// Monitor bin 8 of a mono signal (1500 Hz at 48 kHz, with a 256-point FFT).
struct BinMeter
{
	SNEX_NODE(BinMeter);
	template <int P> void setParameter(double value) {}

	float level = 0.0f;

	void reset() { level = 0.0f; }

	void process(ProcessDataDyn& spectrum)
	{
		auto magnitude = spectrum[0];
		level = magnitude[8];
	}
};

using Analyser = wrap::fft_analyser<BinMeter>;
Analyser analyser;

void prepare(PrepareSpecs& specs)
{
	analyser.setFFTSize(Analyser::FFTSize::S256);
	analyser.setOverlap(0.0);
	analyser.prepare(specs);
}

// Analysis leaves the input unchanged. Read the latest completed frame on this thread.
void process(ProcessDataDyn& audio)
{
	analyser.process(audio);
}

float getLevel()
{
	return analyser.getWrappedObject().level;
}
