/*
BEGIN_TEST_DATA
  f: test
  ret: int
  args: int
  input: 10
  output: 5
  error: ""
  filename: "regression/precedence_subtraction"
END_TEST_DATA
*/

int test(int input)
{
	// The phase vocoder subtracts a previous phase and a predicted advance.
	return input - 3 - 1 * 2;
}
