/*
BEGIN_TEST_DATA
  f: test
  ret: float
  args: float
  input: 0.25f
  output: 4.0f
  error: ""
  filename: "regression/index_lerp_frame3"
END_TEST_DATA
*/

using IntIndex = index::clamped<2, false>;
using FloatIndex = index::normalised<float, IntIndex>;
index::lerp<FloatIndex> idx;
span<span<float, 3>, 2> samples = { { 1.0f, 2.0f, 3.0f }, { 5.0f, 6.0f, 7.0f } };

float test(float input)
{
	idx = input;
	return samples[idx][1];
}
