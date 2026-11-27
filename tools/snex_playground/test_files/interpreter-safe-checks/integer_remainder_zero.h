/*
BEGIN_TEST_DATA
  f: main
  ret: int
  args: int
  input: 12
  output: 0
  error: ""
  runtime_error: "invalid integer remainder"
  filename: "interpreter-safe-checks/integer_remainder_zero"
END_TEST_DATA
*/

int main(int input)
{
	return input % (input - input);
}
