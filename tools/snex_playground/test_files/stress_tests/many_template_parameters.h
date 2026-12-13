/*
BEGIN_TEST_DATA
  f: main
  ret: int
  args: int
  input: 0
  output: 136
  error: ""
  filename: "stress_tests/many_template_parameters"
END_TEST_DATA
*/

/** Setup: A class template with sixteen integer parameters.
 *  Scenario: Instantiate it with distinct constants and call a member function.
 *  Expected: All template arguments resolve in order and sum to 136.
 */
template <int A0, int A1, int A2, int A3, int A4, int A5, int A6, int A7,
	int A8, int A9, int A10, int A11, int A12, int A13, int A14, int A15>
struct ManyParameters
{
	int sum()
	{
		return A0 + A1 + A2 + A3 + A4 + A5 + A6 + A7 +
			A8 + A9 + A10 + A11 + A12 + A13 + A14 + A15;
	}
};

ManyParameters<1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16> value;

int main(int input)
{
	return value.sum();
}
