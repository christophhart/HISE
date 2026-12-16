/*
BEGIN_TEST_DATA
  f: test
  ret: int
  args: int
  input: 5
  output: -12
  error: ""
  filename: "regression/precedence_unary"
END_TEST_DATA
*/

int test(int input)
{
	return -(input + 1) * +(input - 3);
}
