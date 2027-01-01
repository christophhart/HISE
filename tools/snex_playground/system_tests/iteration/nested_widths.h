int test(int x)
{
	span<int, 2> rows = { 1, 2 };
	span<int, 3> columns = { 1, 2, 3 };
	for (auto& row : rows)
	{
		for (auto& column : columns)
		{
			column += row * x;
			row += 1;
		}
	}
	return columns[0] * 100 + columns[1] * 10 + columns[2] + rows[0] + rows[1];
}
