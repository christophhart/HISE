/*
BEGIN_TEST_DATA
  f: test
  ret: int
  args: int
  input: 12
  output: 12
  error: ""
  filename: "regression/library_else_after_elif"
END_TEST_DATA
*/

/** Setup: The first preprocessor branch includes the core library.
 *  Scenario: A false #elif is followed by an #else with an unknown include.
 *  Expected: The #else is inactive because the first branch was taken.
 */
#if 1
#include <core>
#elif 0
#include <fx>
#else
#include <unknown>
#endif

core::peak peak;

int test(int input)
{
	return input;
}
