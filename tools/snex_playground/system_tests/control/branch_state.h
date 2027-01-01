int state = 3;

int test(int x)
{
	if (x < 0)
	{
		state = 3;
		return -1;
	}
	if (x == 0)
		return state;
	state = state * 2 + x;
	return state;
}
