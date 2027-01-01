template <int N> struct Ring
{
	span<float, N> data = { 0.0f };
	int position = 0;

	float tick(float input)
	{
		index::wrapped<N, false> cursor(position);
		float output = data[cursor];
		data[cursor] = input;
		position += 1;
		return output;
	}
};

Ring<2> left;
Ring<3> right;

float test(float x)
{
	float a = left.tick(x);
	float b = right.tick(-x);
	return a + 4.0f * b;
}
