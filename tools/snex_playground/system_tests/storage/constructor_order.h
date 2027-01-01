int seed = 2;

namespace Voice
{
	int seed = 4;

	struct Stamp
	{
		int value = 0;

		Stamp()
		{
			value = seed;
			seed += 1;
		}
	};

	Stamp first;
	Stamp second;
}

int test(int x)
{
	return seed * 1000 + Voice::first.value * 100 + Voice::second.value * 10 + Voice::seed + x;
}
