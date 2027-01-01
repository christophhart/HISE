int locate(int x)
{
	span<int, 4> stops = { 2, 4, 7, 9 };
	for (auto& stop : stops)
	{
		if (stop > x)
			return stop;
	}
	return -1;
}

int test(int x)
{
	return locate(x) * 10 + locate(x + 1);
}
