/*
BEGIN_TEST_DATA
  f: main
  ret: int
  args: int
  input: 0
  output: 0
  error: ""
  filename: "stress_tests/nested_loops_calls"
END_TEST_DATA
*/

/** Setup: Eight nested two-iteration loops and a helper called at the innermost level.
 *  Scenario: Visit all 256 combinations and pass each combination through the helper.
 *  Expected: The helper runs 256 times and the 0..255 values sum to 32640.
 */
int encode(int a, int b, int c, int d, int e, int f, int g, int h)
{
	return a * 128 + b * 64 + c * 32 + d * 16 + e * 8 + f * 4 + g * 2 + h;
}

int main(int input)
{
	int calls = 0;
	int sum = 0;

	for (int a = 0; a < 2; ++a)
		for (int b = 0; b < 2; ++b)
			for (int c = 0; c < 2; ++c)
				for (int d = 0; d < 2; ++d)
					for (int e = 0; e < 2; ++e)
						for (int f = 0; f < 2; ++f)
							for (int g = 0; g < 2; ++g)
								for (int h = 0; h < 2; ++h)
								{
									++calls;
									sum += encode(a, b, c, d, e, f, g, h);
								}

	return calls != 256 || sum != 32640;
}
