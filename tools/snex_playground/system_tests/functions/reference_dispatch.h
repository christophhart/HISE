struct Mixer
{
	int mix(int value)
	{
		return value + 3;
	}

	float mix(float value)
	{
		return value * 2.0f;
	}
};

Mixer mixer;

void update(int& value)
{
	value = mixer.mix(value);
}

int test(int input)
{
	update(input);
	return input + (int)mixer.mix((float)input);
}
