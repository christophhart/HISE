/*
BEGIN_TEST_DATA
  f: test
  ret: int
  args: int
  input: 4
  output: 4
  error: ""
  filename: "regression/while_loop"
END_TEST_DATA
*/
int test(int input)
{
	int value = 0;
	while (value < input)
	{
		value += 1;
	}
	return value;
}
