/*
BEGIN_TEST_DATA
  f: test
  ret: int
  args: int
  input: 12
  output: 12
  error: "Line 17(9): Found identifier when expecting '<'"
  filename: "regression/library_invalid_include"
END_TEST_DATA
*/

/** Setup: A library include directive without angle brackets.
 *  Scenario: Attempt to include the core factory using invalid syntax.
 *  Expected: The preprocessor rejects the directive before compiling the code.
 */
#include core

int test(int input)
{
	return input;
}
