/*
BEGIN_TEST_DATA
  f: main
  ret: int
  args: int
  input: 0
  output: 0
  error: ""
  filename: "stress_tests/nested_span_iteration"
END_TEST_DATA
*/

/** Setup: A three-dimensional span containing 512 integer elements.
 *  Scenario: Fill and read every element through three nested range loops.
 *  Expected: All elements are visited and their sum is 512 times 3.
 */
span<span<span<int, 8>, 8>, 8> values;

int main(int input)
{
	int count = 0;
	int sum = 0;

	for (auto& plane : values)
		for (auto& row : plane)
			for (auto& element : row)
			{
				element = 3;
				++count;
			}

	for (auto& plane : values)
		for (auto& row : plane)
			for (auto& element : row)
				sum += element;

	return count != 512 || sum != 1536;
}
