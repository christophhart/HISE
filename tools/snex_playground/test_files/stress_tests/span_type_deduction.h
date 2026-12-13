/*
BEGIN_TEST_DATA
  f: main
  ret: int
  args: int
  input: 0
  output: 0
  error: ""
  filename: "stress_tests/span_type_deduction"
END_TEST_DATA
*/

/** Setup: A function template that accepts a fixed-size span of a deduced element type.
 *  Scenario: Deduce int, float, and double in separate calls to the same function.
 *  Expected: Each specialization returns its own final element.
 */
template <typename T> T last(span<T, 8>& values)
{
	return values[7];
}

span<int, 8> ints = { 1, 2, 3, 4, 5, 6, 7, 8 };
span<float, 8> floats = { 1.0f, 2.0f, 3.0f, 4.0f, 5.0f, 6.0f, 7.0f, 8.0f };
span<double, 8> doubles = { 1.0, 2.0, 3.0, 4.0, 5.0, 6.0, 7.0, 8.0 };

int main(int input)
{
	return last(ints) != 8 || last(floats) != 8.0f || last(doubles) != 8.0;
}
