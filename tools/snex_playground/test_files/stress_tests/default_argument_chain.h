/*
BEGIN_TEST_DATA
  f: main
  ret: int
  args: int
  input: 0
  output: 0
  error: ""
  filename: "stress_tests/default_argument_chain"
END_TEST_DATA
*/

/** Setup: A function with eight defaulted integer arguments.
 *  Scenario: Call it with zero, four, and eight explicit arguments.
 *  Expected: Each invocation resolves the appropriate trailing defaults.
 */
int sumDefaults(int a = 1, int b = 2, int c = 3, int d = 4,
	int e = 5, int f = 6, int g = 7, int h = 8)
{
	return a + b + c + d + e + f + g + h;
}

int main(int input)
{
	return sumDefaults() != 36 || sumDefaults(2, 4, 6, 8) != 46 ||
		sumDefaults(1, 1, 1, 1, 1, 1, 1, 1) != 8;
}
