/*
BEGIN_TEST_DATA
  f: main
  ret: int
  args: int
  input: 0
  output: 0
  error: ""
  filename: "regression/template_method_overloads"
END_TEST_DATA
*/

/** Setup: Two member function templates share a name and a template parameter count.
 *  Scenario: Call both overloads with distinct runtime argument counts.
 *  Expected: The one- and two-argument bodies are both instantiated and selected.
 */
template <int Base>
struct ScaledCalls
{
	template <int Scale> int apply(int x)
	{
		return Base + x * Scale;
	}

	template <int Scale> int apply(int x, int y)
	{
		return Base + (x + y) * Scale;
	}
};

ScaledCalls<5> calls;

int main(int input)
{
	return calls.apply<3>(2) != 11 || calls.apply<4>(1, 2) != 17 ||
		calls.apply<5>(3, 4) != 40 || calls.apply<6>(1) != 11;
}
