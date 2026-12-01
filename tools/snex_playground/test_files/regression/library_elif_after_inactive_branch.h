/*
BEGIN_TEST_DATA
  f: test
  ret: int
  args: int
  input: 12
  output: 12
  error: ""
  filename: "regression/library_elif_after_inactive_branch"
END_TEST_DATA
*/

/** Setup: The first preprocessor branch is inactive.
 *  Scenario: A true #elif includes core, while the #else includes an unknown factory.
 *  Expected: Only the #elif branch is selected.
 */
#if 0
#include <unknown>
#elif 1
#include <core>
#else
#include <unknown>
#endif

core::peak peak;

int test(int input)
{
	return input;
}
