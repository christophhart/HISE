/*
BEGIN_TEST_DATA
  f: main
  ret: int
  args: int
  input: 12
  output: 37
  error: ""
  filename: "template/compiletime_select"
END_TEST_DATA
*/

template <int N> struct Select
{
	int run(int x)
	{
		if constexpr (N + 1 > 2)
			return x * 2;
		else
			return x + 1;
	}
};

int main(int input)
{
	Select<1> a;
	Select<2> b;
	return a.run(input) + b.run(input);
}
