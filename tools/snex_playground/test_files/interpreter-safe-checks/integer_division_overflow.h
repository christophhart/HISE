/*
BEGIN_TEST_DATA
  f: main
  ret: int
  args: int
  input: -1
  output: 0
  error: ""
  runtime_error: "invalid integer division"
  filename: "interpreter-safe-checks/integer_division_overflow"
END_TEST_DATA
*/

int main(int input)
{
	int value = input - 2147483647;
	return value / -1;
}
