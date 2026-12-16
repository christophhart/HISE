/*
BEGIN_TEST_DATA
  f: test
  ret: int
  args: int
  input: 7
  output: -7
  error: ""
  filename: "regression/negation_double"
END_TEST_DATA
*/

int test(int input)
{
	// The fractional part would be lost if the operand were narrowed to float.
	double value = 16777216.0 + (double)input * 0.25;
	double negative = -value;
	return (int)((negative + 16777216.0) * 4.0);
}
