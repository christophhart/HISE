/*
BEGIN_TEST_DATA
  f: main
  ret: int
  args: int
  input: 60
  output: 3753
  error: ""
  filename: "regression/template_echo_delay"
END_TEST_DATA
*/
template <int Size> struct EchoLine
{
	span<float, Size> history = { 0.0f };
	index::wrapped<Size> cursor;

	float tick(float input, float feedback, float wet)
	{
		float delayed = history[cursor];
		history[cursor] = input + delayed * feedback;
		++cursor;
		return input * 0.5f + wet * delayed;
	}
};

EchoLine<37> left;
EchoLine<53> right;

int main(int numSamples)
{
	int l = 0;
	int r = 0;

	for (int i = 0; i < numSamples; ++i)
	{
		float v = i == 0 ? 1.0f : 0.0f;

		// Only the delayed impulse exceeds the half-level dry signal.
		if (left.tick(v, 0.0f, 1.0f) > 0.9f)
			l = i;

		if (right.tick(v, 0.0f, 1.0f) > 0.9f)
			r = i;
	}

	return l * 100 + r;
}
