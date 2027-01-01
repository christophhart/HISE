int bump(int& count)
{
	count += 1;
	return count;
}

int test(int x)
{
	int count = 0;
	if (x > 0 && bump(count) > 0)
		count += 2;
	if (x < 0 || bump(count) > 0)
		count += 4;
	return count;
}
