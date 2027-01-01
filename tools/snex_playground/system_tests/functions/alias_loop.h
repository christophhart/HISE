void combine(int& left, int& right)
{
	left += 1;
	right += left;
}

int test(int x)
{
	span<int, 3> data = { 1, 2, 3 };
	int sum = x;
	for (auto& value : data)
	{
		combine(value, value);
		combine(value, sum);
	}
	return sum * 10 + data[1];
}
