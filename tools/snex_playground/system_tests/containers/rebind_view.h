int test(int x)
{
	span<int, 4> data = { 1, 2, 3, 4 };
	dyn<int> view;
	view.referTo(data, 2, 1);
	view[0] += x;
	view.referTo(data, 2, 2);
	view[0] -= x;
	return data[1] * 10 + data[2];
}
