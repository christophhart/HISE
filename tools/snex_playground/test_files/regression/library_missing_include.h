/*
BEGIN_TEST_DATA
  f: test
  ret: int
  args: int
  input: 12
  output: 12
  error: "Line 17(0): Requires `#include <core>`"
  filename: "regression/library_missing_include"
END_TEST_DATA
*/

/** Setup: The core library is not included.
 *  Scenario: Refer to a core node outside any conditional block.
 *  Expected: Compilation requires #include <core>.
 */
core::peak peak;

int test(int input)
{
	return input;
}
