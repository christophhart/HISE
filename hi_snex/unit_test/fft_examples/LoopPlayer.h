// Play a RAM audio file at its original speed. Leave the analysed spectrum unchanged.
struct Identity
{
	SNEX_NODE(Identity);
	template <int P> void setParameter(double value) {}

	void process(ProcessDataDyn& spectrum) {}
};

using Player = wrap::fft_player<Identity>;
Player player;

void prepare(PrepareSpecs& specs)
{
	player.setFFTSize(Player::FFTSize::S256);
	player.setParameter<Player::Parameters::LoopEnabled>(1.0);
	player.prepare(specs);
}

// The host owns the sample memory and holds the provider write lock during replacement.
void setExternalData(const ExternalData& data, int index)
{
	player.setExternalData(data, index);
}

void seek(double position)
{
	player.setPosition(position);
}

void process(ProcessDataDyn& audio)
{
	player.process(audio);
}
