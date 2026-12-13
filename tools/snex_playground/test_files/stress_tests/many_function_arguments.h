/*
BEGIN_TEST_DATA
  f: main
  ret: int
  args: int
  input: 0
  output: 136
  error: ""
  filename: "stress_tests/many_function_arguments"
END_TEST_DATA
*/

/** Setup: A function with sixteen integer arguments.
 *  Scenario: Pass distinct values across the argument and return boundary.
 *  Expected: All arguments arrive in order and sum to 136.
 */
int sum16(int a0, int a1, int a2, int a3, int a4, int a5, int a6, int a7,
	int a8, int a9, int a10, int a11, int a12, int a13, int a14, int a15)
{
	return a0 + a1 + a2 + a3 + a4 + a5 + a6 + a7 + a8 + a9 + a10 + a11 + a12 + a13 + a14 + a15;
}

int main(int input)
{
	return sum16(1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16);
}
