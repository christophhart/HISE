/*
BEGIN_TEST_DATA
  f: test
  ret: int
  args: int
  input: 12
  output: 12
  error: ""
  filename: "regression/library_nested_inactive_include"
END_TEST_DATA
*/

/** Setup: An outer #if 0 encloses a nested conditional with an #else.
 *  Scenario: The inner #else contains an unknown include and a library reference.
 *  Expected: Neither inactive line is parsed or registered.
 */
#if 0
#if 0
#else
#include <unknown>
core::peak peak;
#endif
#endif

int test(int input)
{
	return input;
}
