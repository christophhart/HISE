/*
BEGIN_TEST_DATA
  f: main
  ret: int
  args: int
  input: 12
  output: 12
  error: ""
  filename: "regression/console_print_and_clear"
END_TEST_DATA
*/

/** Setup: Compile Console calls without a URI logger.
 *  Scenario: Invoke both a zero-argument Console function and Console.print.
 *  Expected: The interpreter does not read a missing argument or require a logger.
 */
int main(int input)
{
	Console.clear();
	return Console.print(input);
}
