/*
BEGIN_TEST_DATA
  f: test
  ret: int
  args: int
  input: 0
  output: 1
  error: ""
  filename: "regression/precedence_logical"
END_TEST_DATA
*/

int test(int input)
{
	return input && input || input == 0;
}
