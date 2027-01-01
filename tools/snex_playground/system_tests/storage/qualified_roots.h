struct Counter
{
	int value = 0;

	Counter()
	{
		value = 7;
	}
};

int total = 3;
namespace Outer
{
	namespace Inner
	{
		int total = 2;
		Counter counter;
	}
}

int test(int input)
{
	Outer::Inner::counter.value += input;
	Outer::Inner::total += input;
	return Outer::Inner::counter.value * 100 + Outer::Inner::total * 10 + total;
}
