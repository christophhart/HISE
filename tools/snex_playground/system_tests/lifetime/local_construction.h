struct Cell
{
	int value = 2;

	Cell()
	{
		value += 3;
	}
};

int test(int x)
{
	int sum = 0;
	for (int i = 0; i < 3; i++)
	{
		Cell cell;
		cell.value += x + i;
		sum += cell.value;
	}
	return sum;
}
