/*
BEGIN_TEST_DATA
  f: test
  ret: int
  args: int
  input: 0
  output: 91
  error: ""
  filename: "regression/struct_by_value_last_span_element"
END_TEST_DATA
*/
/** Setup: A struct contains an int followed by a 40-element span.
 *  Scenario: Pass the struct by value and read its final span element.
 *  Expected: The full span is copied, including the final element.
 */
struct Payload
{
	int marker = 1;
	span<int, 40> data = { 90 };
};

int readLast(Payload copy)
{
	return copy.marker + copy.data[39];
}

Payload payload;

int test(int input)
{
	return readLast(payload);
}
