int test(int x)
{
	span<span<int, 3>, 2> matrix = { { 1, 2, 3 }, { 4, 5, 6 } };
	for (auto& row : matrix)
		row[1] += x * row[0];
	return matrix[0][1] * 100 + matrix[1][1];
}
