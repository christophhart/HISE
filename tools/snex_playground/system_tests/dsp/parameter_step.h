struct OnePole
{
	float coefficient = 0.5f;
	float state = 0.0f;

	void setCoefficient(float value)
	{
		coefficient = value;
	}

	float tick(float input)
	{
		state += coefficient * (input - state);
		return state;
	}
};

OnePole filter;
int sampleNumber = 0;

float test(float x)
{
	if (sampleNumber == 2)
		filter.setCoefficient(0.25f);
	if (sampleNumber == 4)
		filter.setCoefficient(1.0f);
	sampleNumber += 1;
	return filter.tick(x);
}
