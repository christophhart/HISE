/*
BEGIN_TEST_DATA
  f: main
  ret: float
  args: float
  input: 0.0f
  output: 3.0f
  error: ""
  filename: "span/uniform_float"
END_TEST_DATA
*/

span<float, 200> data = { 1.0f };

float main(float input)
{
	return data[0] + data[100] + data[199];
}
