/*
BEGIN_TEST_DATA
  f: main
  ret: int
  args: int
  input: 12
  output: 0
  error: ""
  runtime_error: "[]-operator: uninitialised block usage"
  move_from: "view.referTo(data, data.size());"
  move_to: "return (int)view[0];"
  filename: "interpreter-safe-checks/skipped_dyn_binding"
END_TEST_DATA
*/

int main(int input)
{
	span<float, 4> data = { 1.0f };
	block view;
	view.referTo(data, data.size());
	return (int)view[0];
}
