/*
BEGIN_TEST_DATA
  f: main
  ret: double
  args: double
  input: 0.0
  output: 7.5
  error: ""
  filename: "span/uniform_double"
END_TEST_DATA
*/

span<double, 201> data = { 2.5 };

double main(double input)
{
	return data[0] + data[100] + data[200];
}
