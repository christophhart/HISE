/*
BEGIN_TEST_DATA
  f: test
  ret: int
  args: int
  input: 32
  output: 4
  error: ""
  filename: "regression/portable_dynamic_safe_index"
END_TEST_DATA
*/

/** Setup: A dynamic view over a live ten-element root allocation.
 *  Scenario: Use a dynamically bounded wrapped index with a value above the buffer length.
 *  Expected: The existing index operation wraps into the actual buffer bounds.
 */
span<int, 10> values = { 4 };
dyn<int> view;

int test(int input)
{
	view.referTo(values, values.size());
	index::wrapped<0> index(input);
	return view[index];
}
