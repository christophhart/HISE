/*
BEGIN_TEST_DATA
  f: test
  ret: int
  args: int
  input: 7
  output: -15
  error: ""
  filename: "regression/negation_float"
END_TEST_DATA
*/

int test(int input)
{
	float value = (float)input + 0.5f;
	float negative = -value;
	return (int)(negative * 2.0f);
}
