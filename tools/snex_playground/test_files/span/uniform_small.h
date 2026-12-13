/*
BEGIN_TEST_DATA
  f: main
  ret: float
  args: float
  input: 0.0f
  output: 2.0f
  error: ""
  filename: "span/uniform_small"
END_TEST_DATA
*/

span<float, 4> data = { 1.0f };

float main(float input)
{
	return data[0] + data[3];
}
