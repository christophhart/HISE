int test(int x)
{
	span<int, 3> odd = { 1, 2, 3 };
	span<int, 4> even = { 4, 5, 6, 7 };
	index::wrapped<3, false> a(x);
	index::wrapped<4, false> b(x);
	return odd[a] * 10 + even[b];
}
