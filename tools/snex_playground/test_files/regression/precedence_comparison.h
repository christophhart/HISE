/*
BEGIN_TEST_DATA
  f: test
  ret: int
  args: int
  input: 2
  output: 7
  error: ""
  filename: "regression/precedence_comparison"
END_TEST_DATA
*/

int test(int input)
{
	// Relational operators bind more tightly than equality. Both tiers group left.
	int a = input < 3 == input > 1;
	int b = input < 3 < 2;
	int c = input == 2 != 0;
	return a + 2 * b + 4 * c;
}
