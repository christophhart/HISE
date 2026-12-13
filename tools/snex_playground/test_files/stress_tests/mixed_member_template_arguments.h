/*
BEGIN_TEST_DATA
  f: main
  ret: int
  args: int
  input: 0
  output: 0
  error: ""
  filename: "stress_tests/mixed_member_template_arguments"
END_TEST_DATA
*/

/** Setup: A class member template with an explicit integer argument and a free function with a deduced type.
 *  Scenario: Call both templates with int and float values.
 *  Expected: The integer parameter and the deduced scalar types produce the expected values.
 */
template <int Offset>
struct MixedArguments
{
	template <int Factor> int transform(int value)
	{
		return value * Factor + Offset;
	}
};

template <typename T> T twice(T value)
{
	return value + value;
}

MixedArguments<3> transformer;

int main(int input)
{
	return transformer.transform<4>(5) != 23 || transformer.transform<2>(3) != 9 ||
		twice(3) != 6 || twice(1.5f) != 3.0f;
}
