template <int N> struct Cell
{
	span<int, N> values = { 1 };

	int read(int x)
	{
		values[N - 1] = x;
		return values.size() * 10 + values[N - 1];
	}
};

template <int Size> struct Bank
{
	Cell<Size> cell;

	int run(int x)
	{
		return cell.read(x);
	}
};

Bank<1> smallBank;
Bank<9> largeBank;

int test(int x)
{
	return smallBank.run(x) * 100 + largeBank.run(x + 1);
}
