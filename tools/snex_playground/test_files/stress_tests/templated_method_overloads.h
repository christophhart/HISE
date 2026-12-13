/*
BEGIN_TEST_DATA
  f: main
  ret: int
  args: int
  input: 0
  output: 0
  error: ""
  filename: "stress_tests/templated_method_overloads"
END_TEST_DATA
*/

/** Setup: A class template with one templated and one non-templated member sharing a name.
 *  Scenario: Select the templated member by explicit scale and the other by argument count.
 *  Expected: Both calls use the enclosing class value and the chosen overload.
 */
template <int Base>
struct ScaledCalls
{
	template <int Scale> int apply(int x)
	{
		return Base + x * Scale;
	}

	int apply(int x, int y)
	{
		return Base + x + y;
	}
};

ScaledCalls<5> calls;

int main(int input)
{
	return calls.apply<3>(2) != 11 || calls.apply(1, 2) != 8;
}
