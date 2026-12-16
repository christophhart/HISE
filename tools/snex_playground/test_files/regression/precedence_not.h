/*
BEGIN_TEST_DATA
  f: test
  ret: int
  args: int
  input: 0
  output: 0
  error: ""
  filename: "regression/precedence_not"
END_TEST_DATA
*/

int test(int input)
{
	if (!input && input)
		return 1;

	return !input + 2 == 0;
}
