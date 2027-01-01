int test(int x)
{
	int sum = 0;
	for (int row = 1; row <= 3; row++)
	{
		if (row == 2)
			continue;
		for (int col = 1; col <= 4; col++)
		{
			if (col > x)
				break;
			if (col == row)
				continue;
			sum += row * 10 + col;
		}
	}
	return sum;
}
