/*
BEGIN_TEST_DATA
  f: test
  ret: float
  args: float
  input: 12.0f
  output: 8.0f
  error: ""
  filename: "regression/index_get_interpolated"
END_TEST_DATA
*/

using IntIndex = index::clamped<2, false>;
using FloatIndex = index::normalised<float, IntIndex>;
index::lerp<FloatIndex> idx;

float test(float input)
{
	return idx.getInterpolated(7.0f, 9.0f, 0.5f);
}
