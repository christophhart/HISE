/*
BEGIN_TEST_DATA
  f: main
  ret: int
  args: int
  input: 12
  output: 0
  error: ""
  runtime_error: "[]-operator out of bounds: [12]. max size: 4"
  filename: "interpreter-safe-checks/span_out_of_bounds"
END_TEST_DATA
*/

int main(int input)
{
	span<int, 4> data = { 1 };
	return data[input];
}
