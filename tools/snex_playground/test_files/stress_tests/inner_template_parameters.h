/*
BEGIN_TEST_DATA
  f: main
  ret: int
  args: int
  input: 0
  output: 136
  error: ""
  filename: "stress_tests/inner_template_parameters"
END_TEST_DATA
*/

/** Setup: An outer class with eight integer template arguments and an inner class with eight more.
 *  Scenario: Instantiate both levels with distinct values and read their combined result.
 *  Expected: Inner and outer parameters remain accessible and sum to 136.
 */
template <int A0, int A1, int A2, int A3, int A4, int A5, int A6, int A7>
struct OuterParameters
{
	template <int B0, int B1, int B2, int B3, int B4, int B5, int B6, int B7>
	struct Inner
	{
		int sum()
		{
			return A0 + A1 + A2 + A3 + A4 + A5 + A6 + A7 +
				B0 + B1 + B2 + B3 + B4 + B5 + B6 + B7;
		}
	};
};

OuterParameters<1, 2, 3, 4, 5, 6, 7, 8>::Inner<9, 10, 11, 12, 13, 14, 15, 16> value;

int main(int input)
{
	return value.sum();
}
