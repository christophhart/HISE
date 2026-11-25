a/*
BEGIN_TEST_DATA
  f: test
  ret: float
  args: float
  input: 0.0f
  output: 2.0f
  error: ""
  filename: "regression/vector_dyn_reference_operands"
END_TEST_DATA
*/

span<float, 5> target = { 1.0f };
span<float, 5> source = { 2.0f };

void multiply(dyn<float>& dst, dyn<float>& src)
{
	dst *= src;
}

float test(float input)
{
	dyn<float> dst;
	dyn<float> src;
	dst.referTo(target, target.size());
	src.referTo(source, source.size());
	multiply(dst, src);
	return target[0];
}
