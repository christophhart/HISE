/*
BEGIN_TEST_DATA
  f: test
  ret: int
  args: int
  input: 0
  output: 1121
  error: ""
  filename: "regression/compound_subscript_once"
END_TEST_DATA
*/

int test(int input)
{
	span<int, 3> values = { 1, 2, 3 };
	int i = 0;
	values[i++] += 10;
	return values[0] * 100 + values[1] * 10 + i;
}
