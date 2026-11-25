/*
BEGIN_TEST_DATA
  f: test
  ret: float
  args: float
  input: 0.0f
  output: 2.0f
  error: ""
  filename: "regression/vector_dyn_reference"
END_TEST_DATA
*/

span<float, 5> data = { 1.0f };

void mutate(dyn<float>& d)
{
	d *= 2.0f;
}

float test(float input)
{
	dyn<float> d;
	d.referTo(data, data.size());
	mutate(d);
	return data[0];
}
