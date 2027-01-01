struct Filter
{
	float state = 0.0f;

	float process(float input)
	{
		state += 0.5f * (input - state);
		return state;
	}
};

Filter filter;

float test(float input)
{
	return filter.process(input);
}
