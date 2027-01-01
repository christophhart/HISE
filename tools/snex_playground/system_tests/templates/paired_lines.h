template <int N> struct Line
{
	span<int, N> data = { 0 };

	int length()
	{
		return data.size();
	}
};

struct Pair
{
	Line<37> left;
	Line<53> right;

	int read(int scale)
	{
		return left.length() * scale + right.length();
	}
};

Pair lines;

int test(int input)
{
	return lines.read(input);
}
