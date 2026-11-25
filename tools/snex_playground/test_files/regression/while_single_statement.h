/*
BEGIN_TEST_DATA
  f: test
  ret: int
  args: int
  input: 4
  output: 4
  error: ""
  filename: "regression/while_single_statement"
END_TEST_DATA
*/
// A while loop body can be a single statement without braces.
int test(int input)
{
	int result = 0;
	while (result < input)
		result += 1;
	return result;
}
