/*
BEGIN_TEST_DATA
  f: main
  ret: int
  args: int
  input: 12
  output: 15
  error: ""
  filename: "template/compiletime_nested"
END_TEST_DATA
*/

template <int N> struct Branch
{
	int run(int x)
	{
		if constexpr (N == 0)
		{
			if (x > 0) { return missing(x); }
		}
		else if constexpr (N == 1)
		{
			if constexpr (N == 1)
				x += 3;
			else if (x > 0)
				x = missing(x);
			else
				x = 0;
		}
		if constexpr (N == 2)
			x = missing(x);
		return x;
	}
};

int main(int input)
{
	Branch<1> b;
	return b.run(input);
}
