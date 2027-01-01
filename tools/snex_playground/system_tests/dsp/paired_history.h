struct Delay
{
	float previous = 0.0f;

	float tick(float input)
	{
		float output = previous;
		previous = input;
		return output;
	}
};

struct Channel
{
	Delay first;
	Delay second;

	float process(float input)
	{
		float delayed = first.tick(input);
		return delayed + 0.5f * second.tick(delayed);
	}
};

Channel left;
Channel right;

float test(float x)
{
	float a = left.process(x);
	float b = right.process(a);
	return a + 2.0f * b;
}
