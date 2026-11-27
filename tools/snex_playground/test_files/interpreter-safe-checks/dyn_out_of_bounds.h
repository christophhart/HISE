/*
BEGIN_TEST_DATA
  f: main
  ret: int
  args: int
  input: 12
  output: 0
  error: ""
  runtime_error: "[]-operator out of bounds: [4]. max size: 4"
  filename: "interpreter-safe-checks/dyn_out_of_bounds"
END_TEST_DATA
*/

int main(int input)
{
	span<float, 4> data = { 1.0f };
	block view;
	view.referTo(data, data.size());
	return (int)view[4];
}
