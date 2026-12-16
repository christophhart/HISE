/*
BEGIN_TEST_DATA
  f: test
  ret: int
  args: int
  input: 7
  output: -7
  error: ""
  filename: "regression/negation_int"
END_TEST_DATA
*/

int test(int input)
{
	return -input;
}
