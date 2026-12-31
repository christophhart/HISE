// Included inside snex::instanceBenchmark by InstanceBenchmark.cpp.

/** Setup: Load InstanceEcho once per teardown order and instantiate a sibling after compiler teardown.
 *  Scenario: Render distinct stereo streams concurrently, destroy one runtime, then continue the other.
 *  Expected: Shared code, distinct bindings and uninterrupted independent 37-sample delay histories.
 */
struct EchoStream
{
	using Frame = Types::span<float, 2>;
	using Callback = snob::Runtime::BoundFunction;

	EchoStream(snob::Runtime& rt, bool alternateInput) :
		prepare(rt.findFunction("prepare", "void(PrepareSpecs*)")),
		reset(rt.findFunction("reset", "void()")),
		setData(rt.findFunction("setExternalData", "void(ExternalData*,int)")),
		setFeedback(rt.findFunction("setParameter0", "void(double)")),
		process(rt.findFunction("process", "void(ProcessData<2>*)")),
		alternate(alternateInput)
	{}

	bool sharesCodeOnly(const EchoStream& other) const
	{
		for (auto member : { &EchoStream::prepare, &EchoStream::reset, &EchoStream::setData,
		                     &EchoStream::setFeedback, &EchoStream::process })
		{
			auto a = this->*member;
			auto b = other.*member;
			if (!a || !b || a.function != b.function || a.object == b.object)
				return false;
		}
		return true;
	}

	void initialise()
	{
		Types::PrepareSpecs specs { 48000.0, blockSize, 2 };
		prepare.call<void>(&specs);
		setData.call<void>(&levels, 0);
		reset.call<void>();
	}

	bool render(int end)
	{
		// Stream A starts with the 2049 frames and automation from test_instance_echo_deployment.
		constexpr float input[][2] = { { 0.25f, -0.5f }, { -0.125f, 0.03125f },
		                               { 0.0f, 0.125f }, { 0.5f, -0.25f } };
		float samples[2][blockSize];
		float* channels[] = { samples[0], samples[1] };
		while (position < end)
		{
			const int time = position % 2049;
			const int next = time < 656 ? 656 : time < 1280 ? 1280 : 2049;
			const float feedback = time < 656 ? 0.5f : time < 1280 ? (alternate ? 0.75f : 0.25f)
			                                                         : (alternate ? 0.25f : 0.75f);
			if (position != 0 && (time == 0 || time == 656 || time == 1280))
				setFeedback.call<void>((double)feedback);

			const int count = jmin(blockSize, end - position, next - time);
			for (int i = 0; i < count; ++i)
				for (int ch = 0; ch < 2; ++ch)
					samples[ch][i] = input[(position + i) % 4][alternate ? 1 - ch : ch];

			Types::ProcessData<2> block(channels, count);
			process.call<void>(&block);
			for (int i = 0; i < count; ++i, ++position)
			{
				for (int ch = 0; ch < 2; ++ch)
				{
					const float dry = input[position % 4][alternate ? 1 - ch : ch];
					auto& delayed = history[ch][position % 37];
					const float expected = dry * 0.5f + wet[ch] * delayed;
					delayed = dry + delayed * feedback;
					if (!(std::abs(samples[ch][i] - expected) <= 3.0f / 8388608.0f))
					{
						std::cerr << "InstanceEcho " << (alternate ? 'B' : 'A') << " frame " << position
						          << " channel " << ch << ": expected " << expected << ", got " << samples[ch][i] << '\n';
						return false;
					}
				}
			}
		}
		return true;
	}

	static constexpr int blockSize = 64;
	Callback prepare, reset, setData, setFeedback, process;
	const bool alternate;
	Frame wet = { alternate ? 0.375f : 0.25f, alternate ? 0.0625f : 0.125f };
	ExternalData levels { wet, ExternalData::DataType::SliderPack };
	float history[2][37] {};
	int position = 0;
};

bool checkEcho(const MemoryBlock& bytes)
{
	for (bool automatic : { false, true })
	for (bool dropFirst : { false, true })
	{
		auto first = std::make_unique<snob::Runtime>();
		auto second = std::make_unique<snob::Runtime>();
		auto result = first->load(bytes, 2);
		if (result.wasOk())
			result = automatic ? second->load(bytes, 2) : first->instantiate(*second);
		if (result.wasOk() && (first->didReuseProgram() || second->didReuseProgram() != automatic))
			return false;
		if (result.failed())
		{
			std::cerr << result.getErrorMessage() << std::endl;
			return false;
		}

		EchoStream a(*first, false), b(*second, true);
		if (!a.sharesCodeOnly(b))
		{
			std::cerr << "Expected shared InstanceEcho callbacks with distinct objects" << std::endl;
			return false;
		}
		a.initialise();
		b.initialise();

		constexpr int frames = 32 * 2049;
		juce::WaitableEvent ready, start;
		bool bOk = false;
		std::thread worker([&]
		{
			ready.signal();
			start.wait();
			bOk = b.render(frames);
		});
		ready.wait();
		start.signal();
		const bool aOk = a.render(frames);
		worker.join();
		if (!aOk || !bOk)
			return false;

		(dropFirst ? first : second).reset();
		// Keep the survivor's borrowed callbacks and history; do not prepare or reset again.
		if (!(dropFirst ? b : a).render(frames + 2049))
			return false;
	}
	return true;
}
