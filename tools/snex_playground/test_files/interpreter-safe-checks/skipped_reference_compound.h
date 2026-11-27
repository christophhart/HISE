/*
BEGIN_TEST_DATA
  f: main
  ret: int
  args: int
  input: 12
  output: 0
  error: ""
  runtime_error: "reading/writing nullptr"
  move_from: "int& ref = input;"
  move_to: "ref += 1;"
  filename: "interpreter-safe-checks/skipped_reference_compound"
END_TEST_DATA
*/

int main(int input)
{
	int& ref = input;
	ref += 1;
	return input;
}
