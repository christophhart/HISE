/*
BEGIN_TEST_DATA
  f: test
  ret: float
  args: float
  input: 0.5f
  output: 2.0f
  error: ""
  filename: "regression/index_normalised_cast"
END_TEST_DATA
*/

using IntIndex = index::wrapped<4, false>;
index::normalised<float, IntIndex> idx;

float test(float input)
{
	idx = input;
	return (float)idx;
}
