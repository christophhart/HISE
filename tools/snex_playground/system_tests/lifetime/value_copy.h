struct Pair
{
	int a = 2;
	int b = 3;
};

int change(Pair copy, int x)
{
	copy.a += x;
	copy.b += copy.a;
	return copy.b;
}

int test(int x)
{
	Pair source;
	int result = change(source, x);
	return source.a * 100 + source.b * 10 + result;
}
