/*
BEGIN_TEST_DATA
  f: main
  ret: int
  args: int
  input: 12
  output: 1
  error: ""
  filename: "struct/basic_assignment"
END_TEST_DATA
*/

struct X
{
	int count = 0;
	float gain = 0.0f;
	double position = 0.0;
};

/** Setup: Two existing structs with distinct values across multiple fields.
 *  Scenario: Assign by value, then modify the source and destination independently.
 *  Expected: All fields are copied and neither object aliases the other.
 */
int main(int input)
{
	X source;
	X destination;
	source.count = input;
	source.gain = 0.5f;
	source.position = 123.25;

	destination = source;

	if (destination.count != input || destination.gain != 0.5f || destination.position != 123.25)
		return 0;

	source.count = -1;
	destination.position = -2.0;
	return destination.count == input && source.position == 123.25;
}
