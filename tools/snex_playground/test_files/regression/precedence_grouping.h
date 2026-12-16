/*
BEGIN_TEST_DATA
  f: test
  ret: int
  args: int
  input: 20
  output: 28
  error: ""
  filename: "regression/precedence_grouping"
END_TEST_DATA
*/

int test(int input)
{
	// Controls: explicit parentheses, left-associated products and nested ternaries.
	int a = input - (3 - 2);
	int b = input / 2 * 3 % 7;
	int c = input < 10 ? 1 : input < 30 ? 7 : 9;
	return a + b + c;
}
