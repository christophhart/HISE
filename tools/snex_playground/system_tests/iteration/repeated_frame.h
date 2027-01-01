struct Gain
{
	void apply(span<float, 2>& frame)
	{
		for (auto& sample : frame)
			sample *= 2.0f;
	}
};

Gain first;
Gain second;

int test(int input)
{
	span<float, 2> frame = { 1.0f, 2.0f };
	frame[0] = (float)input;
	first.apply(frame);
	second.apply(frame);
	return (int)(frame[0] + frame[1]);
}
