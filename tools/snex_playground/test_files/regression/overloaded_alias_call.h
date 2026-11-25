/*
BEGIN_TEST_DATA
  f: test
  ret: int
  args: int
  input: 1
  output: 9
  error: ""
  filename: "regression/overloaded_alias_call"
END_TEST_DATA
*/
int get(double input) { return 3; }
int get(float input) { return 9; }

int test(int input)
{
	using T = float;
	T v = (T)input;
	if (input > 2)
	{
		using T = double;
		T inner = (T)input;
		return get(inner);
	}
	return get(v);
}
