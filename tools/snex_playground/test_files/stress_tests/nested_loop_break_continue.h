/*
BEGIN_TEST_DATA
  f: main
  ret: int
  args: int
  input: 0
  output: 0
  error: ""
  filename: "stress_tests/nested_loop_break_continue"
END_TEST_DATA
*/

/** Setup: Three nested loops with break and continue in the innermost loop.
 *  Scenario: Skip one index, stop on a later index, and call a helper for surviving iterations.
 *  Expected: The helper is called twice per outer-loop pair, 512 times in total.
 */
int contribution(int a, int b, int c)
{
	return a + b + c;
}

int main(int input)
{
	int count = 0;
	int sum = 0;

	for (int a = 0; a < 16; ++a)
		for (int b = 0; b < 16; ++b)
			for (int c = 0; c < 6; ++c)
			{
				if (c == 1)
					continue;

				if (c == 3)
					break;

				++count;
				sum += contribution(a, b, c);
			}

	return count != 512 || sum != 8192;
}
