/*
BEGIN_TEST_DATA
  f: main
  ret: int
  args: int
  input: 0
  output: 0
  error: ""
  filename: "regression/template_overload_kind"
END_TEST_DATA
*/

/** Setup: Two function templates share a name and template arity but accept different template kinds.
 *  Scenario: Call the type-template and integer-template versions explicitly.
 *  Expected: Each call selects the matching template parameter kind.
 */
template <int N> int pick(int x)
{
	return x + N;
}

template <typename T> int pick(T x)
{
	return 1;
}

int main(int input)
{
	return pick<int>(3) != 1 || pick<4>(3) != 7;
}
