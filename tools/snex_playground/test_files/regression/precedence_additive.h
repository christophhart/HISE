/*
BEGIN_TEST_DATA
  f: test
  ret: int
  args: int
  input: 1
  output: 2
  error: ""
  filename: "regression/precedence_additive"
END_TEST_DATA
*/

int test(int input)
{
	// At 2^54, adding one rounds back to the same double.
	double large = 18014398509481984.0;
	double small = (double)input;
	double a = small + large - large;
	double b = large + -large + small;
	return (int)a + 2 * (int)b;
}
