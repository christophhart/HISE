void shift(int& a, int& b)
{
	a -= 3;
	b += a;
}

int test(int x)
{
	if (x != 0)
		shift(x, x);
	if (x < 0)
		return x - 100;
	return x + 100;
}
