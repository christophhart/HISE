/*
BEGIN_TEST_DATA
  f: test
  ret: int
  args: int
  input: 12
  output: 12
  error: "Line 17(10): Can't resolve #include `unknown`"
  filename: "regression/library_unknown_include"
END_TEST_DATA
*/

/** Setup: The requested library factory does not exist.
 *  Scenario: Include an unknown library using valid directive syntax.
 *  Expected: Compilation reports the unknown factory with a source location.
 */
#include <unknown>

int test(int input)
{
	return input;
}
