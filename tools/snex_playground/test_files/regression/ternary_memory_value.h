/*
BEGIN_TEST_DATA
  f: test
  ret: int
  args: int
  input: 0
  output: 1
  error: ""
  filename: "regression/ternary_memory_value"
END_TEST_DATA
*/

/** Setup: A dyn descriptor whose size is represented by a memory operand in MIR.
 *  Scenario: Select an immediate instead of that scalar rvalue.
 *  Expected: The result is a scalar value, never an address to dereference.
 */
span<int, 3> values = { 4 };
dyn<int> view;

int test(int input)
{
	view.referTo(values, values.size());
	return input ? view.size() : 1;
}
