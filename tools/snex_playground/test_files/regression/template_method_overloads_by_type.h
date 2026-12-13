/*
BEGIN_TEST_DATA
  f: main
  ret: int
  args: int
  input: 0
  output: 0
  error: ""
  filename: "regression/template_method_overloads_by_type"
END_TEST_DATA
*/

/** Setup: Two member function templates share a name, template arity, and runtime argument count.
 *  Scenario: Call the int and float overloads with the same explicit template argument.
 *  Expected: The runtime argument type selects the matching body in both calls.
 */
template <int Base>
struct TypedCalls
{
	template <int Scale> int apply(int x)
	{
		return Base + x * Scale;
	}

	template <int Scale> int apply(float x)
	{
		return Base + (int)(x * (float)Scale) + 100;
	}
};

TypedCalls<5> calls;

int main(int input)
{
	return calls.apply<4>(2) != 13 || calls.apply<4>(2.0f) != 113;
}
