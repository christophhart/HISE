/*
BEGIN_TEST_DATA
  f: main
  ret: int
  args: double
  input: 0.75
  output: 63
  error: ""
  filename: "regression/parameter_inverted_ranges"
END_TEST_DATA
*/

DECLARE_PARAMETER_RANGE_INV(Linear, -24.0, 24.0);
DECLARE_PARAMETER_RANGE_SKEW_INV(Skewed, 0.0, 16.0, 2.0);
DECLARE_PARAMETER_RANGE_STEP_INV(Stepped, 0.0, 16.0, 3.0);

int main(double x)
{
	int result = 0;
	if (Linear::from0To1(x) == -12.0) result += 1;
	if (Linear::to0To1(-12.0) == x) result += 2;
	if (Math.abs(Skewed::from0To1(x) - 8.0) < 0.00001) result += 4;
	if (Skewed::to0To1(8.0) == x) result += 8;
	if (Stepped::from0To1(x) == 3.0) result += 16;
	if (Stepped::to0To1(4.0) == 0.8125) result += 32;
	return result;
}
