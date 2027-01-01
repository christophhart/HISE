struct Accumulator
{
	int state = 1;

	void add(int x)
	{
		state += x;
	}
};

Accumulator first;
Accumulator second;

int test(int x)
{
	if (x > 0)
		first.add(x);
	else
		second.add(x);
	return first.state * 100 + second.state;
}
