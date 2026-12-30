namespace hise
{
using namespace juce;

struct ChannelConfigurationTests final : public UnitTest
{
	ChannelConfigurationTests() : UnitTest("Plugin channel configurations") {}

	struct LegacyProcessor final : public PluginParameterAudioProcessor
	{
		void prepareToPlay(double, int) override {}
		void releaseResources() override {}
		void processBlock(AudioBuffer<float>&, MidiBuffer&) override {}
		double getTailLengthSeconds() const override { return 0.0; }
		bool acceptsMidi() const override { return false; }
		bool producesMidi() const override { return false; }
		AudioProcessorEditor* createEditor() override { return nullptr; }
		bool hasEditor() const override { return false; }
		void getStateInformation(MemoryBlock&) override {}
		void setStateInformation(const void*, int) override {}
	};

	/** Setup: The IDE uses the legacy bus builder independently of the project preview.
	 *  Scenario: Construct an audio processor with no project attached.
	 *  Expected: Each configured pair still has its own enabled stereo bus.
	 */
	void checkLegacyBuses()
	{
#if !HISE_MIDIFX_PLUGIN && !FRONTEND_IS_PLUGIN
		beginTest("Legacy stereo pairs");
		LegacyProcessor processor;
#if IS_STANDALONE_APP || IS_STANDALONE_FRONTEND
		const int width = HISE_NUM_STANDALONE_OUTPUTS;
#else
		const int width = HISE_NUM_PLUGIN_CHANNELS;
#endif
		const auto buses = processor.getBusesLayout();
		expectEquals(buses.outputBuses.size(), width / 2);
		for (const auto& bus : buses.outputBuses)
			expect(bus == AudioChannelSet::stereo());
		expect(processor.isBusesLayoutSupported(buses));
#endif
	}

	/** Setup: An FX accepts two eight-channel arrangements and a binaural pair.
	 *  Scenario: Probe layouts by speaker identity, including unsupported combinations.
	 *  Expected: Only declared pairs match, and the first is the default.
	 */
	void checkPairs()
	{
		beginTest("Exact pairs, not channel counts");
		using Config = ChannelConfiguration;
		Array<Config::Pair> pairs;
		expect(Config::parse("7.1, 5.1.2, 9.1.6 -> Stereo", true, 16, pairs).wasOk());
		const auto surround = AudioChannelSet::create7point1();
		const auto height = AudioChannelSet::create5point1point2();
		const auto wide = AudioChannelSet::create9point1point6();
		expectEquals(Config::findPair(pairs, &surround, surround), 0);
		expectEquals(Config::findPair(pairs, &height, height), 1);
		expectEquals(Config::findPair(pairs, &wide, AudioChannelSet::stereo()), 2);
		expectEquals(Config::findPair(pairs, &height, surround), -1);
		expectEquals(Config::findPair(pairs, &wide, wide), -1);
		expectEquals(Config::findPair(pairs, nullptr, surround), -1);

		beginTest("Reject invalid exports");
		for (const auto* invalid : { "", "2.0,unknown", "9.1.6->2.0", "2.0,Stereo" })
		{
			expect(Config::parse(invalid, false, 16, pairs).failed());
			expect(pairs.isEmpty());
		}
		expect(Config::parse("9.1.6->2.0", true, 12, pairs).failed());
		expect(Config::parse("2.0->9.1.6", true, 12, pairs).failed());
	}

	/** Setup: An instrument has a single immersive output and no logical input.
	 *  Scenario: Generate the initial script arguments.
	 *  Expected: Channel labels follow JUCE buffer order, not speaker catalogue order.
	 */
	void checkArguments()
	{
		beginTest("Broadcaster speaker order");
		Array<ChannelConfiguration::Pair> pairs;
		expect(ChannelConfiguration::parse("9.1.6", false, 16, pairs).wasOk());
		if (pairs.isEmpty()) return;
		const auto args = pairs[0].arguments();
		expectEquals(args[0]["Layout"].toString(), String("Disabled"));
		expectEquals(args[0]["Channels"].size(), 0);
		expectEquals(args[1]["Layout"].toString(), String("9.1.6"));
		const auto channels = args[1]["Channels"];
		const auto expected = StringArray::fromTokens("L R C LFE Ls Rs Ltf Rtf Ltr Rtr Lrs Rrs Lw Rw Ltm Rtm", " ", "");
		expectEquals(channels.size(), expected.size());
		for (int i = 0; i < jmin(channels.size(), expected.size()); ++i)
			expectEquals(channels[i].toString(), expected[i]);
	}

	void runTest() override
	{
		checkLegacyBuses();
		checkPairs();
		checkArguments();
	}
};

static ChannelConfigurationTests channelConfigurationTests;
}
