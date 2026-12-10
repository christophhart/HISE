/*
BEGIN_TEST_DATA
  f: main
  ret: int
  args: int
  input: 12
  output: 12
  error: "Line 19(1): Console can't be resolved"
  filename: "regression/console_print_and_clear"
END_TEST_DATA
*/

/** Setup: The built-in SNEX Console class has been removed.
 *  Scenario: Attempt to call the former Console API.
 *  Expected: The source is rejected as unresolved.
 */
int main(int input)
{
	Console.clear();
	return Console.print(input);
}
